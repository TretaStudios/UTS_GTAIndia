// "I am in cover" for ANY character (player, cops, gang). Holds the reserved cover point and the stance:
//   Low cover:  in cover = crouched, peeking = standing up (shoot over it).
//   High cover: standing; peeking = step out to the open side.
// It does NOT walk the character to the cover: the driver does (AI MoveTo for NPCs, UHVPlayerCoverComponent for the player).
// Same component on both sides, so "is he protected?" means the same for everyone.
//
// Pose mode (Cover v2 step B, SetPoseDriven(true)): while in cover it also
//   - plays the crouch-cover anims (DA_CoverTuning -> Anim) in ALS's "BaseLayer" slot, so the weapon overlay stays on top,
//   - keeps the body turned to the cover, slides it along the cover with AddCoverMoveInput (stops at the cover's end),
//   - steps out / back for high-cover peeks.
// Pose mode is off by default, so NPCs keep their step-2 behaviour until step C switches it on for them.
// It ticks (after physics, so it wins over ALS's own turning) only while pose mode is on and he is in cover.
// BP equivalent: an Actor Component Blueprint with Enter Cover / Leave Cover / Set Peeking + Event Dispatchers + Tick.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Cover/HVCoverTypes.h"
#include "HVCoverUserComponent.generated.h"

class AHVCoverPoint;
class UAnimSequenceBase;
class UHVCoverTuning;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnCoverChanged, AHVCoverPoint*, NewCover);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnPeekChanged, bool, bPeeking, bool, bRightSide);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVCoverUserComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVCoverUserComponent();

	/** Reserve Point and take the cover stance. False = someone else holds it (nothing changes). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	bool EnterCover(AHVCoverPoint* Point);

	/** Release the point and go back to the stance he had before cover. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void LeaveCover();

	/** Come out to shoot (true) or duck back (false). bRightSide = which end to lean out of (high cover). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void SetPeeking(bool bPeek, bool bRightSide = true);

	/** Turn the pose mode on/off (see the top of this file). The player's cover component switches it on. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void SetPoseDriven(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsPoseDriven() const { return bPoseDriven; }

	/** Step D: enemy bullets passed close (UHVCoverSubsystem::ReportShot). NPC brains stay ducked until then. */
	void MarkSuppressed(float UntilTime) { SuppressedUntil = FMath::Max(SuppressedUntil, UntilTime); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsSuppressed() const;

	/**
	 * Slide into cover (step C, AI): plays Anim in the pose slot and glides the body to Target over Duration (ease-out,
	 * swept, so walls stop it). The caller enters cover when it ends (IsSliding() false).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void StartSlide(const FVector& Target, UAnimSequenceBase* Anim, float Duration, float PlayRate = 1.f);

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsSliding() const { return bSliding; }

	/** Pose mode: slide along the cover. World-space stick direction (any length 0..1); added up per frame. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void AddCoverMoveInput(const FVector& WorldInput);

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsInCover() const { return Cover.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsPeeking() const { return Cover.IsValid() && bPeeking; }

	/** The side he faces / leans out of (pose mode: follows the last slide direction). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsPeekingRight() const { return bPeekRight; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	AHVCoverPoint* GetCover() const { return Cover.Get(); }

	/** Standing at the cover (pose mode: touching the cover wall; else within ArriveRadius of the point). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsAtCover() const;

	/** In cover, ducked, and the threat is in front of the cover. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsProtectedFrom(const FVector& ThreatLocation) const;

	/** Where to stand to shoot from this cover (High: stepped out; Low: the point itself). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	FVector GetPeekLocation() const;

	/** Pose mode: at the cover's end and pushing outward (plays the Look anim). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsAtCoverEdge() const { return bPushingEdge; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Cover")
	FHVOnCoverChanged OnCoverChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Cover")
	FHVOnPeekChanged OnPeekChanged;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ApplyStance();
	void SetCrouched(bool bCrouch);
	void UpdateTickState();
	const UHVCoverTuning* GetTuning() const;

	// Pose mode helpers (called from TickComponent).
	void TickSlide(const UHVCoverTuning* T, const FVector& CoverDir, const FVector& Right);
	void TickHighStep(const UHVCoverTuning* T, float DeltaTime);
	void TickFacing(const UHVCoverTuning* T, const FVector& CoverDir, float DeltaTime);
	void TickPoseAnim(const UHVCoverTuning* T, const FVector& Right);
	/** Knee-high probe toward the cover at Offset along it: is there still cover there? */
	bool HasCoverAt(const UHVCoverTuning* T, const FVector& CoverDir, const FVector& AlongOffset) const;
	void PlayPose(UAnimSequenceBase* Anim, const UHVCoverTuning* T);
	/** Is the side he faces along the cover his OWN right (after the pose turn)? Picks the _Right anims. */
	bool IsAnimSideRight(const UHVCoverTuning* T, const FVector& CoverDir) const;

	TWeakObjectPtr<AHVCoverPoint> Cover;
	bool bPeeking = false;
	bool bPeekRight = true;
	bool bWeCrouched = false;      // we changed the stance (so LeaveCover restores it)
	bool bWasCrouchedBefore = false; // his stance before cover

	float SuppressedUntil = -1.f;

	// Pose mode
	bool bPoseDriven = false;
	FVector PendingInput = FVector::ZeroVector;
	bool bPushingEdge = false;
	bool bTouchingCover = false;
	bool bStepping = false;        // high cover: gliding out or back
	FVector StepOrigin = FVector::ZeroVector;
	FVector StepTarget = FVector::ZeroVector;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> CurrentPose = nullptr;

	// Slide into cover
	void TickSlideIn(float DeltaTime);
	bool bSliding = false;
	FVector SlideStart = FVector::ZeroVector;
	FVector SlideTarget = FVector::ZeroVector;
	float SlideElapsed = 0.f;
	float SlideTime = 1.f;
};
