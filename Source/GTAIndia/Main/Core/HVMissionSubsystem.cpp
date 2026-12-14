#include "Core/HVMissionSubsystem.h"

#include "AI/HVNPCCharacter.h"
#include "AI/HVNPCRouteComponent.h"
#include "Core/HVAtmospherePreset.h"
#include "Core/HVAtmosphereSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Core/HVPlayerController.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gangwar/HVGangAIController.h"
#include "Kismet/GameplayStatics.h"
#include "Phase1/HVMarkerPointComponent.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "TimerManager.h"
#include "UI/HVHUDWidget.h"
#include "UI/HVMissionPassedWidget.h"

namespace
{
	/** The marker point with this TargetId. bOnPawn: only points on a pawn (the NPC himself); else any (a TargetPoint ...). */
	UHVMarkerPointComponent* FindMarkerPoint(UWorld* World, FName Id, bool bOnPawn)
	{
		if (!World || Id.IsNone())
		{
			return nullptr;
		}
		// Only runs when a step starts, so a world scan is fine. BP equivalent: Get All Actors + Get Components by Class.
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (bOnPawn && !It->IsA<APawn>())
			{
				continue;
			}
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
}

AHVPlayerCharacter* UHVMissionSubsystem::GetPlayer() const
{
	// BP equivalent: "Get Player Pawn" + Cast To HVPlayerCharacter.
	return Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
}

AHVPlayerController* UHVMissionSubsystem::GetController() const
{
	return Cast<AHVPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));
}

void UHVMissionSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Clean gate: react when the police state changes (no polling). BP equivalent: Bind Event to On Wanted State Changed.
	if (UHVPoliceMemorySubsystem* Police = InWorld.GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->OnWantedStateChanged.AddUniqueDynamic(this, &UHVMissionSubsystem::HandleWantedStateChanged);
	}
}

void UHVMissionSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaitTimer);
		if (UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
		{
			Police->OnWantedStateChanged.RemoveAll(this);
		}
	}
	Super::Deinitialize();
}

void UHVMissionSubsystem::StartMission(UHVMissionDataAsset* InData, bool bChained)
{
	Data = InData;
	bFailed = false;
	bMissionPassed = false;
	bLastBlocked = false;
	PendingAfterCard.Reset();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaitTimer);
	}
	if (!Data)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVMission: no MissionData on the Game Mode - mission flow is off."));
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("HVMission: start %s%s"), *Data->GetName(), bChained ? TEXT(" (chained, money kept)") : TEXT(""));
	// A chained mission continues the story: the hafta stays in your pocket. Only the first mission sets StartMoney.
	if (!bChained)
	{
		if (AHVPlayerCharacter* Player = GetPlayer())
		{
			Player->AddMoney(Data->StartMoney - Player->GetMoney());
		}
	}
	OnMissionStarted.Broadcast(Data);
	SetStep(Data->FirstStepId);
}

void UHVMissionSubsystem::SetStep(FName StepId)
{
	CurrentStepId = StepId;
	const FHVMissionStep* Step = Data ? Data->FindStep(StepId) : nullptr;
	CurrentObjective = Step ? Step->ObjectiveText : FText::GetEmpty();
	UE_LOG(LogTemp, Log, TEXT("HVMission: step -> %s"), *StepId.ToString());
	OnStepChanged.Broadcast(CurrentStepId, CurrentObjective);
	RefreshWantedBlock();

	if (!Step)
	{
		return;
	}
	// Copy: an action (PostEvent) can change the step, and the asset array must not be read while that happens.
	const TArray<FHVMissionAction> Actions = Step->OnEnterActions;
	const bool bCompletes = Step->bCompletesMission;
	for (const FHVMissionAction& Action : Actions)
	{
		if (bCompletes && Action.bRunAfterCard)
		{
			PendingAfterCard.Add(Action); // Bhai starts walking when you get control back
		}
		else
		{
			RunAction(Action);
		}
	}
	if (bCompletes)
	{
		CompleteMission();
	}
}

void UHVMissionSubsystem::PostEvent(FName EventName)
{
	if (EventName.IsNone() || bFailed)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("HVMission: event %s"), *EventName.ToString());

	// Built-in rewards first, so listeners see the new money/pistol.
	if (EventName == HVMissionEvents::HaftaCollected())
	{
		AddMoney(Data ? Data->HaftaAmount : 0);
	}
	else if (EventName == HVMissionEvents::HaftaComplete())
	{
		if (AHVPlayerCharacter* Player = GetPlayer())
		{
			Player->GivePistol();
		}
	}

	OnEventPosted.Broadcast(EventName);

	// Advance if the current step waits for this event.
	const FHVMissionStep* Step = Data ? Data->FindStep(CurrentStepId) : nullptr;
	if (Step && Step->CompleteOnEvent == EventName && !Step->NextStepId.IsNone())
	{
		SetStep(Step->NextStepId);
	}
}

// ------------------------------------------------------------------ clean gate

bool UHVMissionSubsystem::IsPlayerClean() const
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	if (!Police)
	{
		return true;
	}
	// Q1 (2026-12-02): a report alone is clean (it is kept for the Phase 2 raid size). Only a cop onto you blocks.
	const EHVWantedState State = Police->GetWantedState();
	return State == EHVWantedState::None || State == EHVWantedState::Reported;
}

bool UHVMissionSubsystem::IsStepBlockedByWanted() const
{
	const FHVMissionStep* Step = Data ? Data->FindStep(CurrentStepId) : nullptr;
	return Step && Step->bRequiresClean && !bFailed && !IsPlayerClean();
}

bool UHVMissionSubsystem::IsActorBlockedByWanted(const AActor* Actor) const
{
	if (!Actor || !IsStepBlockedByWanted())
	{
		return false;
	}
	const FHVMissionStep* Step = Data->FindStep(CurrentStepId);
	if (!Step || Step->MarkerTargetId.IsNone())
	{
		return false;
	}
	TArray<UHVMarkerPointComponent*> Points;
	Actor->GetComponents<UHVMarkerPointComponent>(Points);
	for (const UHVMarkerPointComponent* Point : Points)
	{
		if (Point->TargetId == Step->MarkerTargetId)
		{
			return true;
		}
	}
	return false;
}

FText UHVMissionSubsystem::GetObjectiveText() const
{
	if (bMissionPassed)
	{
		return FText::GetEmpty(); // free play after MISSION PASSED: no objective
	}
	if (IsStepBlockedByWanted())
	{
		const FHVMissionStep* Step = Data->FindStep(CurrentStepId);
		if (Step && !Step->WantedObjectiveText.IsEmpty())
		{
			return Step->WantedObjectiveText;
		}
	}
	return CurrentObjective;
}

void UHVMissionSubsystem::HandleWantedStateChanged(EHVWantedState NewState)
{
	RefreshWantedBlock();
}

void UHVMissionSubsystem::RefreshWantedBlock()
{
	const bool bBlocked = IsStepBlockedByWanted();
	if (bBlocked != bLastBlocked)
	{
		bLastBlocked = bBlocked;
		OnWantedBlockChanged.Broadcast(bBlocked); // the marker hides / comes back
	}
}

// ------------------------------------------------------------------ step actions

void UHVMissionSubsystem::RunAction(const FHVMissionAction& Action)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	switch (Action.Type)
	{
	case EHVMissionActionType::MoveNPC:
	{
		UHVMarkerPointComponent* NpcPoint = FindMarkerPoint(World, Action.NpcId, true);
		UHVMarkerPointComponent* Dest = FindMarkerPoint(World, Action.DestinationId, false);
		AActor* NPC = NpcPoint ? NpcPoint->GetOwner() : nullptr;
		if (!NPC || !Dest)
		{
			UE_LOG(LogTemp, Warning, TEXT("HVMission: MoveNPC '%s' -> '%s': %s not found (place a marker point with that TargetId)."),
				*Action.NpcId.ToString(), *Action.DestinationId.ToString(), NPC ? TEXT("destination") : TEXT("NPC"));
			return;
		}
		TArray<FVector> Waypoints;
		for (const FName& Id : Action.WaypointIds)
		{
			if (const UHVMarkerPointComponent* WP = FindMarkerPoint(World, Id, false))
			{
				Waypoints.Add(WP->GetComponentLocation());
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("HVMission: waypoint '%s' not found - skipped."), *Id.ToString());
			}
		}
		// The route component is added at runtime if the NPC Blueprint doesn't have one. BP equivalent: Add Component by Class.
		UHVNPCRouteComponent* Route = NPC->FindComponentByClass<UHVNPCRouteComponent>();
		if (!Route)
		{
			Route = NewObject<UHVNPCRouteComponent>(NPC, TEXT("MissionRoute"));
			Route->RegisterComponent();
			NPC->AddInstanceComponent(Route);
		}
		Route->StartRoute(Waypoints, Dest->GetComponentLocation(), Dest->GetComponentRotation());
		break;
	}
	case EHVMissionActionType::EscortNPC:
	{
		const UHVMarkerPointComponent* LeaderPoint = FindMarkerPoint(World, Action.LeaderId, true);
		AActor* Leader = LeaderPoint ? LeaderPoint->GetOwner() : nullptr;
		if (!Leader)
		{
			UE_LOG(LogTemp, Warning, TEXT("HVMission: EscortNPC leader '%s' not found."), *Action.LeaderId.ToString());
			return;
		}
		// Every alive, non-hunting guard; nearest first, so the closest guard gets the first slot.
		TArray<AHVGangAIController*> Guards;
		for (TActorIterator<AHVGangAIController> It(World); It; ++It)
		{
			const AHVNPCCharacter* Guard = Cast<AHVNPCCharacter>(It->GetPawn());
			if (Guard && Guard != Leader && Guard->GangRole == EHVGangRole::Guard && !Guard->IsDead() && !Guard->IsDowned() && !It->IsHunting())
			{
				Guards.Add(*It);
			}
		}
		const FVector LeaderLoc = Leader->GetActorLocation();
		Guards.Sort([&LeaderLoc](const AHVGangAIController& A, const AHVGangAIController& B)
		{
			return FVector::DistSquared(A.GetPawn()->GetActorLocation(), LeaderLoc) < FVector::DistSquared(B.GetPawn()->GetActorLocation(), LeaderLoc);
		});
		for (int32 i = 0; i < Guards.Num(); ++i)
		{
			Guards[i]->BeginEscort(Leader, i, Guards.Num());
		}
		break;
	}
	case EHVMissionActionType::PostEvent:
		PostEvent(Action.EventName);
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------ mission passed card + chain

void UHVMissionSubsystem::SetStoryLock(bool bLock)
{
	if (bLocked == bLock)
	{
		return;
	}
	bLocked = bLock;
	if (AHVPlayerController* PC = GetController())
	{
		PC->SetStoryLock(bLock); // move/look ignored + the character flag (touch buttons call the character directly)
	}
}

bool UHVMissionSubsystem::PlayCard(const FText& Heading, const FText& Title, const TArray<FText>& Details, float FadeIn, float Hold, float FadeOut)
{
	const AHVPlayerController* PC = GetController();
	UHVMissionPassedWidget* Card = PC ? PC->GetMissionPassedWidget() : nullptr;
	if (!Card)
	{
		return false;
	}
	// BP equivalent: Bind Event to the widget's "On Fully Black" / "On Finished".
	Card->OnFullyBlack.AddUniqueDynamic(this, &UHVMissionSubsystem::HandleCardBlack);
	Card->OnFinished.AddUniqueDynamic(this, &UHVMissionSubsystem::HandleCardFinished);
	Card->PlayCard(Heading, Title, Details, FadeIn, Hold, FadeOut);
	return true;
}

void UHVMissionSubsystem::CompleteMission()
{
	if (!Data || bMissionPassed || bFailed)
	{
		return;
	}
	bMissionPassed = true;
	bCardShowing = true;
	CardMode = ECardMode::Passed;
	UE_LOG(LogTemp, Log, TEXT("HVMission: MISSION PASSED %s"), *Data->GetName());
	SetStoryLock(true);
	OnMissionPassed.Broadcast(Data);
	// {Cops} / {Time} style tokens: the asset owns the words, the raid fills the numbers. BP equivalent: "Format Text".
	TArray<FText> Details = Data->PassedDetails;
	if (CardFormatArgs.Num() > 0)
	{
		for (FText& Detail : Details)
		{
			Detail = FText::Format(Detail, CardFormatArgs);
		}
	}
	if (!PlayCard(Data->PassedHeading, Data->MissionTitle, Details, Data->CardFadeIn, Data->CardHold, Data->CardFadeOut))
	{
		CloseCard(); // no widget (no player controller): skip straight on
	}
}

void UHVMissionSubsystem::CloseCard()
{
	bCardShowing = false;
	CardMode = ECardMode::None;
	SetStoryLock(false);
	OnMissionPassedClosed.Broadcast();

	// World actions that waited for the card (Bhai walks, guards escort).
	const TArray<FHVMissionAction> Pending = MoveTemp(PendingAfterCard);
	PendingAfterCard.Reset();
	for (const FHVMissionAction& Action : Pending)
	{
		RunAction(Action);
	}

	// Chain: free play, then the transition. Empty NextMission = the story stops here.
	if (Data && !Data->NextMission.IsNull())
	{
		const float Delay = FMath::FRandRange(Data->NextMissionDelay.X, FMath::Max(Data->NextMissionDelay.X, Data->NextMissionDelay.Y));
		UE_LOG(LogTemp, Log, TEXT("HVMission: next mission in %.0f s"), Delay);
		// BP equivalent: "Set Timer by Event" (once).
		GetWorld()->GetTimerManager().SetTimer(WaitTimer, this, &UHVMissionSubsystem::BeginTransition, FMath::Max(0.1f, Delay), false);
	}
}

void UHVMissionSubsystem::BeginTransition()
{
	GetWorld()->GetTimerManager().ClearTimer(WaitTimer);
	if (bTransitioning || !Data)
	{
		return;
	}
	PendingNext = Data->NextMission.LoadSynchronous(); // a small data asset: a sync load is fine
	if (!PendingNext)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVMission: NextMission of %s could not be loaded - the chain stops."), *Data->GetName());
		return;
	}
	bTransitioning = true;
	CardMode = ECardMode::Transition;
	SetStoryLock(true);
	const FVector Times = Data->TransitionTimes;
	if (!PlayCard(Data->TransitionText, FText::GetEmpty(), TArray<FText>(), Times.X, Times.Y, Times.Z))
	{
		HandleCardBlack();
		HandleCardFinished();
	}
}

void UHVMissionSubsystem::HandleCardBlack()
{
	if (CardMode != ECardMode::Transition || !PendingNext)
	{
		return;
	}
	// The screen is black: swap the world behind it. Night look from the mission that just ended (it owns the "Raat ko...").
	if (Data && Data->NightPreset)
	{
		if (UHVAtmosphereSubsystem* Atmos = GetWorld()->GetSubsystem<UHVAtmosphereSubsystem>())
		{
			Atmos->ApplyPreset(Data->NightPreset, 0.f);
		}
	}
	UHVMissionDataAsset* Next = PendingNext;
	PendingNext = nullptr;
	StartMission(Next, /*bChained*/ true); // money is NOT reset
}

void UHVMissionSubsystem::HandleCardFinished()
{
	if (CardMode == ECardMode::Passed)
	{
		CloseCard();
		return;
	}
	if (CardMode == ECardMode::Transition)
	{
		CardMode = ECardMode::None;
		bTransitioning = false;
		SetStoryLock(false);
		// The new mission's title banner ("GANG WAR AT THE ADDA").
		const AHVPlayerController* PC = GetController();
		if (Data && !Data->StartBannerTitle.IsEmpty() && PC && PC->GetHUDWidget())
		{
			PC->GetHUDWidget()->ShowToast(Data->StartBannerTitle, Data->StartBannerSeconds);
		}
	}
}

void UHVMissionSubsystem::SkipNextMissionWait()
{
	if (bCardShowing)
	{
		const AHVPlayerController* PC = GetController();
		if (UHVMissionPassedWidget* Card = PC ? PC->GetMissionPassedWidget() : nullptr)
		{
			Card->StopCard(); // fires OnFinished -> CloseCard -> starts the wait timer
		}
		else
		{
			CloseCard();
		}
	}
	if (GetWorld()->GetTimerManager().IsTimerActive(WaitTimer))
	{
		BeginTransition();
	}
}

void UHVMissionSubsystem::StartNextMissionNow()
{
	if (bCardShowing)
	{
		SkipNextMissionWait();
		return;
	}
	BeginTransition(); // works even before the mission is passed (dev shortcut)
}

float UHVMissionSubsystem::GetNextMissionWaitLeft() const
{
	const FTimerManager& Timers = GetWorld()->GetTimerManager();
	return Timers.IsTimerActive(WaitTimer) ? Timers.GetTimerRemaining(WaitTimer) : -1.f;
}

FText UHVMissionSubsystem::GetNextMissionPreviewTitle()
{
	if (!Data)
	{
		return FText::GetEmpty();
	}
	if (CachedPreviewFor.Get() != Data)
	{
		// Once per mission: the soft reference is loaded at most here and again in BeginTransition (already in memory then).
		CachedPreviewFor = Data;
		CachedPreviewTitle = FText::GetEmpty();
		if (const UHVMissionDataAsset* Next = Data->NextMission.LoadSynchronous())
		{
			CachedPreviewTitle = Next->StartBannerTitle.IsEmpty() ? Next->MissionTitle : Next->StartBannerTitle;
		}
	}
	return CachedPreviewTitle;
}

// ------------------------------------------------------------------ fail / misc

void UHVMissionSubsystem::FailMission()
{
	FailMissionWithReason(HVMissionFail::Died());
}

void UHVMissionSubsystem::FailMissionWithReason(FName Reason)
{
	if (bFailed)
	{
		return;
	}
	bFailed = true;
	FailReason = Reason;
	SetStep(HVMissionEvents::FailedStepId());
	OnMissionFailed.Broadcast();
}

void UHVMissionSubsystem::RestartLevel()
{
	// Phase 2: while the raid runs, a fail restarts in place (the encounter resets the street) instead of reloading.
	if (bFailed && RestartOverride.IsBound() && RestartOverride.Execute())
	{
		return;
	}
	ReloadLevel();
}

void UHVMissionSubsystem::ReloadLevel()
{
	// BP equivalent: "Open Level (by Name)" with the current level name.
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void UHVMissionSubsystem::ResumeStep(FName StepId)
{
	if (!Data || !Data->FindStep(StepId))
	{
		UE_LOG(LogTemp, Warning, TEXT("HVMission: ResumeStep '%s' - no such step."), *StepId.ToString());
		return;
	}
	bFailed = false;
	FailReason = NAME_None;
	SetStep(StepId);
	OnMissionResumed.Broadcast(StepId); // BP equivalent: Call "On Mission Resumed"
}

void UHVMissionSubsystem::JumpToStep(FName StepId)
{
	if (Data && Data->FindStep(StepId))
	{
		SetStep(StepId);
	}
}

UDataTable* UHVMissionSubsystem::GetDialogueTable() const
{
	return Data ? Data->DialogueTable.Get() : nullptr;
}

TArray<FName> UHVMissionSubsystem::GetStepIds() const
{
	TArray<FName> Ids;
	if (Data)
	{
		for (const FHVMissionStep& Step : Data->Steps)
		{
			Ids.Add(Step.StepId);
		}
	}
	return Ids;
}

void UHVMissionSubsystem::AddMoney(int32 Amount)
{
	if (AHVPlayerCharacter* Player = GetPlayer())
	{
		Player->AddMoney(Amount);
	}
}

bool UHVMissionSubsystem::TrySpend(int32 Amount)
{
	AHVPlayerCharacter* Player = GetPlayer();
	return Player && Player->TrySpendMoney(Amount);
}

int32 UHVMissionSubsystem::GetMoney() const
{
	const AHVPlayerCharacter* Player = GetPlayer();
	return Player ? Player->GetMoney() : 0;
}
