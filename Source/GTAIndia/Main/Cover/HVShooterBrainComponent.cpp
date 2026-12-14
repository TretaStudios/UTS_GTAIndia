#include "Cover/HVShooterBrainComponent.h"

#include "AI/HVNPCAIController.h"
#include "Animation/AnimSequenceBase.h"
#include "Core/HVCharacterBase.h"
#include "Cover/HVCoverPoint.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Cover/HVCoverUserComponent.h"
#include "Cover/HVSquadSubsystem.h"
#include "Engine/World.h"

namespace
{
	float RandIn(const FVector2D& Range)
	{
		return FMath::FRandRange(Range.X, FMath::Max(Range.X, Range.Y));
	}
}

UHVShooterBrainComponent::UHVShooterBrainComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // driven by the controller's AI tick
}

AHVNPCAIController* UHVShooterBrainComponent::GetAI() const
{
	return Cast<AHVNPCAIController>(GetOwner());
}

AHVCharacterBase* UHVShooterBrainComponent::GetBody() const
{
	const AHVNPCAIController* AI = GetAI();
	return AI ? Cast<AHVCharacterBase>(AI->GetPawn()) : nullptr;
}

void UHVShooterBrainComponent::SetShooterState(EHVShooterState NewState)
{
	State = NewState;
	StateStartTime = GetWorld()->GetTimeSeconds();
}

bool UHVShooterBrainComponent::IsFlanked(const AActor* Target) const
{
	// The target walked round the side, or ran right up to the cover: this point no longer protects him.
	const AHVCoverPoint* Point = TargetCover.Get();
	const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	if (!Point || !Target || !Cover)
	{
		return false;
	}
	const UHVCoverTuning* T = Cover->GetTuning();
	return !Point->ProtectsFrom(Target->GetActorLocation(), T->ProtectionAngle)
		|| FVector::Dist2D(Point->GetActorLocation(), Target->GetActorLocation()) < T->MinThreatDistance * 0.7f;
}

bool UHVShooterBrainComponent::SearchCover(AActor* Target, bool& bDeferred)
{
	AHVCharacterBase* Body = GetBody();
	UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	bDeferred = false;
	if (!Body || !Cover)
	{
		return false;
	}
	FHVCoverQuery Query;
	Query.From = Body->GetActorLocation();
	Query.Threat = Target->GetActorLocation();
	Query.Team = Body->Team;
	Query.Asker = Body;
	Query.Exclude = TargetCover.Get(); // moving on: not the same spot again
	if (const AActor* Anchor = SearchAnchor.Get())
	{
		Query.bUseSearchCentre = true; // gang allies: cover near the player they protect
		Query.SearchCentre = Anchor->GetActorLocation();
		Query.SearchCentreRadius = SearchAnchorRadius;
	}
	else if (bAnchorAtPoint)
	{
		Query.bUseSearchCentre = true; // gang guards: cover near their post (step F)
		Query.SearchCentre = AnchorPoint;
		Query.SearchCentreRadius = SearchAnchorRadius;
	}
	AHVCoverPoint* Found = Cover->FindBestCover(Query, bDeferred);
	if (!Found || !Cover->ReservePoint(Found, Body))
	{
		return false;
	}
	// Leaving cover for new cover: ask a teammate to keep the target's head down while he runs (step D).
	const UHVCoverTuning* T = Cover->GetTuning();
	if (T->bCoveringFire && TargetCover.IsValid())
	{
		if (UHVSquadSubsystem* Squad = GetWorld()->GetSubsystem<UHVSquadSubsystem>())
		{
			Squad->RequestCoverFire(Body->Team, Body, Target, T->CoverFireMaxDuration);
		}
	}
	DropCover(); // let go of the old point (if any) only once the new one is ours
	TargetCover = Found;
	PeeksHere = 0;
	bSlideRolled = false;
	bSlidIn = false;
	GetAI()->LastMoveRequestTime = -1000.f; // new destination: path now
	SetShooterState(EHVShooterState::MoveToCover);
	return true;
}

void UHVShooterBrainComponent::Duck()
{
	AHVNPCAIController* AI = GetAI();
	AHVCharacterBase* Body = GetBody();
	if (UHVSquadSubsystem* Squad = GetWorld()->GetSubsystem<UHVSquadSubsystem>())
	{
		Squad->ReleasePeekToken(Body);
	}
	if (Body)
	{
		Body->CoverComponent->SetPeeking(false, Body->CoverComponent->IsPeekingRight());
	}
	AI->ShooterHoldFire();
	AI->LastMoveRequestTime = -1000.f; // high cover: walk back behind the wall now
	const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	SetShooterState(EHVShooterState::Hidden);
	StateUntil = GetWorld()->GetTimeSeconds() + RandIn(Cover->GetTuning()->HideTime);
}

void UHVShooterBrainComponent::DropCover()
{
	AHVCharacterBase* Body = GetBody();
	if (UHVSquadSubsystem* Squad = GetWorld()->GetSubsystem<UHVSquadSubsystem>())
	{
		Squad->ReleasePeekToken(Body);
		Squad->ReleaseCoverFire(Body);
		Squad->EndCoverFire(Body);
	}
	if (Body && Body->CoverComponent)
	{
		Body->CoverComponent->LeaveCover();
	}
	if (UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>())
	{
		Cover->ReleasePoint(TargetCover.Get(), Body); // reserved but not reached yet
	}
	TargetCover.Reset();
	PeeksHere = 0;
}

void UHVShooterBrainComponent::StopFight()
{
	if (State == EHVShooterState::None && !TargetCover.IsValid())
	{
		return;
	}
	DropCover();
	if (AHVNPCAIController* AI = GetAI())
	{
		AI->ShooterHoldFire();
	}
	SetShooterState(EHVShooterState::None);
	NextSearchTime = 0.f;
}

bool UHVShooterBrainComponent::TryStartSlide(const AHVCoverPoint* Point, float Now)
{
	// Slide into cover: rolled once per run, only when running fast and close, with a per-NPC cooldown.
	AHVCharacterBase* Body = GetBody();
	const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	if (!Body || !Point || !Cover || bSlideRolled)
	{
		return false;
	}
	const UHVCoverTuning* T = Cover->GetTuning();
	const float Dist = FVector::Dist2D(Body->GetActorLocation(), Point->GetActorLocation());
	if (Dist > T->SlideStartDistance || Dist <= T->ArriveRadius + 60.f || Body->GetVelocity().Size2D() < T->SlideMinSpeed)
	{
		return false; // not in the slide window yet: roll later
	}
	bSlideRolled = true;
	if (!T->SlideLeft || Now - LastSlideTime < T->SlideCooldown || FMath::FRand() >= T->SlideChance)
	{
		return false;
	}
	// Left or right at random; the right one falls back to the left anim until a mirrored copy exists.
	UAnimSequenceBase* Anim = (FMath::RandBool() && T->SlideRight) ? T->SlideRight.Get() : T->SlideLeft.Get();
	Body->CoverComponent->StartSlide(Point->GetActorLocation(), Anim, T->SlideDuration, T->SlidePlayRate);
	LastSlideTime = Now;
	bSlidIn = true;
	return true;
}

bool UHVShooterBrainComponent::TickFight(float DeltaTime, AActor* Target, bool bSeesTarget)
{
	AHVNPCAIController* AI = GetAI();
	AHVCharacterBase* Body = GetBody();
	UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	UHVSquadSubsystem* Squad = GetWorld()->GetSubsystem<UHVSquadSubsystem>();
	if (!AI || !Body || !Target || !Cover || !Squad || Body->IsDead() || !Body->CoverComponent)
	{
		StopFight();
		return false;
	}
	const UHVCoverTuning* T = Cover->GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	UHVCoverUserComponent* User = Body->CoverComponent;

	switch (State)
	{
	case EHVShooterState::None:
	case EHVShooterState::NoCover:
	{
		if (Now < NextSearchTime)
		{
			return false;
		}
		bool bDeferred = false;
		if (!SearchCover(Target, bDeferred))
		{
			if (!bDeferred)
			{
				// Nothing usable here: fight the old way for a while, then look again.
				DropCover();
				NextSearchTime = Now + T->NoCoverRetryTime;
				SetShooterState(EHVShooterState::NoCover);
			}
			return false;
		}
		return true; // running to it from the next tick
	}

	case EHVShooterState::MoveToCover:
	{
		AHVCoverPoint* Point = TargetCover.Get();
		if (!Point || !Point->bEnabled || IsFlanked(Target))
		{
			DropCover();
			NextSearchTime = Now + 0.5f;
			SetShooterState(EHVShooterState::None);
			return false;
		}
		if (User->IsSliding())
		{
			return true; // the slide moves him; he takes cover when it ends
		}
		const float Dist = FVector::Dist2D(Body->GetActorLocation(), Point->GetActorLocation());
		if (Dist <= T->ArriveRadius || bSlidIn)
		{
			AI->StopMovement();
			User->SetPoseDriven(T->bNPCCoverPose); // same cover pose as the player (anims, facing, step out)
			User->EnterCover(Point);              // crouches behind low cover
			Squad->EndCoverFire(Body);            // safe: whoever covered him can duck again
			Duck();
			if (bSlidIn && T->bShootAfterSlide)
			{
				StateUntil = Now; // slide and shoot: pop up on the next tick if a peek token is free
			}
			return true;
		}
		if (TryStartSlide(Point, Now))
		{
			AI->StopMovement();
			return true;
		}
		if (Now - StateStartTime > T->MoveToCoverTimeout)
		{
			DropCover(); // path blocked: give it up
			NextSearchTime = Now + T->NoCoverRetryTime;
			SetShooterState(EHVShooterState::NoCover);
			return false;
		}
		// BP equivalent: AI MoveTo (Location = cover point), running, gun down.
		AI->ShooterHoldFire();
		AI->UseMovingStyle(EALSGait::Running);
		AI->MoveToPointThrottled(Point->GetActorLocation(), 20.f, 1.f);
		return true;
	}

	case EHVShooterState::Hidden:
	{
		AHVCoverPoint* Point = TargetCover.Get();
		if (!Point || IsFlanked(Target))
		{
			DropCover();
			NextSearchTime = Now + 0.5f;
			SetShooterState(EHVShooterState::None);
			return false;
		}
		AI->ShooterHoldFire();
		AI->ShooterReload(T->ReloadInCoverBelow); // reload while safe
		AI->UseFacingStyle(Target);
		if (!User->IsAtCover() && !User->IsPoseDriven()) // pose mode steps him back itself
		{
			AI->MoveToPointThrottled(Point->GetActorLocation(), 15.f, 1.f); // back behind a high wall after a peek
		}
		// Step D: a teammate is moving and asked for covering fire: pop out and fire at the enemy (no peek token
		// needed: it's a separate role, one per team).
		{
			AActor* OrderTarget = nullptr;
			float OrderUntil = 0.f;
			if (T->bCoveringFire && User->IsAtCover() && Squad->ClaimCoverFire(Body->Team, Body, OrderTarget, OrderUntil))
			{
				CoverFireTarget = OrderTarget;
				bool bRight = User->IsPeekingRight();
				Point->GetDefaultPeekSide(bRight);
				User->SetPeeking(true, bRight);
				SetShooterState(EHVShooterState::CoverFire);
				StateUntil = OrderUntil;
				bStartedCoverFire = true;
				return true;
			}
		}
		if (User->IsSuppressed() && Now - StateStartTime < T->MaxSuppressedTime)
		{
			return true; // bullets flying past: stay down (but not forever)
		}
		if (Now < StateUntil)
		{
			return true;
		}
		if (T->PeeksBeforeMove > 0 && PeeksHere >= T->PeeksBeforeMove)
		{
			bool bDeferred = false;
			if (SearchCover(Target, bDeferred))
			{
				return true; // on to the next cover
			}
			PeeksHere = 0; // nowhere better: stay and keep fighting from here
		}
		if (Squad->TryTakePeekToken(Body->Team, Body))
		{
			bool bRight = true;
			Point->GetDefaultPeekSide(bRight);
			User->SetPeeking(true, bRight); // low: stands up; high: steps out (below)
			AI->LastMoveRequestTime = -1000.f;
			SetShooterState(EHVShooterState::Peeking);
			StateUntil = Now + RandIn(T->PeekTime);
			++PeeksHere;
		}
		return true; // no token: wait ducked, a teammate is shooting
	}

	case EHVShooterState::Peeking:
	{
		AHVCoverPoint* Point = TargetCover.Get();
		if (!Point)
		{
			StopFight();
			return false;
		}
		if (Point->Height == EHVCoverHeight::High && !User->IsPoseDriven()) // pose mode steps him out itself
		{
			AI->MoveToPointThrottled(User->GetPeekLocation(), 15.f, 1.f);
		}
		AI->UseAimingStyle(Target);
		AI->ShooterFire(Now); // the controller's own bursts (it checks sight and friendly fire)
		const bool bPinned = User->IsSuppressed() && Now - StateStartTime >= T->MinPeekBeforeDuck;
		if (Now >= StateUntil || IsFlanked(Target) || bPinned)
		{
			Duck();
		}
		return true;
	}

	case EHVShooterState::CoverFire:
	{
		AHVCoverPoint* Point = TargetCover.Get();
		AActor* FireAt = CoverFireTarget.Get();
		const AHVCharacterBase* FireAtChar = Cast<AHVCharacterBase>(FireAt);
		if (!Point || !FireAt || (FireAtChar && FireAtChar->IsDead()) || Now >= StateUntil
			|| !Squad->IsCoverFireActiveFor(Body) || IsFlanked(Target))
		{
			Squad->ReleaseCoverFire(Body);
			CoverFireTarget.Reset();
			Duck();
			return true;
		}
		AI->UseAimingStyle(FireAt);
		AI->ShooterSuppress(Now, FireAt); // fires even without a clear sight: bullets into his cover
		return true;
	}
	}
	return false;
}
