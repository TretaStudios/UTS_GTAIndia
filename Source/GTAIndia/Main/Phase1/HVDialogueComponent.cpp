#include "Phase1/HVDialogueComponent.h"

#include "Core/HVMissionSubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Phase1/HVDialogueSubsystem.h"

UHVDialogueComponent::UHVDialogueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UDataTable* UHVDialogueComponent::GetDialogueTable() const
{
	if (DialogueTableOverride)
	{
		return DialogueTableOverride;
	}
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	return Mission ? Mission->GetDialogueTable() : nullptr;
}

FName UHVDialogueComponent::PickDialogueRow() const
{
	if (!RowOverride.IsNone())
	{
		return RowOverride;
	}
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	if (Mission)
	{
		if (const FName* Row = StepDialogueRows.Find(Mission->GetCurrentStepId()))
		{
			return *Row;
		}
	}
	return IdleRow;
}

bool UHVDialogueComponent::CanInteract_Implementation(APawn* Interactor) const
{
	const UWorld* World = GetWorld();
	const UHVMissionSubsystem* Mission = World ? World->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	const UHVDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UHVDialogueSubsystem>() : nullptr;
	if (!Mission || Mission->IsFailed() || !Dialogue || Dialogue->IsDialogueActive() || bTalkBlocked)
	{
		return false;
	}
	// Clean gate: the step's NPC (Bhai during ReturnToBhai) won't talk while a cop is onto you.
	if (Mission->IsActorBlockedByWanted(GetOwner()))
	{
		return false;
	}
	return !PickDialogueRow().IsNone() && GetDialogueTable() != nullptr;
}

void UHVDialogueComponent::Interact_Implementation(APawn* Interactor)
{
	UHVDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UHVDialogueSubsystem>() : nullptr;
	AActor* Owner = GetOwner();
	if (!Dialogue || !Interactor || !Owner)
	{
		return;
	}
	if (bFacePlayerOnInteract)
	{
		const FRotator Look = (Interactor->GetActorLocation() - Owner->GetActorLocation()).Rotation();
		Owner->SetActorRotation(FRotator(0.f, Look.Yaw, 0.f));
	}
	Dialogue->StartDialogue(GetDialogueTable(), PickDialogueRow());
}
