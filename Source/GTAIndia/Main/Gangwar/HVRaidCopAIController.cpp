#include "Gangwar/HVRaidCopAIController.h"

#include "AI/HVNPCCharacter.h"
#include "AI/HVTargetSelectorComponent.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Cover/HVShooterBrainComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gangwar/HVRaidTuning.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	constexpr float GThinkInterval = 0.1f;   // 10 Hz like every NPC brain (plan section 5)
	constexpr float GSearchArrive = 150.f;   // cm: counts as "at the last seen spot"
	constexpr float GLookAroundStep = 2.f;   // s between the look-around turns while searching
}

AHVRaidCopAIController::AHVRaidCopAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) // passes the crowd path-following component up (AHVNPCAIController)
{
	TargetSelector = CreateDefaultSubobject<UHVTargetSelectorComponent>(TEXT("TargetSelector")); // no tick of its own
}

const UHVRaidTuning* AHVRaidCopAIController::GetTuning() const
{
	return UHVRaidTuning::Get(GetWorld());
}

AActor* AHVRaidCopAIController::GetTargetActor() const
{
	return TargetSelector ? TargetSelector->GetTarget() : nullptr;
}

float AHVRaidCopAIController::GetFirstShotGrace() const
{
	return FirstShotGraceOverride >= 0.f ? FirstShotGraceOverride : GetTuning()->FirstShotGrace;
}

void AHVRaidCopAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	TargetSelector->Tuning = GetTuning()->Targeting;
	RaidState = EHVRaidCopState::Idle;
	bActive = false;
	// BP equivalent: "Set Timer by Event" (looping 0.1 s) -> Think. A random start so cops don't all think on the same frame.
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &AHVRaidCopAIController::Think, GThinkInterval, true, FMath::FRandRange(0.f, GThinkInterval));
	if (bActivateOnPossess)
	{
		Activate();
	}
}

void AHVRaidCopAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	ShooterBrain->StopFight();
	Super::OnUnPossess();
}

void AHVRaidCopAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThinkTimer);
	}
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------------ states

void AHVRaidCopAIController::SetRaidState(EHVRaidCopState NewState)
{
	if (RaidState == NewState)
	{
		return;
	}
	if (RaidState == EHVRaidCopState::Fight)
	{
		ShooterBrain->StopFight(); // free the cover point and the peek token
		ShooterHoldFire();
		ClearFocus(EAIFocusPriority::Gameplay);
	}
	RaidState = NewState;
}

void AHVRaidCopAIController::Activate()
{
	AHVNPCCharacter* Me = GetNPC();
	if (!Me || Me->IsDead() || bActive)
	{
		return;
	}
	bActive = true;
	const float Now = GetWorld()->GetTimeSeconds();
	// Nobody in sight yet: head for the player's position, fight whatever shows up on the way (Think re-picks targets).
	if (const AActor* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		EnterSearch(Player->GetActorLocation(), Now);
	}
}

void AHVRaidCopAIController::Deactivate()
{
	bActive = false;
	SetRaidState(EHVRaidCopState::Idle);
	StopMovement();
	TargetSelector->Reset();
}

void AHVRaidCopAIController::EnterFight(float Now)
{
	// First engagement: nobody shoots before FirstShotGrace has passed (M9: longer when the player's disguise still fools them).
	if (RaidState != EHVRaidCopState::Fight)
	{
		SetRaidState(EHVRaidCopState::Fight);
		NextShotTime = FMath::Max(NextShotTime, Now + GetFirstShotGrace());
		LastSeenTime = Now;
	}
}

void AHVRaidCopAIController::EnterSearch(const FVector& Spot, float Now)
{
	SetRaidState(EHVRaidCopState::Search);
	SearchSpot = Spot;
	SearchStartTime = Now;
	bReachedSearchSpot = false;
	LastMoveRequestTime = -1000.f; // path now
}

void AHVRaidCopAIController::HandlePawnDamaged(AActor* InAttacker, float Damage)
{
	// Shot by an ally / the player: that attacker is the target now (the selector ignores friends, dead and downed ones).
	// A dormant cop that gets shot wakes up.
	AHVNPCCharacter* Me = GetNPC();
	if (!Me || Me->IsDead() || !InAttacker)
	{
		return;
	}
	if (!UHVTargetSelectorComponent::IsValidTargetActor(InAttacker))
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	bActive = true;
	TargetSelector->ForceTarget(InAttacker, Now);
	if (TargetSelector->GetTarget() == InAttacker)
	{
		EnterFight(Now);
	}
}

// ------------------------------------------------------------------ think

void AHVRaidCopAIController::Think()
{
	AHVNPCCharacter* Me = GetNPC();
	if (!Me || Me->IsDead())
	{
		SetRaidState(EHVRaidCopState::Idle);
		return;
	}
	if (!bActive)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	AActor* Target = TargetSelector->Update(Now);

	switch (RaidState)
	{
	case EHVRaidCopState::Idle:
		if (Target)
		{
			EnterFight(Now);
		}
		break;

	case EHVRaidCopState::Search:
		if (Target && LineOfSightTo(Target))
		{
			EnterFight(Now); // found someone to shoot
			break;
		}
		TickSearch(GThinkInterval);
		break;

	case EHVRaidCopState::Fight:
		if (!Target)
		{
			// Every possible target is gone (dead, downed or out of range): look where we last saw one.
			EnterSearch(TargetSelector->GetLastKnownLocation().IsNearlyZero() ? Me->GetActorLocation() : TargetSelector->GetLastKnownLocation(), Now);
			break;
		}
		TickFight(GThinkInterval, Target);
		break;
	}
}

void AHVRaidCopAIController::TickFight(float Dt, AActor* Target)
{
	AHVNPCCharacter* Me = GetNPC();
	const UHVRaidTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();

	// Always a pistol. BP equivalent: Spawn gun -> attach (DrawGun does both).
	if (!Me->GetGun() && Me->DrawGun())
	{
		NextShotTime = FMath::Max(NextShotTime, Now + T->FirstShotDelay);
	}

	bSeesTarget = LineOfSightTo(Target); // one visibility trace at 10 Hz. BP: "Line of Sight To"
	if (bSeesTarget)
	{
		LastSeenTime = Now;
		TargetSelector->NoteTargetSeen();
	}
	// Ducked behind cover he cannot see the target but still knows where he is: he gives up more slowly (same rule as Phase 1b).
	const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	const float LoseTime = (ShooterBrain->IsUsingCover() && Cover) ? FMath::Max(T->LoseSightTime, Cover->GetTuning()->CoverLoseSightTime) : T->LoseSightTime;
	if (!bSeesTarget && Now - LastSeenTime >= LoseTime)
	{
		EnterSearch(TargetSelector->GetLastKnownLocation(), Now);
		TargetSelector->Reset(); // forget him: a new look, not the stale target
		return;
	}

	ShooterBrain->ClearSearchAnchor(); // cover around the target (the normal search)
	if (Me->GetGun() && ShooterBrain->TickFight(Dt, Target, bSeesTarget))
	{
		return;
	}

	// No usable cover: shoot from the open, keeping a distance band from the target.
	const float Dist = FVector::Dist2D(Me->GetActorLocation(), Target->GetActorLocation());
	if (!bSeesTarget || Dist > T->OpenFightDistance.Y)
	{
		ShooterHoldFire();
		UseMovingStyle(EALSGait::Running);
		MoveToActorThrottled(Target, T->OpenFightDistance.X, 1.f);
		return;
	}
	StopMovement();
	UseAimingStyle(Target); // gun raised, focus = aim target
	ShooterFire(Now);
}

void AHVRaidCopAIController::TickSearch(float Dt)
{
	AHVNPCCharacter* Me = GetNPC();
	const UHVRaidTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - SearchStartTime >= T->SearchTime)
	{
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
		SetRaidState(EHVRaidCopState::Idle); // calm; still active, so he fights again if he spots someone
		return;
	}
	if (!bReachedSearchSpot && FVector::Dist2D(Me->GetActorLocation(), SearchSpot) <= GSearchArrive)
	{
		bReachedSearchSpot = true;
		StopMovement();
	}
	if (!bReachedSearchSpot)
	{
		// BP equivalent: AI MoveTo (Location = last seen spot).
		UseMovingStyle(EALSGait::Running);
		MoveToPointThrottled(SearchSpot, GSearchArrive * 0.5f, 1.f);
		return;
	}
	// Look around: turn to a new heading every couple of seconds. BP: Set Focal Point.
	const int32 Step = FMath::FloorToInt((Now - SearchStartTime) / GLookAroundStep);
	const float Yaw = (Step % 4) * 90.f + (Step % 2 ? 45.f : 0.f);
	UseFacingStyle(nullptr);
	SetFocalPoint(Me->GetActorLocation() + FRotator(0.f, Yaw, 0.f).Vector() * 1000.f, EAIFocusPriority::Gameplay);
}

// ------------------------------------------------------------------ gun

void AHVRaidCopAIController::TryShoot(float Now, bool bIgnoreSight)
{
	AHVNPCCharacter* Me = GetNPC();
	AHVWeaponBase* Gun = Me ? Me->GetGun() : nullptr;
	const UHVRaidTuning* T = GetTuning();
	if (!Gun || Now < NextShotTime || Gun->IsReloading())
	{
		return;
	}
	const FHVWeaponState& Ammo = Gun->GetState();
	if (Ammo.AmmoInMag <= 0)
	{
		if (Ammo.AmmoReserve <= 0)
		{
			Gun->AddReserveAmmo(999); // cops never run dry; they still have to reload
		}
		Gun->Reload();
		return;
	}
	const AActor* Aim = GetFocusActor();
	if ((!bSeesTarget && !bIgnoreSight) || !HasClearLineOfFire(Aim))
	{
		return;
	}
	// One trigger pull (the gun's own fire rate / montage / damage apply). BP equivalent: Start Fire -> Stop Fire.
	Gun->StartFire();
	Gun->StopFire();
	const float FireInterval = Gun->GetGunData() ? Gun->GetGunData()->FireInterval : 0.3f;
	if (--BurstLeft <= 0)
	{
		BurstLeft = FMath::RandRange(T->BurstShots.X, FMath::Max(T->BurstShots.X, T->BurstShots.Y));
		NextShotTime = Now + FMath::FRandRange(T->BurstPause.X, FMath::Max(T->BurstPause.X, T->BurstPause.Y));
	}
	else
	{
		NextShotTime = Now + FMath::Max(FireInterval, 0.25f) * FMath::FRandRange(1.f, 1.3f);
	}
}

bool AHVRaidCopAIController::HasClearLineOfFire(const AActor* Target) const
{
	// Never shoot through a teammate: is a living raid cop close to the line from me to the target? Pure math, no trace.
	const AHVNPCCharacter* Me = GetNPC();
	if (!Me || !Target)
	{
		return true;
	}
	const FVector From = Me->GetActorLocation();
	const FVector To = Target->GetActorLocation();
	const float Radius = GetTuning()->LineOfFireRadius;
	for (TActorIterator<AHVNPCCharacter> It(GetWorld()); It; ++It) // BP: Get All Actors Of Class (a handful of NPCs)
	{
		const AHVNPCCharacter* Other = *It;
		if (Other == Me || Other == Target || Other->Team != Me->Team || Other->IsDead())
		{
			continue;
		}
		const FVector P = Other->GetActorLocation();
		if (FVector::Dist2D(FMath::ClosestPointOnSegment(P, From, To), P) < Radius)
		{
			return false;
		}
	}
	return true;
}

void AHVRaidCopAIController::ShooterFire(float Now)
{
	if (AHVNPCCharacter* Me = GetNPC())
	{
		Me->ExtraSpreadScale = 1.f; // back to aimed shots after covering fire
	}
	TryShoot(Now, false);
}

void AHVRaidCopAIController::ShooterSuppress(float Now, AActor* Target)
{
	// Covering fire for a teammate: same bursts, aimed at the cover, wider spread.
	if (AHVNPCCharacter* Me = GetNPC())
	{
		const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
		Me->ExtraSpreadScale = Cover ? Cover->GetTuning()->CoverFireSpreadScale : 2.f; // reset by the next aimed shot
	}
	TryShoot(Now, true);
}

void AHVRaidCopAIController::ShooterHoldFire()
{
	const AHVNPCCharacter* Me = GetNPC();
	if (AHVWeaponBase* Gun = Me ? Me->GetGun() : nullptr)
	{
		Gun->StopFire();
	}
}

void AHVRaidCopAIController::ShooterReload(float BelowFraction)
{
	const AHVNPCCharacter* Me = GetNPC();
	AHVWeaponBase* Gun = Me ? Me->GetGun() : nullptr;
	if (!Gun || Gun->IsReloading() || !Gun->GetGunData())
	{
		return;
	}
	const FHVWeaponState& Ammo = Gun->GetState();
	if (Ammo.AmmoInMag < FMath::CeilToInt(Gun->GetGunData()->MagazineSize * BelowFraction))
	{
		if (Ammo.AmmoReserve <= 0)
		{
			Gun->AddReserveAmmo(999);
		}
		Gun->Reload();
	}
}
