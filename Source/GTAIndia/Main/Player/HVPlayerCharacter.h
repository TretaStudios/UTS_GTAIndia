// The player: an ALS character plus appearance (for police memory), money and the crime flag.
// BP equivalent: a Character Blueprint whose parent is AHVCharacterBase. BP_HVPlayer is the Blueprint child of this.
// Movement and animation stay ALS. The CAMERA is ours (SpringArm + Camera + UHVCameraRigComponent, GTA V style):
// the ALS camera manager is not used for the player any more (BP_HVPlayerController uses a plain PlayerCameraManager).
// Gun stance: gun held = two-hand pistol pose with free running; AIM held (or a hip shot) = body faces the camera.

#pragma once

#include "CoreMinimal.h"
#include "Core/HVCharacterBase.h"
#include "Core/HVTypes.h"
#include "Combat/HVAimProvider.h"
#include "HVPlayerCharacter.generated.h"

class UAnimMontage;
class UCameraComponent;
class UHVCameraRigComponent;
class UHVHeadgearSet;
class UHVInteractionComponent;
class UHVInventoryComponent;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;

// BP equivalent: Event Dispatchers.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnAimChanged, bool, bAiming);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnAppearanceChanged, const FHVAppearance&, NewAppearance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnMoneyChanged, int32, NewMoney);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnPistolGiven);

UCLASS()
class GTAINDIA_API AHVPlayerCharacter : public AHVCharacterBase // IHVAimProvider comes from AHVCharacterBase
{
	GENERATED_BODY()

public:
	AHVPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	// IHVAimProvider: the gun asks where to shoot. Player = camera centre. BP equivalent: none (C++ interface).
	virtual bool GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const override;
	virtual bool IsAiming() const override;

	// --- Camera + aim (GTA V style) ---

	/** AIM held / released (mouse right, touch AIM, gamepad). With a gun: over-shoulder camera, body faces the camera,
	 *  tight spread, dot shown. Without a gun: plain ALS aiming, as before. ALS's AimAction routes here too. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SetAimHeld(bool bHeld);

	/** True while AIM is held with a gun in hand (the zoomed, accurate state). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Camera")
	bool IsAimHeld() const { return bAimHeld; }

	/** Z key / SWAP touch button: other shoulder. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Camera")
	void SwapShoulder();

	/** A gun (not fists) is the selected weapon. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool HasGunEquipped() const;

	/** The AIM button does something right now: a gun is in hand. False with fists (punch state), so AIM is ignored
	 *  and the touch AIM button hides. A throwable weapon kind will return true here later. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool CanAim() const;

	/** Fires when the aimed (zoomed) state changes. The HUD shows / hides the dot on this. */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Camera")
	FHVOnAimChanged OnAimChanged;

	// ALS input hooks (BlueprintNativeEvents in AALSBaseCharacter). BP equivalent: overriding the parent's events.
	virtual void AimAction_Implementation(bool bValue) override;
	virtual void CameraTapAction_Implementation() override;
	virtual void CameraHeldAction_Implementation() override;
	virtual void CameraUpAction_Implementation(float Value) override;
	virtual void CameraRightAction_Implementation(float Value) override;
	// Cover v2: in cover the stick slides along the cover instead of walking (UHVPlayerCoverComponent decides).
	virtual void ForwardMovementAction_Implementation(float Value) override;
	virtual void RightMovementAction_Implementation(float Value) override;
	// Story lock: these do nothing while locked (the touch HUD calls them directly, bypassing the controller).
	virtual void JumpAction_Implementation(bool bValue) override;
	virtual void SprintAction_Implementation(bool bValue) override;
	virtual void StanceAction_Implementation() override;

	/**
	 * MISSION PASSED card / mission transition: no move, look, fire, punch, aim, jump, interact. Set by
	 * AHVPlayerController::SetStoryLock. BP equivalent: a bool checked at the top of every input event.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void SetStoryLocked(bool bLock);

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsStoryLocked() const { return bStoryLocked; }

	/** Cinematic finisher playing: same input refusal as the story lock, but its own flag so the two never clash. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void SetFinisherLocked(bool bLock);

	/** Story lock OR finisher lock: every player input checks this. BP equivalent: an OR of two bools. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool IsInputLocked() const { return bStoryLocked || bFinisherLocked; }

	/** The FINISH input (F / V / gamepad Y while the prompt shows, touch FINISH): starts the cinematic finisher. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	bool PressFinisher();

	/** 3 perfect punches -> FINISH prompt -> paired cinematic kill. Data: DA_Finishers. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<class UHVFinisherComponent> FinisherComponent = nullptr;

	/** Snap / friction / magnetism toward enemies near the crosshair; also feeds the red aim dot. Assign DA_AimAssist on it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<class UHVAimAssistComponent> AimAssistComponent = nullptr;

	/** GTA V cover: COVER button, run to cover, slide, peek with AIM / FIRE (Cover v2 step B). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Cover")
	TObjectPtr<class UHVPlayerCoverComponent> PlayerCoverComponent = nullptr;

	// --- Appearance (police memory, section 6.10) ---

	UFUNCTION(BlueprintCallable, Category = "Hafta|Appearance")
	void SetAppearance(const FHVAppearance& NewAppearance);

	/** Direction +1 = next colour, -1 = previous. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Appearance")
	void CycleShirtColor(int32 Direction = 1);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Appearance")
	void CycleHeadgear(int32 Direction = 1);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Appearance")
	void ToggleFaceCover();

	UFUNCTION(BlueprintPure, Category = "Hafta|Appearance")
	const FHVAppearance& GetAppearance() const { return Appearance; }

	// --- Money ---

	UFUNCTION(BlueprintCallable, Category = "Hafta|Money")
	void AddMoney(int32 Amount);

	/** Returns false (and spends nothing) if the player can't afford it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Money")
	bool TrySpendMoney(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Hafta|Money")
	int32 GetMoney() const { return Money; }

	// --- Crime flag (witnesses react to this in M8) ---

	/** Call when the player punches/shoots someone; clears itself after CrimeFlagDuration. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Crime")
	void FlagCrime();

	/** Same as FlagCrime, with the crime type (a gunshot can also be HEARD by witnesses / cops). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Crime")
	void FlagCrimeOfType(EHVCrimeType Type);

	/** Same, with who was hit (a cop = higher crime level, Police v2). Victim may be null. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Crime")
	void FlagCrimeAgainst(AActor* Victim, EHVCrimeType Type);

	UFUNCTION(BlueprintPure, Category = "Hafta|Crime")
	bool IsCommittingCrime() const { return bIsCommittingCrime; }

	/**
	 * Phase 2 in-place raid restart: ends the death ragdoll (no get-up montage), puts the body back on the capsule,
	 * teleports to Location / Rotation, full health, hit and sight collision back, camera out of the death view.
	 * Works when alive too (then it is a teleport + heal). BP equivalent: a "Respawn" custom event.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Death")
	void ReviveAt(const FVector& Location, const FRotator& Rotation);

	/** Checkpoint load (UHVSaveSubsystem): money, look and weapons back, without toasts or rewards. */
	void RestoreFromCheckpoint(int32 InMoney, const FHVAppearance& InAppearance, const TArray<FName>& WeaponIds, FName EquippedId, bool bInHasPistol);

	// --- Mission (Phase 1): stub punch + pistol reward ---

	/** The punch input (IA_Punch / touch Punch button): starts or chains the combo in UHVCombatComponent. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void Punch();

	/** The attack button was released: stops auto / burst fire. Fists ignore it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void ReleaseAttack();

	/** R / RELOAD button: reloads the gun in the hand (same guards as Punch). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void ReloadWeapon();

	/** B / MODE button: next fire mode of the gun in the hand. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void CycleFireMode();

	/** The pistol reward: adds "Pistol" to the inventory (it appears in the weapon wheel and is equipped); M3 hooks firing. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void GivePistol();

	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool HasPistol() const { return bHasPistol; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Combat")
	FHVOnPistolGiven OnPistolGiven;

	// HealthComponent / CombatComponent (assign DA_Melee_Player in BP_HVPlayer) / StimuliSource live in AHVCharacterBase.

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UHVInteractionComponent> InteractionComponent = nullptr;

	/** Collected weapons + equipped weapon (the weapon wheel reads this). Assign DA_Weapons in BP_HVPlayer. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UHVInventoryComponent> InventoryComponent = nullptr;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Appearance")
	FHVOnAppearanceChanged OnAppearanceChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Money")
	FHVOnMoneyChanged OnMoneyChanged;

	// --- Tuning ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	FHVAppearance Appearance;

	/** Colour used for each shirt option (vector parameter ShirtColorParameter on the shirt material slots). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	TMap<EHVShirtColor, FLinearColor> ShirtColors;

	/** Bone the helmet/cap/gamchha attach to. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	FName HeadAttachBone = TEXT("head");

	/** All wearable headgear (id, name, mesh, offset). Add items in the data asset - no code change needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	TObjectPtr<UHVHeadgearSet> HeadgearSet = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	TObjectPtr<UStaticMesh> FaceCoverMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	FTransform FaceCoverOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Money")
	int32 StartMoney = 300;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Crime")
	float CrimeFlagDuration = 4.f;

	/** Shows appearance/money/crime as on-screen debug text (never in Shipping builds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Debug")
	bool bShowDebugText = true;

	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UStaticMeshComponent> HeadgearComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UStaticMeshComponent> FaceCoverComponent = nullptr;

	/** Our camera boom (replaces the ALS camera). Values are driven by CameraRig from the camera profiles. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USpringArmComponent> CameraArm = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UCameraComponent> FollowCamera = nullptr;

	/** Blends CameraArm / FollowCamera between profiles. Assign DA_CameraProfiles on it (Profiles). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UHVCameraRigComponent> CameraRig = nullptr;

	/** After a shot WITHOUT aiming, the body faces the camera for this long (GTA V hip fire), then runs freely again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Combat", meta = (ClampMin = "0"))
	float HipFireFaceTime = 1.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnViewModeChanged(EALSViewMode PreviousViewMode) override;
	virtual void OnStanceChanged(EALSStance PreviousStance) override;

	/** Death: stop attacking (base) + ragdoll + fail the mission. */
	virtual void HandleDeath(AActor* Killer) override;

private:
	UFUNCTION()
	void HandleMeleeHit(AActor* Victim, float Damage);

	UFUNCTION()
	void HandleShotFired();

	UFUNCTION()
	void HandleAttackStarted(int32 ComboIndex, UAnimMontage* Montage);

	bool CanUseWeapons() const;

	UFUNCTION()
	void HandleEquippedChanged(FName NewWeaponId, FName OldWeaponId);

	/** Picks the ALS rotation mode from gun / aim / hip-fire state. */
	void UpdateGunRotation();
	void EndHipFireFacing();

	bool bStoryLocked = false;   // MISSION PASSED card / transition: all player input refused
	bool bFinisherLocked = false; // cinematic finisher: all player input refused
	bool bAimHeld = false;       // AIM held with a gun
	bool bHipFireFacing = false; // a hip shot is turning the body
	FTimerHandle HipFireTimer;

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Combat")
	bool bHasPistol = false;

	void ApplyAppearance();
	void ClearCrimeFlag();
	void UpdateDebugText();

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Money")
	int32 Money = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Crime")
	bool bIsCommittingCrime = false;

	FTimerHandle CrimeTimer;
	FTimerHandle DebugTextTimer;
};

