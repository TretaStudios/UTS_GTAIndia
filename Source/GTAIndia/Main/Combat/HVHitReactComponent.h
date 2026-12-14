// Procedural hit reaction: when a character is hit and NO hit-react montage is assigned, the hit body part flinches.
// For ~0.3 s only the bones from the hit bone outward (head / chest+arms / one arm) blend to physics and get one small
// push in the hit direction, then blend back to the animation. Legs stay animated, so he keeps standing and moving.
// Uses the physics asset that death ragdolls already use: no new assets.
//
// Mobile budget (Docs/Combat/Plan_HitReact.md): at most MaxActiveFlinches in the whole game, skipped off-screen or far
// from the camera, no per-frame code while idle (a short 30 Hz timer runs only during the blend).
// BP equivalent: "Set All Bodies Below Simulate Physics" + "Set All Bodies Below Physics Blend Weight" + "Add Impulse",
// blended back on a short timer.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HVHitReactComponent.generated.h"

class USkeletalMeshComponent;

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVHitReactComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVHitReactComponent();

	/**
	 * Flinch at the hit. HitBone: the bone that was hit (None = picked from HitLocation). Direction: the push (attacker ->
	 * victim, or the bullet direction). bMelee picks MeleeImpulse, else GunImpulse. Returns true if a flinch started.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|HitReact")
	bool Flinch(FName HitBone, FVector HitLocation, FVector Direction, bool bMelee);

	/** Ends a running flinch now. bForRagdoll: death is taking over the bodies, leave them simulating. */
	void StopFlinch(bool bForRagdoll);

	UFUNCTION(BlueprintPure, Category = "Hafta|HitReact")
	bool IsFlinching() const { return !ActiveBone.IsNone(); }

	/** Flinches running in the whole game right now (dev menu). */
	static int32 GetActiveCount();

	// --- Tuning (class defaults on any character Blueprint) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact")
	bool bEnableFlinch = true;

	/** Seconds from the hit back to full animation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact", meta = (ClampMin = "0.05"))
	float FlinchTime = 0.3f;

	/** How loose the hit part goes (0 = no visible flinch, 1 = fully floppy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact", meta = (ClampMin = "0", ClampMax = "1"))
	float FlinchMaxWeight = 0.6f;

	/** Push on the hit bone (velocity change, cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact")
	float MeleeImpulse = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact")
	float GunImpulse = 250.f;

	/** No flinch beyond this distance from the camera (cm) or when off-screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact")
	float MaxDistance = 2500.f;

	/** Bones that can flinch (they and everything below them). A hit elsewhere uses the closest of these. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HitReact")
	TArray<FName> FlinchBones = { TEXT("head"), TEXT("spine_03"), TEXT("upperarm_l"), TEXT("upperarm_r") };

	/** Whole-game cap of flinches at the same time (mobile). Extra hits still get hit-stop and the shove. */
	static int32 MaxActiveFlinches;

	/** Dev menu switch for all characters. */
	static bool bGlobalEnable;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FName PickBone(USkeletalMeshComponent* Mesh, FName HitBone, const FVector& HitLocation) const;
	bool IsWorthIt(USkeletalMeshComponent* Mesh) const;
	void StepBlend();
	void Release();

	FName ActiveBone = NAME_None;
	float StartTime = 0.f;
	bool bRestoreQueryOnly = false;
	FTimerHandle BlendTimer;
};
