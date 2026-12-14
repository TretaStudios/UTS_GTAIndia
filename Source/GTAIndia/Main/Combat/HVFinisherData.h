// Cinematic finisher tuning as a Data Asset (DA_Finishers): the paired attacker/victim montages, how the two bodies
// line up, when the kill lands, slow-mo, and the procedural camera shots. Add a new finisher = add a row here, no C++.
// The trigger (3 perfect punches today, a close-range pistol kill later) only decides WHEN the FINISH prompt shows;
// the row is picked by the weapon in the player's hand (RequiredWeapon).
// BP equivalent: a Data Asset Blueprint holding arrays of structs.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVFinisherData.generated.h"

class UAnimMontage;
class UCameraShakeBase;

/** Which weapon a finisher row is for. Fists = melee streak (now). Pistol = close-range gun finisher (future rows). */
UENUM(BlueprintType)
enum class EHVFinisherWeapon : uint8
{
	Fists,
	Pistol,
	Any
};

/** One candidate camera shot. The finisher tests every shot for a clear view and picks the best one. */
USTRUCT(BlueprintType)
struct FHVFinisherShot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	FName Name = TEXT("Shot");

	/** Angle around the pair (deg). 0 = behind the attacker looking at the victim, +-90 = side on, 180 = behind the victim. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	float Yaw = 90.f;

	/** Distance from the pair's centre (cm). Grows on its own if the two fly apart (FrameMargin). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "50"))
	float Distance = 280.f;

	/** Camera height above the look-at point (cm). Negative = low angle looking up (heroic). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	float Height = -20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "20", ClampMax = "110"))
	float FOV = 55.f;

	/** Slow orbit over the whole finisher (deg; sign = direction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	float OrbitDegrees = 15.f;

	/** Slow dolly toward the pair over the whole finisher (cm; negative = pull out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	float DollyIn = 40.f;

	/** Tie breaker when several shots are equally clear (higher wins). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	float Preference = 1.f;
};

/** One paired finisher (attacker + victim animation). */
USTRUCT(BlueprintType)
struct FHVFinisherEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher")
	FName Id = TEXT("Finisher");

	/** Picked only when the player holds this weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher")
	EHVFinisherWeapon RequiredWeapon = EHVFinisherWeapon::Fists;

	/** Random pick weight among rows that match the weapon. 0 = never picked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Player's montage (DefaultSlot, root motion on: the attacker really moves). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Anim")
	TObjectPtr<UAnimMontage> AttackerMontage = nullptr;

	/** Victim's montage, started on the same frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Anim")
	TObjectPtr<UAnimMontage> VictimMontage = nullptr;

	/** Both montages play at this rate (keep them in sync). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Anim", meta = (ClampMin = "0.1"))
	float PlayRate = 1.f;

	// --- Alignment: where the victim stands relative to the attacker when both anims start ---

	/** Victim distance in front of the attacker (cm, capsule centre to capsule centre). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align")
	float VictimDistance = 75.f;

	/** Victim sideways offset (cm, + = attacker's right). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align")
	float VictimSideOffset = 0.f;

	/** Victim yaw relative to the attacker (180 = face to face). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align")
	float VictimYaw = 180.f;

	/** Extra turn of the ATTACKER's mesh while the finisher plays (degrees, + = right). Fixes an anim that faces the
	 *  wrong way without re-importing it. The root motion turns with the mesh. Live tweak: dev menu Combat > Finisher. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align", meta = (ClampMin = "-180", ClampMax = "180"))
	float AttackerYawOffset = 0.f;

	/** Same for the VICTIM's mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align", meta = (ClampMin = "-180", ClampMax = "180"))
	float VictimYawOffset = 0.f;

	/** Seconds both bodies slide/turn into place before the anims start (hidden under the camera blend). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align", meta = (ClampMin = "0"))
	float AlignTime = 0.15f;

	/** How far the root motion carries the attacker forward (cm). Filled by setup_finisher.py; the camera plans with it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align")
	float AttackerTravel = 0.f;

	/** How far the root motion throws the victim BACK (cm). The layout looks for this much free floor behind him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align")
	float VictimTravel = 0.f;

	// --- Timing (seconds into the montage at PlayRate 1) ---

	/** The big hit lands: slow-mo, shake, camera punch-in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Timing")
	float ImpactTime = 1.75f;

	/** Victim dies (existing death path: ragdoll, police, encounter count). Keep it after he is on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Timing")
	float DeathTime = 2.95f;

	/** Gameplay camera starts blending back this many seconds before the attacker montage ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Timing", meta = (ClampMin = "0"))
	float CameraReturnLead = 0.5f;

	// --- Impact feel ---

	/** World speed during the slow-mo on the impact (0.3 = 30%). 1 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact", meta = (ClampMin = "0.05", ClampMax = "1"))
	float SlowMoScale = 0.3f;

	/** Real seconds the slow-mo lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact", meta = (ClampMin = "0"))
	float SlowMoDuration = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact")
	TSubclassOf<UCameraShakeBase> ImpactShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact")
	float ImpactShakeScale = 1.f;

	/** Camera FOV drop at the impact (deg). 0 = no punch-in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact", meta = (ClampMin = "0"))
	float PunchInFOV = 10.f;

	/** Game seconds to zoom in, then to ease back out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact", meta = (ClampMin = "0.01"))
	float PunchInTime = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Impact", meta = (ClampMin = "0.01"))
	float PunchOutTime = 0.6f;

	/** Only these camera shots (by Name). Empty = all shots of the data asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	TArray<FName> AllowedShots;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVFinisherDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UHVFinisherDataAsset();

	/** Every finisher. One row now; add pairs later without code. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher")
	TArray<FHVFinisherEntry> Finishers;

	// --- Trigger (melee streak) ---

	/** Perfect punches in a row on the SAME enemy (no miss, no hit taken, each chained inside the combo window) that
	 *  OPEN the finisher window. The next PUNCH press is then the finisher: 2 = the 3rd hit is the finisher. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Trigger", meta = (ClampMin = "1"))
	int32 RequiredPerfectHits = 2;

	/** Seconds the finisher window stays open (PUNCH shows FINISH). Long enough to tap a bit late on a phone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Trigger", meta = (ClampMin = "0.2"))
	float PromptDuration = 1.5f;

	/** Max seconds between two hits of a streak (on top of the combo's own chain rule). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Trigger", meta = (ClampMin = "0.1"))
	float MaxGapBetweenHits = 1.2f;

	/** The streak target can't die from normal punches while a streak is running (stays at >= 1 HP), so the 3rd
	 *  perfect hit always opens the prompt instead of killing him. Off = a weak enemy may just die. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Trigger")
	bool bKeepStreakTargetAlive = true;

	/** Civilians can be finished too (off: only enemies). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Trigger")
	bool bAllowCivilians = false;

	/** Start refused when the target is farther than this (cm) when the button is pressed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Trigger", meta = (ClampMin = "50"))
	float MaxStartDistance = 300.f;

	// --- Prompt (C++ widget over the enemy; tap it on touch) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Prompt")
	FText PromptText = NSLOCTEXT("Hafta", "FinisherPrompt", "FINISH");

	/** Shown under the prompt on PC / gamepad (keyboard F or V, gamepad Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Prompt")
	FText PromptKeyHint = NSLOCTEXT("Hafta", "FinisherKeyHint", "[F]");

	/** cm above the enemy's head. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Prompt")
	float PromptHeight = 45.f;

	/** Pulses per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Prompt", meta = (ClampMin = "0"))
	float PromptPulseSpeed = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Prompt")
	FLinearColor PromptColor = FLinearColor(1.f, 0.25f, 0.1f, 1.f);

	// --- Placement ---

	/** Rotations (deg) of the pair layout tried when the space behind the victim is blocked, in order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Align")
	TArray<float> LayoutYawTries = { 0.f, 35.f, -35.f, 70.f, -70.f, 120.f, -120.f, 180.f };

	// --- Camera ---

	/** Off = keep the gameplay camera (cheapest; still slow-mo + shake). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	bool bUseCinematicCamera = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	TArray<FHVFinisherShot> Shots;

	/** Seconds from the gameplay camera to the cinematic shot, and back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "0"))
	float CameraBlendIn = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "0"))
	float CameraBlendOut = 0.5f;

	/** Look-at point height above the feet (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	float LookAtHeight = 95.f;

	/** How fast the look-at point follows the two bodies (higher = snappier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "0.5"))
	float LookAtFollowSpeed = 5.f;

	/** The camera backs off so both bodies fit: distance >= separation x this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "0"))
	float FrameMargin = 1.25f;

	/** Probe sphere so the camera never sits inside a wall (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera", meta = (ClampMin = "1"))
	float CameraProbeRadius = 12.f;

	/** Hide the touch buttons during the cinematic (clean frame); they come back when it ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher|Camera")
	bool bHideTouchControls = true;

	// --- Safety ---

	/** Hard stop (real seconds) if a montage never ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher", meta = (ClampMin = "1"))
	float SafetyTimeout = 8.f;
};
