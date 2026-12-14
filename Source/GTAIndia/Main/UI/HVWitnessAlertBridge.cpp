#include "UI/HVWitnessAlertBridge.h"

#include "Core/HVGameMode.h"
#include "Engine/World.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "TimerManager.h"
#include "UI/HVAlertMarkerSubsystem.h"
#include "UI/HVScreenMarkerTypes.h"

bool UHVWitnessAlertBridge::ShouldCreateSubsystem(UObject* Outer) const
{
	// Game worlds only (PIE / packaged), not editor preview worlds.
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

void UHVWitnessAlertBridge::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// BP equivalent: Set Timer by Event (looping) -> Rescan.
	InWorld.GetTimerManager().SetTimer(RescanTimer, this, &UHVWitnessAlertBridge::Rescan, FMath::Max(0.1f, RescanInterval), true, 0.2f);
}

void UHVWitnessAlertBridge::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RescanTimer);
	}
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Bound)
	{
		if (UHVWitnessComponent* W = Weak.Get())
		{
			W->OnStateChanged.RemoveAll(this);
		}
	}
	Bound.Reset();
	Handles.Reset();
	Super::Deinitialize();
}

void UHVWitnessAlertBridge::Rescan()
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	if (!Police)
	{
		return;
	}
	Bound.RemoveAll([](const TWeakObjectPtr<UHVWitnessComponent>& W) { return !W.IsValid(); });
	for (UHVWitnessComponent* W : Police->GetWitnesses())
	{
		if (W && !Bound.Contains(W))
		{
			Bound.Add(W);
			W->OnStateChanged.AddUniqueDynamic(this, &UHVWitnessAlertBridge::HandleWitnessStateChanged); // BP: Bind Event
			ApplyState(W, W->GetState()); // he may already be running to the phone
		}
	}
}

void UHVWitnessAlertBridge::HandleWitnessStateChanged(UHVWitnessComponent* Witness, EHVWitnessState NewState)
{
	ApplyState(Witness, NewState);
}

void UHVWitnessAlertBridge::ApplyState(UHVWitnessComponent* Witness, EHVWitnessState State)
{
	UWorld* World = GetWorld();
	AActor* Owner = Witness ? Witness->GetOwner() : nullptr;
	UHVAlertMarkerSubsystem* Alerts = World ? World->GetSubsystem<UHVAlertMarkerSubsystem>() : nullptr;
	if (!Owner || !Alerts)
	{
		return;
	}
	const AHVGameMode* GM = World->GetAuthGameMode<AHVGameMode>();
	const UHVScreenMarkerStyleSet* Styles = GM ? GM->MarkerStyles.Get() : nullptr;
	const FName* StyleId = Styles ? Styles->WitnessStateStyles.Find(State) : nullptr;

	// Drop the old alert first (the style may change between states).
	if (const int32* Old = Handles.Find(Owner))
	{
		Alerts->RemoveAlert(*Old);
		Handles.Remove(Owner);
	}
	if (StyleId && !StyleId->IsNone())
	{
		Handles.Add(Owner, Alerts->AddAlert(Owner, *StyleId));
	}
}
