// Anything the player can press Interact on (Bhai, shopkeeper, later the van and tea stall).
// BP equivalent: a Blueprint Interface with three functions. Implement them on the actor (C++ or Blueprint).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "HVInteractable.generated.h"

class AActor;

UINTERFACE(BlueprintType, MinimalAPI)
class UHVInteractable : public UInterface
{
	GENERATED_BODY()
};

class GTAINDIA_API IHVInteractable
{
	GENERATED_BODY()

public:
	/**
	 * The object that implements this interface for an actor: the actor itself, else the first of its components
	 * that does (e.g. UHVDialogueComponent on an NPC). nullptr if none. Call Execute_* on the result.
	 * BP equivalent: "Does Object Implement Interface" on the actor, then on each component.
	 */
	static UObject* Find(AActor* Actor);

	/** Whether the prompt shows and Interact is allowed right now. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hafta|Interaction")
	bool CanInteract(APawn* Interactor) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hafta|Interaction")
	void Interact(APawn* Interactor);

	/** HUD prompt text. Comes from a designer-set property, never hard-coded Hindi. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hafta|Interaction")
	FText GetPromptText() const;
};
