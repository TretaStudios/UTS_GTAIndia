// Drives the player's SpringArm + Camera from camera profiles (DA_CameraProfiles): GTA V style centred camera,
// over-the-shoulder while aiming, shoulder swap, crouch pivot drop, death pull-back.
// Ticks ONLY while a blend is running (mobile: zero cost when the camera is settled).
// BP equivalent: an Actor Component with a Timeline that lerps the Spring Arm / Camera variables.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Player/HVCameraProfile.h"
#include "HVCameraRigComponent.generated.h"

class UCameraComponent;
class USpringArmComponent;

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVCameraRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVCameraRigComponent();

	/** The owner hands over its arm + camera (called from the player's constructor/BeginPlay). */
	void Setup(USpringArmComponent* InArm, UCameraComponent* InCamera);

	/** All profiles. Falls back to the C++ defaults of UHVCameraProfileSet when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	TObjectPtr<UHVCameraProfileSet> Profiles = nullptr;

	/** Aim (zoom) on/off. Blends to the Aim profile (or the gun's override set by SetAimOverride). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SetAiming(bool bNewAiming);

	/** The equipped gun's own aim camera (nullptr = use Profiles->Aim). */
	void SetAimOverride(const FHVCameraProfile* Override);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SetCrouched(bool bNewCrouched);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SetDead(bool bNewDead);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SetShoulderRight(bool bRight);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SwapShoulder();

	UFUNCTION(BlueprintPure, Category = "Hafta|Camera")
	bool IsShoulderRight() const { return TargetShoulder > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Camera")
	bool IsAiming() const { return bAiming; }

	/** Current look-speed multiplier (blended). The player scales mouse / touch look by it. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Camera")
	float GetLookSensitivityScale() const { return Current.LookSensitivityScale; }

	/** "Default" / "Aim" / "Death" (dev menu). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Camera")
	FString GetActiveProfileName() const;

	/** Re-apply the target profile at once (after live edits in the dev menu). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void RefreshNow();

	/** The profile the rig is blending towards (dev menu edits this one). */
	FHVCameraProfile* GetEditableTargetProfile();

	const UHVCameraProfileSet* GetProfileSet() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	FHVCameraProfile GetTargetProfile() const;
	void StartBlend(float Duration);
	void Apply();

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> Arm = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera = nullptr;

	/** Fallback when Profiles is empty. */
	UPROPERTY(Transient)
	TObjectPtr<UHVCameraProfileSet> DefaultProfiles = nullptr;

	FHVCameraProfile From;
	FHVCameraProfile Current;
	FHVCameraProfile To;
	float BlendAlpha = 1.f;
	float BlendDuration = 0.f;

	bool bHasAimOverride = false;
	FHVCameraProfile AimOverride;

	float CurrentShoulder = 1.f; // -1 left .. +1 right (blended)
	float TargetShoulder = 1.f;

	float CurrentCrouchZ = 0.f;
	float TargetCrouchZ = 0.f;

	bool bAiming = false;
	bool bCrouched = false;
	bool bDead = false;
};
