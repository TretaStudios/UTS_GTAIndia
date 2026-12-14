#include "Phase1/HVMissionMarker.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Phase1/HVMarkerPointComponent.h"

AHVMissionMarker::AHVMissionMarker()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // only ticks while shown (follow / spin / bob)

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Empty on purpose: the user assigns the pink-circle mesh/material in a Blueprint child.
	MarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MarkerMesh"));
	MarkerMesh->SetupAttachment(Root);
	MarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MarkerMesh->SetCastShadow(false);
	MarkerMesh->SetGenerateOverlapEvents(false);
	MarkerMesh->SetCanEverAffectNavigation(false);
}

void AHVMissionMarker::BeginPlay()
{
	Super::BeginPlay();
	SetMarkerShown(false);

	if (UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>())
	{
		// BP equivalent: Bind Event to On Step Changed.
		Mission->OnStepChanged.AddDynamic(this, &AHVMissionMarker::HandleStepChanged);
		Mission->OnMissionFailed.AddDynamic(this, &AHVMissionMarker::HandleMissionFailed);
		Mission->OnWantedBlockChanged.AddDynamic(this, &AHVMissionMarker::HandleWantedBlockChanged); // clean gate
		HandleStepChanged(Mission->GetCurrentStepId(), FText::GetEmpty()); // the mission may already be running
	}
	SetShowWorldMesh(bShowWorldMesh);

	// Dev menu row (A3): the 3D circle on/off. BP equivalent: none (C++ dev menu registry).
	if (UHVDevMenuSubsystem* Dev = GetWorld()->GetSubsystem<UHVDevMenuSubsystem>())
	{
		TWeakObjectPtr<AHVMissionMarker> WeakThis(this);
		Dev->AddToggle(this, TEXT("Mission"), TEXT("Markers"), TEXT("3D circle marker"),
			[WeakThis]() { return WeakThis.IsValid() && WeakThis->bShowWorldMesh; },
			[WeakThis]() { if (WeakThis.IsValid()) { WeakThis->SetShowWorldMesh(!WeakThis->bShowWorldMesh); } });
	}
}

void AHVMissionMarker::SetShowWorldMesh(bool bShow)
{
	bShowWorldMesh = bShow;
	MarkerMesh->SetVisibility(bShow, true);
	if (bShow && bShown)
	{
		SetActorTickEnabled(bSpin || bBob || HideWhenPlayerWithin > 0.f); // proximity hide re-evaluates
	}
}

bool AHVMissionMarker::GetCurrentTarget(FVector& OutLocation) const
{
	if (const UHVMarkerPointComponent* screen = ScreenTargetPoint.Get()) //Get Weak pointer references
	{
		OutLocation = screen->GetComponentLocation();
		return true;
	}
	if (!bShown || !ResolveTargetLocation(OutLocation))
	{
		return false;
	}
	OutLocation += Offset + FVector(0.f, 0.f, HeightOffset);
	return true;
}

void AHVMissionMarker::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
		{
			Mission->OnStepChanged.RemoveAll(this);
			Mission->OnMissionFailed.RemoveAll(this);
			Mission->OnWantedBlockChanged.RemoveAll(this);
		}
		if (UHVDevMenuSubsystem* Dev = World->GetSubsystem<UHVDevMenuSubsystem>())
		{
			Dev->RemoveEntriesFor(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

UHVMarkerPointComponent* AHVMissionMarker::FindPointById(FName Id) const
{
	if (Id.IsNone()) return nullptr;

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<UHVMarkerPointComponent*> Points;
		It->GetComponents<UHVMarkerPointComponent>(Points);
		for (UHVMarkerPointComponent* Point : Points)
		{
			if (Point->TargetId == Id)
			{
				return Point;
			}
		}
	}
	return nullptr;
}

void AHVMissionMarker::HandleStepChanged(FName NewStepId, const FText& Objective)
{
	FName Id = NAME_None;
	FName ScreenID = NAME_None;
	const UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>();
	if (Mission && !Mission->IsStepBlockedByWanted()) // clean gate: hidden while a cop is onto you
	{
		if (const UHVMissionDataAsset* Data = Mission->GetData())
		{
			if (const FHVMissionStep* Step = Data->FindStep(NewStepId))
			{
				Id = Step->MissionMarkerId;
				ScreenID = Step->MarkerTargetId;
			}
		}
	}
	ScreenTargetPoint = FindPointById(ScreenID);
	SetTargetId(Id);
}

void AHVMissionMarker::HandleMissionFailed()
{
	ScreenTargetPoint = nullptr;
	SetTargetId(NAME_None);
}

void AHVMissionMarker::HandleWantedBlockChanged(bool bBlocked)
{
	// Blocked -> hide; free again -> back to the current step's target.
	const UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>();
	HandleStepChanged(Mission ? Mission->GetCurrentStepId() : NAME_None, FText::GetEmpty());
}


void AHVMissionMarker::SetTargetId(FName NewTargetId)
{
	CurrentTargetId = NewTargetId;
	TargetPoint = nullptr;
	TargetActor = nullptr;
	if (!NewTargetId.IsNone())
	{
		FindTarget();
	}
	SetMarkerShown(TargetPoint.IsValid() || TargetActor.IsValid());
}

void AHVMissionMarker::FindTarget()
{
	// Only runs on a step change, so a world scan is fine. BP equivalent: Get All Actors, Get Component by Class.
	// 1) a UHVMarkerPointComponent with this TargetId  2) fallback: an actor with this Actor Tag.
	AActor* Tagged = nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<UHVMarkerPointComponent*> Points;
		It->GetComponents<UHVMarkerPointComponent>(Points);
		for (UHVMarkerPointComponent* Point : Points)
		{
			if (Point->TargetId == CurrentTargetId)
			{
				TargetPoint = Point;
				return;
			}
		}
		if (!Tagged && It->ActorHasTag(CurrentTargetId))
		{
			Tagged = *It;
		}
	}
	TargetActor = Tagged;
	if (!Tagged)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVMissionMarker: no marker point or actor tag '%s'"), *CurrentTargetId.ToString());
	}
}

bool AHVMissionMarker::ResolveTargetLocation(FVector& OutLocation) const
{
	if (const UHVMarkerPointComponent* Point = TargetPoint.Get())
	{
		OutLocation = Point->GetComponentLocation();
		return true;
	}
	if (const AActor* Actor = TargetActor.Get())
	{
		OutLocation = Actor->GetActorLocation();
		return true;
	}
	return false;
}

void AHVMissionMarker::RelocateToTarget()
{
	FVector Loc;
	if (!ResolveTargetLocation(Loc))
	{
		SetMarkerShown(false); // target destroyed
		return;
	}
	BaseLocation = Loc + Offset + FVector(0.f, 0.f, HeightOffset);
	SetActorLocation(BaseLocation); // a plain world-space move. BP equivalent: Set Actor Location (NOT Attach To Actor).
	SetActorTickEnabled(true);
}

void AHVMissionMarker::SetMarkerShown(bool bShow)
{
	GetWorldTimerManager().ClearTimer(FollowTimer);
	if (bShow)
	{
		RelocateToTarget(); // jump straight there (no slide from the old spot)
		if (bShow && bFollowTarget)
		{
			// BP equivalent: Set Timer by Event (looping).
			GetWorldTimerManager().SetTimer(FollowTimer, this, &AHVMissionMarker::RelocateToTarget, FMath::Max(UpdateInterval, 0.02f), true);
		}
	}
	if (bShow == bShown)
	{
		return;
	}
	bShown = bShow;
	SetActorHiddenInGame(!bShow);
	// Tick is only for the cosmetics now (spin / bob / proximity hide); moving is the timer's job.
	SetActorTickEnabled(bShow && (bSpin || bBob || HideWhenPlayerWithin > 0.f));
	if (bShow)
	{
		OnMarkerShown();
		
	}
	else
	{
		OnMarkerHidden();
		
	}
}

void AHVMissionMarker::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	//if (bBob)
	//{
	//	// Bob the mesh, not the actor, so the actor location stays the clean target position.
	//	MarkerMesh->SetRelativeLocation(FVector(0.f, 0.f, FMath::Sin(GetWorld()->GetTimeSeconds() * BobSpeed) * BobHeight));
	//}
	//if (bSpin)
	//{
	//	AddActorWorldRotation(FRotator(0.f, SpinDegreesPerSecond * DeltaTime, 0.f));
	//}
	if (HideWhenPlayerWithin > 0.f)
	{
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const bool bClose = FVector::DistSquared2D(Player->GetActorLocation(), BaseLocation) < FMath::Square(HideWhenPlayerWithin);
			MarkerMesh->SetVisibility(!bClose && bShowWorldMesh, true);
			if(bClose) SetActorTickEnabled(false);
		}
	}
}
