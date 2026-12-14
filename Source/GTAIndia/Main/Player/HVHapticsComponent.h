// Haptics: vibrates the phone (or rumbles a gamepad) on player shots, hits taken and death.
// Lives on AHVPlayerController (so it survives the pawn dying / respawning) and listens to the possessed pawn's
// delegates only; it never changes combat code. The player's on/off + strength come from UHVPlayerSettings and are
// applied through the controller's own bForceFeedbackEnabled / ForceFeedbackScale.
// BP equivalent: an Actor Component on the Player Controller with "Bind Event to OnShotFired / OnHitReceived /
// OnDied" nodes that each call "Client Play Force Feedback".

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HVHapticsComponent.generated.h"

class APawn;
class UForceFeedbackEffect;
class UHVHapticsData;
struct FHVHapticEvent;

/** Which DA_Haptics entry to play. Append-only. */
UENUM(BlueprintType)
enum class EHVHapticEvent : uint8
{
	Fire,
	MeleeHitTaken,
	BulletHitTaken,
	Death
};

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVHapticsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVHapticsComponent();

	/** Curves + scale + rate limit per event. Empty = no haptics at all. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics")
	TObjectPtr<UHVHapticsData> HapticsData = nullptr;

	/** Unbinds from the old pawn and listens to this one. nullptr = just unbind. Called by the controller on possess. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Haptics")
	void BindToPawn(APawn* NewPawn);

	/** Plays one event now (respects the event's MinInterval and the player's settings). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Haptics")
	void PlayEvent(EHVHapticEvent Event);

	/** Copies UHVPlayerSettings (vibration on/off, strength) onto the owning controller. Call after changing them. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Haptics")
	void ApplySettings();

	/**
	 * Tool helper (used by setup_haptics.py): replaces Effect's curves with ONE channel (all 4 motors) through Keys
	 * (X = seconds, Y = strength 0..1). bSmooth = auto-cubic keys, else straight lines. Marks the asset dirty.
	 * BP equivalent: opening the FFE asset and drawing the curve by hand.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Haptics|Tools")
	static void SetEffectCurve(UForceFeedbackEffect* Effect, const TArray<FVector2D>& Keys, bool bSmooth);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Delegate handlers. UFUNCTION so AddDynamic can find them (BP equivalent: Custom Events bound to dispatchers).
	UFUNCTION() void HandleShotFired();
	UFUNCTION() void HandleHitReceived(AActor* Attacker);
	UFUNCTION() void HandleHealthChanged(float NewHealth, float Delta, AActor* DamageCauser);
	UFUNCTION() void HandleDied(AActor* Victim, AActor* Killer);

	const FHVHapticEvent* GetEventData(EHVHapticEvent Event) const;

	/** The FFE to actually play: the asset itself at Scale 1, else a transient copy with Scale baked into its curves. */
	UForceFeedbackEffect* GetScaledEffect(EHVHapticEvent Event, const FHVHapticEvent& Data);

	TWeakObjectPtr<APawn> BoundPawn;

	/** Real time (seconds) each event last played; index = EHVHapticEvent. */
	TArray<double> LastPlayTime;

	/** Scaled copies, built once per event (index = EHVHapticEvent). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UForceFeedbackEffect>> ScaledEffects;

	/** Which source asset + scale each cached copy was built from (rebuild if DA_Haptics changes at runtime). */
	TArray<TPair<TWeakObjectPtr<UForceFeedbackEffect>, float>> ScaledFrom;
};
