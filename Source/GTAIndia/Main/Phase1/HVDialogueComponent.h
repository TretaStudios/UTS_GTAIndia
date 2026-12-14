// "This character can be talked to." Add it to any NPC (Bhai, Gupta, a cop you can bribe later). Which dialogue row
// starts depends on the current mission step, via a designer-editable map (StepId -> start row). Replaces the old
// AHVMissionNPC class: talking is now a component, not a class you must inherit from.
// BP equivalent: an Actor Component that implements the "Interactable" Blueprint Interface.
// The player's UHVInteractionComponent finds it through IHVInteractable::Find (actor first, then its components).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Phase1/HVInteractable.h"
#include "HVDialogueComponent.generated.h"

class UDataTable;

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVDialogueComponent : public UActorComponent, public IHVInteractable
{
	GENERATED_BODY()

public:
	UHVDialogueComponent();

	// IHVInteractable
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	virtual FText GetPromptText_Implementation() const override { return PromptText; }

	/** While not None, this row is used instead of the step map (Gupta after he paid). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	void SetRowOverride(FName Row) { RowOverride = Row; }

	/** True = can't be talked to right now (Gupta mid-fight). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	void SetTalkBlocked(bool bBlocked) { bTalkBlocked = bBlocked; }

	/** Row to start now; None = nothing to say. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Dialogue")
	FName PickDialogueRow() const;

	/** Override table, else the mission data asset's table. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Dialogue")
	UDataTable* GetDialogueTable() const;

	/** Mission step id -> dialogue row to start when the player interacts during that step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	TMap<FName, FName> StepDialogueRows;

	/** Used when the current step has no entry above. None = no prompt in other steps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FName IdleRow;

	/** HUD prompt (set a Hinglish text in the Blueprint). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FText PromptText = NSLOCTEXT("Hafta", "TalkPrompt", "Talk");

	/** Leave empty to use the mission data asset's table. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	TObjectPtr<UDataTable> DialogueTableOverride = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	bool bFacePlayerOnInteract = true;

private:
	FName RowOverride;
	bool bTalkBlocked = false;
};
