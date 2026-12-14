// Melee tuning as a Data Asset: which montages form the combo, when each one hits, damage, stagger, hit-stop.
// One asset per fighter (DA_Melee_Player, DA_Melee_Gupta), so the player and the shopkeeper share the code but not
// the numbers. Tune everything here without touching C++.
// BP equivalent: a Data Asset Blueprint holding an array of structs.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVMeleeData.generated.h"

class UAnimMontage;
class UCameraShakeBase;

/** Where an attack's hit box comes from. */
UENUM(BlueprintType)
enum class EHVMeleeTraceSource : uint8
{
	AutoLimb,    // the fastest of the data asset's AutoTraceSockets (hands + feet) during the hit window = the striking limb
	Socket,      // the attack's TraceSocket (+ optional TraceSocketEnd), e.g. hand_l for a left jab, foot_r for a kick
	HeldWeapon,  // the static mesh held in a hand (a lathi): its bounds sweep; falls back to AutoLimb when none is held
	FrontSphere  // old: one sphere in front of the body at HitTime
};

/** One attack of the combo. The montages have no anim notifies, so the hit moment is a time (seconds into the montage). */
USTRUCT(BlueprintType)
struct FHVMeleeAttack
{
	GENERATED_BODY()

	/** Hit box source. AutoLimb works for punches and kicks without setup. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace")
	EHVMeleeTraceSource TraceSource = EHVMeleeTraceSource::AutoLimb;

	/** Socket or bone on the attacker's mesh (Socket mode): hand_r, hand_l, foot_r, foot_l, or your own socket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace")
	FName TraceSocket = TEXT("hand_r");

	/** Optional second socket (Socket mode): the box then spans from TraceSocket to this one (forearm, a weapon tip). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace")
	FName TraceSocketEnd = NAME_None;

	/** Half size of the hit box around the socket (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace")
	FVector TraceHalfSize = FVector(14.f, 14.f, 14.f);

	/** Seconds (at PlayRate 1) the hit window stays open after HitTime; the box is swept along the limb's path the
	 *  whole time. 0 = a single check at HitTime. Closes early when the montage ends, is cancelled or interrupted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace", meta = (ClampMin = "0"))
	float HitWindowLength = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	TObjectPtr<UAnimMontage> Montage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee", meta = (ClampMin = "0.1"))
	float PlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float Damage = 15.f;

	/** Seconds into the montage (at PlayRate 1) when the punch connects = the hit window OPENS. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float HitTime = 0.3f;

	/** Seconds into the montage after which the next combo attack may start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float ChainOpenTime = 0.45f;

	/** FrontSphere mode only: hit sphere radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float Radius = 90.f;

	/** FrontSphere mode only: hit sphere centre, in front of the attacker (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float Reach = 100.f;

	/** Shove given to the victim (velocity change, cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float KnockbackImpulse = 250.f;

	/**
	 * Hit reaction the VICTIM plays when THIS attack lands (e.g. a stumble for the light punches, a knockdown for the
	 * finisher). Empty = the victim's own default reaction (HitReactMontage in its data asset), if any.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	TObjectPtr<UAnimMontage> VictimHitReact = nullptr;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVMeleeDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The combo, in order. After the last one the combo starts over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	TArray<FHVMeleeAttack> Attacks;

	/** A press this many seconds BEFORE the chain opens still counts (input buffer). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float BufferTime = 0.3f;

	/** Seconds after an attack ends during which the next press continues the combo (else it restarts at attack 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float ComboResetTime = 0.6f;

	/** When THIS fighter is hit: can't act for this long, and the current attack is cut. 0 = never staggered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float StaggerTime = 0.3f;

	/** AutoLimb candidates (bones or sockets): the fastest one during the hit window is the striking limb. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace")
	TArray<FName> AutoTraceSockets = { TEXT("hand_r"), TEXT("hand_l"), TEXT("foot_r"), TEXT("foot_l") };

	/** Sweeps per second while a hit window is open (mobile: 30 is plenty; the sweep covers the path in between). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Trace", meta = (ClampMin = "10", ClampMax = "60"))
	float TraceRate = 30.f;

	/** Default hit reaction when hit by an attack that has no VictimHitReact of its own. Empty = the procedural
	 *  flinch of the hit body part (UHVHitReactComponent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	TObjectPtr<UAnimMontage> HitReactMontage = nullptr;

	// --- Camera shake (only played when the fighter is the player; classes live in HVCameraShakes.h) ---

	/** Shake when the player starts an attack (swing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Camera")
	TSubclassOf<UCameraShakeBase> AttackShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Camera")
	float AttackShakeScale = 1.f;

	/** Shake when the player's punch lands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Camera")
	TSubclassOf<UCameraShakeBase> HitShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Camera")
	float HitShakeScale = 1.f;

	/** Shake when the player takes a hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Camera")
	TSubclassOf<UCameraShakeBase> DamageShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee|Camera")
	float DamageShakeScale = 1.f;

	UHVMeleeDataAsset();

	/** Real seconds both fighters freeze when a punch lands. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float HitStopTime = 0.06f;

	/** Time dilation during hit-stop (0.05 = almost frozen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float HitStopDilation = 0.05f;

	/** Before each attack, turn toward the nearest enemy in front within this range (cm). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float SoftLockRange = 300.f;

	/** Half-angle (degrees) of the soft lock-on cone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	float SoftLockHalfAngle = 60.f;

	/** The player can't walk while an attack plays (the montages are full body). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Melee")
	bool bLockMovementWhileAttacking = true;
};
