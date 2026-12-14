#include "AI/HVTargetSelectorComponent.h"

#include "AIController.h"
#include "AI/HVNPCCharacter.h" // EHVGangRole (BossTargetWeight)
#include "Core/HVCharacterBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

UHVTargetSelectorComponent::UHVTargetSelectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // the owning controller calls Update from its own timer
}

AAIController* UHVTargetSelectorComponent::GetAI() const
{
	return Cast<AAIController>(GetOwner());
}

AHVCharacterBase* UHVTargetSelectorComponent::GetBody() const
{
	const AAIController* AI = GetAI();
	return AI ? Cast<AHVCharacterBase>(AI->GetPawn()) : nullptr;
}

bool UHVTargetSelectorComponent::IsValidTargetActor(const AActor* Candidate)
{
	const AHVCharacterBase* Character = Cast<AHVCharacterBase>(Candidate);
	return Character && !Character->IsDead() && !Character->IsDowned();
}

bool UHVTargetSelectorComponent::IsBoss(const AHVCharacterBase* Candidate)
{
	const AHVNPCCharacter* NPC = Cast<AHVNPCCharacter>(Candidate);
	return NPC && NPC->GangRole == EHVGangRole::Boss;
}

bool UHVTargetSelectorComponent::IsHostile(const AHVCharacterBase* Body, const AActor* Other) const
{
	return Body && Other && Body != Other && Body->GetTeamAttitudeTowards(*Other) == ETeamAttitude::Hostile;
}

void UHVTargetSelectorComponent::NoteTargetSeen()
{
	if (const AActor* Current = Target.Get())
	{
		LastKnownLocation = Current->GetActorLocation();
	}
}

void UHVTargetSelectorComponent::Reset()
{
	Target.Reset();
	LastKnownLocation = FVector::ZeroVector;
	NextCheckTime = 0.f;
}

void UHVTargetSelectorComponent::ForceTarget(AActor* NewTarget, float Now)
{
	const AHVCharacterBase* Body = GetBody();
	if (!IsValidTargetActor(NewTarget) || !IsHostile(Body, NewTarget))
	{
		return;
	}
	Target = NewTarget;
	AcquireTime = Now;
	LastKnownLocation = NewTarget->GetActorLocation();
}

AActor* UHVTargetSelectorComponent::Update(float Now)
{
	const AHVCharacterBase* Body = GetBody();
	AAIController* AI = GetAI();
	UWorld* World = GetWorld();
	if (!Body || !AI || !World)
	{
		Target.Reset();
		return nullptr;
	}

	// Cheap validity check on every call: a target that died, went down or ran out of range is dropped at once.
	if (const AActor* Current = Target.Get())
	{
		if (!IsValidTargetActor(Current) || FVector::Dist(Current->GetActorLocation(), Body->GetActorLocation()) > Tuning.MaxRange)
		{
			Target.Reset();
			NextCheckTime = 0.f; // pick a new one now
		}
	}
	else
	{
		Target.Reset();
	}

	if (Now < NextCheckTime)
	{
		return Target.Get();
	}
	NextCheckTime = Now + FMath::Max(0.1f, Tuning.RecheckInterval);

	// Sticky: a fresh choice is kept for TargetHoldTime (just refresh the last seen spot).
	if (Target.IsValid() && Now - AcquireTime < Tuning.TargetHoldTime)
	{
		if (AI->LineOfSightTo(Target.Get()))
		{
			NoteTargetSeen();
		}
		return Target.Get();
	}

	// Collect the visible hostile candidates: the player, and the nearest non-player one (an ally of the player).
	const FVector MyLoc = Body->GetActorLocation();
	AHVCharacterBase* VisiblePlayer = nullptr;
	AHVCharacterBase* NearestAlly = nullptr;
	float PlayerDist = TNumericLimits<float>::Max();
	float AllyDist = TNumericLimits<float>::Max();
	// Bhai (GangRole Boss) is a less attractive target (BossTargetWeight): roll once per pick whether he counts this time.
	// A plain random roll, no extra traces. BP equivalent: "Random Bool with Weight".
	const bool bSkipBoss = FMath::FRand() >= Tuning.BossTargetWeight;
	AHVCharacterBase* SkippedBoss = nullptr;
	for (TActorIterator<AHVCharacterBase> It(World); It; ++It) // BP: Get All Actors Of Class (a handful of characters)
	{
		AHVCharacterBase* Other = *It;
		if (!IsValidTargetActor(Other) || !IsHostile(Body, Other))
		{
			continue;
		}
		const float Dist = FVector::Dist(Other->GetActorLocation(), MyLoc);
		if (Dist > Tuning.MaxRange)
		{
			continue;
		}
		const bool bIsPlayer = Other->IsPlayerControlled();
		if (Dist >= (bIsPlayer ? PlayerDist : AllyDist) || !AI->LineOfSightTo(Other)) // trace only if it could win
		{
			continue;
		}
		if (bSkipBoss && !bIsPlayer && IsBoss(Other))
		{
			SkippedBoss = Other; // only used when nobody else is visible
			continue;
		}
		if (bIsPlayer)
		{
			VisiblePlayer = Other;
			PlayerDist = Dist;
		}
		else
		{
			NearestAlly = Other;
			AllyDist = Dist;
		}
	}

	AHVCharacterBase* Pick = nullptr;
	if (VisiblePlayer && NearestAlly)
	{
		if (AllyDist + Tuning.AllyCloserMargin < PlayerDist)
		{
			Pick = NearestAlly; // the ally is clearly closer than the player
		}
		else
		{
			Pick = FMath::FRand() < Tuning.PlayerTargetChance ? VisiblePlayer : NearestAlly; // BP: Random Float in Range < chance
		}
	}
	else
	{
		Pick = VisiblePlayer ? VisiblePlayer : NearestAlly;
	}
	if (!Pick)
	{
		Pick = SkippedBoss; // Bhai is the only one in sight: shoot him after all
	}

	if (Pick)
	{
		Target = Pick;
		AcquireTime = Now;
		LastKnownLocation = Pick->GetActorLocation();
	}
	// Nobody visible: keep the old target (if still valid); the controller's lose-sight timer decides when to search.
	return Target.Get();
}
