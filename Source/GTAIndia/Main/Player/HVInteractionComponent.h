// Finds the nearest interactable in front of the player (10 Hz timer, no tick) and runs it on TryInteract().
// OnFocusChanged drives the HUD prompt and the touch Interact button.
// BP equivalent: an Actor Component with a looping "Set Timer by Event" -> Sphere Overlap Actors -> pick nearest.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HVInteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnFocusChanged, AActor*, NewFocus, FText, Prompt);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVInteractionComponent();

	/** Bound to IA_Interact / the touch Interact button. While a dialogue is open it advances the dialogue instead. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Interaction")
	bool TryInteract();

	UFUNCTION(BlueprintPure, Category = "Hafta|Interaction")
	AActor* GetFocus() const { return Focus.Get(); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Interaction")
	FText GetFocusPrompt() const { return FocusPrompt; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Interaction")
	FHVOnFocusChanged OnFocusChanged;

	/** Search radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Interaction")
	float Radius = 200.f;

	/** Seconds between scans. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Interaction")
	float ScanInterval = 0.1f;

	/** Dot(owner forward, direction to target) must be at least this. 0 = front half only, -1 = all round. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Interaction", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float MinFacingDot = 0.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Scan();
	void SetFocus(AActor* NewFocus, const FText& Prompt);

	TWeakObjectPtr<AActor> Focus;
	FText FocusPrompt;
	FTimerHandle ScanTimer;
};
