#include "Player/HVInteractionComponent.h"

#include "Core/HVMissionSubsystem.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Phase1/HVInteractable.h"
#include "Player/HVPlayerCharacter.h"
#include "TimerManager.h"

UHVInteractionComponent::UHVInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHVInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	// BP equivalent: "Set Timer by Event" (looping). Random start offset not needed: there is only one player.
	GetWorld()->GetTimerManager().SetTimer(ScanTimer, this, &UHVInteractionComponent::Scan, ScanInterval, true);
}

void UHVInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UHVInteractionComponent::Scan()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	UWorld* World = GetWorld();
	if (!Pawn || !World)
	{
		return;
	}

	// No prompts during a dialogue or after the mission failed.
	const UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>();
	const AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(Pawn);
	if ((Dialogue && Dialogue->IsDialogueActive()) || (Mission && Mission->IsFailed()) || (HVPlayer && HVPlayer->IsInputLocked()))
	{
		SetFocus(nullptr, FText::GetEmpty());
		return;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVInteractScan), false, Pawn);
	World->OverlapMultiByObjectType(Overlaps, Pawn->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

	AActor* Best = nullptr;
	UObject* BestHandler = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		UObject* Handler = IHVInteractable::Find(Candidate); // the actor itself or one of its components
		if (!Handler)
		{
			continue;
		}
		if (!IHVInteractable::Execute_CanInteract(Handler, Pawn))
		{
			continue;
		}
		const FVector ToTarget = Candidate->GetActorLocation() - Pawn->GetActorLocation();
		const float Dist = ToTarget.Size2D();
		if (Dist > KINDA_SMALL_NUMBER && FVector::DotProduct(Pawn->GetActorForwardVector(), ToTarget.GetSafeNormal2D()) < MinFacingDot)
		{
			continue;
		}
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Candidate;
			BestHandler = Handler;
		}
	}

	SetFocus(Best, BestHandler ? IHVInteractable::Execute_GetPromptText(BestHandler) : FText::GetEmpty());
}

void UHVInteractionComponent::SetFocus(AActor* NewFocus, const FText& Prompt)
{
	if (Focus.Get() == NewFocus && FocusPrompt.EqualTo(Prompt))
	{
		return;
	}
	Focus = NewFocus;
	FocusPrompt = Prompt;
	OnFocusChanged.Broadcast(NewFocus, Prompt);
}

bool UHVInteractionComponent::TryInteract()
{
	UWorld* World = GetWorld();
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!World || !Pawn)
	{
		return false;
	}
	// Interact doubles as "next line" while talking (E / gamepad button on PC).
	if (UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>())
	{
		if (Dialogue->IsDialogueActive())
		{
			Dialogue->Advance();
			return true;
		}
	}
	if (const AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(Pawn); HVPlayer && HVPlayer->IsInputLocked())
	{
		return false; // MISSION PASSED card / transition: no new interactions (dialogue can still advance above)
	}
	AActor* Target = Focus.Get();
	UObject* Handler = IHVInteractable::Find(Target);
	if (!Handler || !IHVInteractable::Execute_CanInteract(Handler, Pawn))
	{
		return false;
	}
	IHVInteractable::Execute_Interact(Handler, Pawn);
	return true;
}
