#include "Combat/HVHealthComponent.h"

#include "Core/HVCharacterBase.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GenericTeamAgentInterface.h"
#include "TimerManager.h"

UHVHealthComponent::UHVHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // timers only
}

void UHVHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	bIsDead = false;

	// Take the team from the owner (player/NPC implement IGenericTeamAgentInterface). BP equivalent: Get Team -> Set Team.
	if (const IGenericTeamAgentInterface* TeamAgent = Cast<IGenericTeamAgentInterface>(GetOwner()))
	{
		const uint8 Id = TeamAgent->GetGenericTeamId().GetId();
		if (Id <= static_cast<uint8>(EHVTeam::Civilian))
		{
			Team = static_cast<EHVTeam>(Id);
		}
	}

	// BP equivalent: "Event AnyDamage" on the owning actor.
	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakeAnyDamage.AddDynamic(this, &UHVHealthComponent::HandleTakeAnyDamage);
	}
}

void UHVHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RegenDelayTimer);
		World->GetTimerManager().ClearTimer(RegenTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool UHVHealthComponent::CanBeDamagedBy(const AActor* Causer) const
{
	if (bIsDead || bIsDowned || !GetOwner() || !GetOwner()->CanBeDamaged())
	{
		return false;
	}
	if (!bAllowFriendlyFire)
	{
		if (const IGenericTeamAgentInterface* CauserTeam = Cast<IGenericTeamAgentInterface>(Causer))
		{
			if (CauserTeam->GetGenericTeamId().GetId() == static_cast<uint8>(Team))
			{
				// Same team = harmless, EXCEPT a gang member hunting this very character (grudge / Bhai war).
				const AHVCharacterBase* CauserChar = Cast<AHVCharacterBase>(Causer);
				return CauserChar && CauserChar->IsHuntingActor(GetOwner());
			}
		}
	}
	return true;
}

bool UHVHealthComponent::IsPlayerTeamHit(const AActor* Causer) const
{
	const APawn* CauserPawn = Cast<APawn>(Causer);
	const IGenericTeamAgentInterface* CauserTeam = Cast<IGenericTeamAgentInterface>(Causer);
	return !bIsDead && !bIsDowned && CauserPawn && CauserPawn != GetOwner() && CauserPawn->IsPlayerControlled()
		&& CauserTeam && CauserTeam->GetGenericTeamId().GetId() == static_cast<uint8>(Team);
}

bool UHVHealthComponent::CanBeHitBy(const AActor* Causer) const
{
	return CanBeDamagedBy(Causer) || IsPlayerTeamHit(Causer);
}

void UHVHealthComponent::HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (Damage <= 0.f)
	{
		return;
	}
	// Step F: the PLAYER hitting his own team (gang members, Bhai) is never ignored: report it, and take the damage
	// when bPlayerFriendlyFire is on. Every other same-team hit (NPC on NPC) stays harmless.
	if (IsPlayerTeamHit(DamageCauser))
	{
		OnPlayerTeamHit.Broadcast(DamageCauser, Damage);
		if (!bPlayerFriendlyFire || bIsDead || bIsDowned ||!GetOwner() || !GetOwner()->CanBeDamaged())
		{
			return;
		}
	}
	else if (!CanBeDamagedBy(DamageCauser))
	{
		return;
	}

	// MinHealthFloor (finisher streak target): never below it from damage, never raised by it either.
	const float Floor = MinHealthFloor > 0.f ? FMath::Min(MinHealthFloor, Health) : 0.f;
	Health = FMath::Clamp(Health - Damage, Floor, MaxHealth);
	const bool bGoesDown = Health <= 0.f && bCanBeDowned;
	bIsDowned = bGoesDown; // set BEFORE the broadcast so listeners (HandleDamaged) already see "downed"
	OnHealthChanged.Broadcast(Health, -Damage, DamageCauser);

	if (bGoesDown)
	{
		EnterDowned(DamageCauser);
		return;
	}
	if (Health <= 0.f)
	{
		bIsDead = true;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RegenDelayTimer);
			World->GetTimerManager().ClearTimer(RegenTimer);
		}
		OnDied.Broadcast(GetOwner(), DamageCauser);
		return;
	}
	StartRegen();
}

void UHVHealthComponent::EnterDowned(AActor* Causer)
{
	// BP equivalent: Branch (Can Be Downed) -> Set Is Downed -> Call Dispatcher "On Downed".
	bIsDowned = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RegenDelayTimer);
		World->GetTimerManager().ClearTimer(RegenTimer);
	}
	OnDowned.Broadcast(GetOwner(), Causer);
}

void UHVHealthComponent::ForceDown(AActor* Causer)
{
	if (!bCanBeDowned || bIsDead || bIsDowned)
	{
		return;
	}
	const float Old = Health;
	Health = 0.f;
	bIsDowned = true;
	OnHealthChanged.Broadcast(Health, -Old, Causer);
	EnterDowned(Causer);
}

void UHVHealthComponent::Revive(float HealthFraction)
{
	if (!bIsDowned || bIsDead)
	{
		return;
	}
	bIsDowned = false;
	const float Old = Health;
	Health = FMath::Clamp(MaxHealth * HealthFraction, 1.f, MaxHealth);
	OnHealthChanged.Broadcast(Health, Health - Old, nullptr);
	OnRevived.Broadcast(GetOwner());
}

void UHVHealthComponent::StartRegen()
{
	UWorld* World = GetWorld();
	if (!bRegenerates || !World)
	{
		return;
	}
	// Restarting the delay timer on every hit = "regen starts RegenDelay seconds after the LAST hit".
	World->GetTimerManager().ClearTimer(RegenTimer);
	World->GetTimerManager().SetTimer(RegenDelayTimer, [this]()
	{
		if (UWorld* W = GetWorld())
		{
			W->GetTimerManager().SetTimer(RegenTimer, this, &UHVHealthComponent::RegenTick, RegenStep, true);
		}
	}, RegenDelay, false);
}

void UHVHealthComponent::RegenTick()
{
	if (bIsDead || Health >= MaxHealth)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RegenTimer);
		}
		return;
	}
	Heal(RegenRate * RegenStep);
}

void UHVHealthComponent::Heal(float Amount)
{
	if (bIsDead || bIsDowned || Amount <= 0.f)
	{
		return;
	}
	const float Old = Health;
	Health = FMath::Min(MaxHealth, Health + Amount);
	if (Health != Old)
	{
		OnHealthChanged.Broadcast(Health, Health - Old, nullptr);
	}
}

void UHVHealthComponent::ResetHealth()
{
	if (bIsDowned)
	{
		bIsDowned = false;
		OnRevived.Broadcast(GetOwner()); // checkpoint respawn of a downed ally: stand him up too
	}
	bIsDead = false;
	const float Old = Health;
	Health = MaxHealth;
	OnHealthChanged.Broadcast(Health, Health - Old, nullptr);
}

void UHVHealthComponent::Kill(AActor* Killer)
{
	if (bIsDead)
	{
		return;
	}
	const float Old = Health;
	Health = 0.f;
	bIsDead = true;
	bIsDowned = false;
	OnHealthChanged.Broadcast(Health, -Old, Killer);
	OnDied.Broadcast(GetOwner(), Killer);
}
