// Haptics (phone vibration / gamepad rumble) tuning: one entry per game event.
// BP equivalent: a Primary Data Asset with a struct variable per event. The asset is DA_Haptics
// (Content/Main/Data/Haptics), set on BP_HVPlayerController -> Hafta|Haptics -> Haptics Data.
// The FFE_* assets hold the actual vibration curves (open one in the editor to reshape it).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVHapticsData.generated.h"

class UForceFeedbackEffect;

/** One haptic event: which curve to play, how strong, and how often at most. */
USTRUCT(BlueprintType)
struct FHVHapticEvent
{
	GENERATED_BODY()

	/** The vibration curve. Empty = this event never vibrates. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics")
	TObjectPtr<UForceFeedbackEffect> Effect = nullptr;

	/** Multiplies the curve (on top of the player's Strength setting). 1 = the curve as drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Scale = 1.f;

	/** Real-time seconds before this event may vibrate again (stops auto-fire turning into one long buzz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics", meta = (ClampMin = "0.0"))
	float MinInterval = 0.f;

	FHVHapticEvent() = default;
	FHVHapticEvent(float InScale, float InMinInterval) : Scale(InScale), MinInterval(InMinInterval) {}
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVHapticsData : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Every player gun shot (inventory OnShotFired). Keep it short: auto-fire repeats it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics")
	FHVHapticEvent Fire = FHVHapticEvent(1.f, 0.07f);

	/** The player gets punched / kicked (CombatComponent OnHitReceived). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics")
	FHVHapticEvent MeleeHitTaken = FHVHapticEvent(1.f, 0.12f);

	/**
	 * Optional: any other health loss (bullets). Empty by default. Skipped when a melee hit just vibrated,
	 * so a punch never buzzes twice.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics")
	FHVHapticEvent BulletHitTaken = FHVHapticEvent(0.8f, 0.2f);

	/** The player dies (HealthComponent OnDied). Plays even if the game is paused. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Haptics")
	FHVHapticEvent Death = FHVHapticEvent(1.f, 0.f);
};
