#include "Player/HVPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Combat/HVGunData.h"
#include "Cover/HVPlayerCoverComponent.h"
#include "Core/HVPlayerSettings.h"
#include "GameFramework/SpringArmComponent.h"
#include "Player/HVCameraRigComponent.h"
#include "Player/HVAimAssistComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"
#include "TimerManager.h"
#include "Components/ALSDebugComponent.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVFinisherComponent.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponBase.h"
#include "GameFramework/PlayerController.h"
#include "Combat/HVWeaponData.h"
#include "Player/HVHeadgearSet.h"
#include "Combat/HVHealthComponent.h"
#include "Core/HVMissionSubsystem.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Player/HVInteractionComponent.h"
#include "Player/HVPlayerDevMenu.h"
#include "Police/HVPoliceMemorySubsystem.h"

AHVPlayerCharacter::AHVPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// BP equivalent: "Add Component" in the Components panel.
	HeadgearComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadgearComponent"));
	HeadgearComponent->SetupAttachment(GetMesh(), HeadAttachBone);
	HeadgearComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadgearComponent->SetCastShadow(false); // mobile: tiny prop, shadow not worth it

	FaceCoverComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FaceCoverComponent"));
	FaceCoverComponent->SetupAttachment(GetMesh(), HeadAttachBone);
	FaceCoverComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FaceCoverComponent->SetCastShadow(false);

	Team = EHVTeam::Gang;

	// Health, combat and stimuli come from AHVCharacterBase; the player's health regenerates.
	HealthComponent->bRegenerates = true;
	// Player-only components. BP equivalent: "Add Component" in the Components panel.
	InteractionComponent = CreateDefaultSubobject<UHVInteractionComponent>(TEXT("InteractionComponent"));
	InventoryComponent = CreateDefaultSubobject<UHVInventoryComponent>(TEXT("InventoryComponent"));
	PlayerCoverComponent = CreateDefaultSubobject<UHVPlayerCoverComponent>(TEXT("PlayerCoverComponent"));
	AimAssistComponent = CreateDefaultSubobject<UHVAimAssistComponent>(TEXT("AimAssist"));
	FinisherComponent = CreateDefaultSubobject<UHVFinisherComponent>(TEXT("FinisherComponent"));

	// Our own camera (replaces the ALS camera manager). BP equivalent: Spring Arm + Camera in the Components panel,
	// Spring Arm "Use Pawn Control Rotation" ticked, Probe Channel = Camera.
	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bDoCollisionTest = true;
	CameraArm->ProbeChannel = ECC_Camera;
	CameraArm->TargetArmLength = 300.f;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 12.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false; // the arm already rotates with the controller

	CameraRig = CreateDefaultSubobject<UHVCameraRigComponent>(TEXT("CameraRig"));

	ShirtColors.Add(EHVShirtColor::Red, FLinearColor(0.70f, 0.05f, 0.04f));
	ShirtColors.Add(EHVShirtColor::Blue, FLinearColor(0.05f, 0.15f, 0.65f));
	ShirtColors.Add(EHVShirtColor::White, FLinearColor(0.85f, 0.85f, 0.85f));
	ShirtColors.Add(EHVShirtColor::Green, FLinearColor(0.08f, 0.45f, 0.10f));
	ShirtColors.Add(EHVShirtColor::Yellow, FLinearColor(0.90f, 0.70f, 0.05f));
}

void AHVPlayerCharacter::BeginPlay()
{
	// Before Super: the rig's own BeginPlay (run from Super) applies the first profile to the arm + camera.
	CameraRig->Setup(CameraArm, FollowCamera);
	CameraRig->SetShoulderRight(IsRightShoulder());

	Super::BeginPlay();

	// ALS first person needs the ALS camera, which the player no longer has: stay third person.
	SetViewMode(EALSViewMode::ThirdPerson);
	InventoryComponent->OnEquippedChanged.AddDynamic(this, &AHVPlayerCharacter::HandleEquippedChanged);

	// Re-attach in case the Blueprint changed HeadAttachBone.
	HeadgearComponent->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, HeadAttachBone);
	FaceCoverComponent->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, HeadAttachBone);

	CreateShirtMaterials(); // base class: one dynamic material per shirt slot

	// ALS's debug component (when present) owns these same dynamic materials and paints default colours when its
	// layer colours are switched off; re-apply our shirt afterwards. BP equivalent: binding to an Event Dispatcher.
	if (UALSDebugComponent* AlsDebug = FindComponentByClass<UALSDebugComponent>())
	{
		AlsDebug->OnColorsReset.AddUObject(this, &AHVPlayerCharacter::ApplyAppearance);
	}

	// (AI sight registration and the OnDied binding happen in AHVCharacterBase::BeginPlay.)
	CombatComponent->OnMeleeHit.AddDynamic(this, &AHVPlayerCharacter::HandleMeleeHit);
	InventoryComponent->OnShotFired.AddDynamic(this, &AHVPlayerCharacter::HandleShotFired);
	CombatComponent->OnAttackStarted.AddDynamic(this, &AHVPlayerCharacter::HandleAttackStarted);

	Money = StartMoney;
	ApplyAppearance();
	OnMoneyChanged.Broadcast(Money);

	// Dev menu "Player" tab (all build configurations).
	HVPlayerDevMenu::Register(this);

#if !UE_BUILD_SHIPPING
	// BP equivalent: "Set Timer by Function Name" (looping).
	GetWorldTimerManager().SetTimer(DebugTextTimer, this, &AHVPlayerCharacter::UpdateDebugText, 0.5f, true);
#endif
}

void AHVPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CrimeTimer);
	GetWorldTimerManager().ClearTimer(DebugTextTimer);
	GetWorldTimerManager().ClearTimer(HipFireTimer);
	if (UHVDevMenuSubsystem* Menu = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr)
	{
		Menu->RemoveEntriesFor(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AHVPlayerCharacter::SetAppearance(const FHVAppearance& NewAppearance)
{
	Appearance = NewAppearance;
	ApplyAppearance();
}

void AHVPlayerCharacter::CycleShirtColor(int32 Direction)
{
	// Enum -> next/previous value, wrapping. BP equivalent: "Enum to Byte" +/- 1, modulo count.
	const int32 Count = StaticEnum<EHVShirtColor>()->NumEnums() - 1; // last entry is the hidden _MAX
	const int32 Next = (static_cast<int32>(Appearance.ShirtColor) + (Direction < 0 ? Count - 1 : 1)) % Count;
	Appearance.ShirtColor = static_cast<EHVShirtColor>(Next);
	ApplyAppearance();
}

void AHVPlayerCharacter::CycleHeadgear(int32 Direction)
{
	// Order: "none", then every item of the data asset. Wraps around. BP equivalent: array index +/- 1, modulo length.
	TArray<FName> Ids;
	Ids.Add(NAME_None);
	if (HeadgearSet)
	{
		for (const FHVHeadgearItem& Item : HeadgearSet->Items)
		{
			Ids.Add(Item.Id);
		}
	}
	const int32 Current = FMath::Max(0, Ids.IndexOfByKey(Appearance.Headgear));
	Appearance.Headgear = Ids[(Current + (Direction < 0 ? Ids.Num() - 1 : 1)) % Ids.Num()];
	ApplyAppearance();
}
void AHVPlayerCharacter::ToggleFaceCover()
{
	Appearance.bFaceCovered = !Appearance.bFaceCovered;
	ApplyAppearance();
}

void AHVPlayerCharacter::ApplyAppearance()
{
	if (const FLinearColor* Color = ShirtColors.Find(Appearance.ShirtColor))
	{
		SetShirtTint(*Color);
	}

	UStaticMesh* HeadMesh = nullptr;
	FTransform HeadOffset = FTransform::Identity;
	if (const FHVHeadgearItem* Item = HeadgearSet ? HeadgearSet->Find(Appearance.Headgear) : nullptr)
	{
		HeadMesh = Item->Mesh;
		HeadOffset = Item->Offset;
	}	HeadgearComponent->SetStaticMesh(HeadMesh);
	HeadgearComponent->SetRelativeTransform(HeadOffset);
	HeadgearComponent->SetVisibility(HeadMesh != nullptr);

	FaceCoverComponent->SetStaticMesh(Appearance.bFaceCovered ? FaceCoverMesh.Get() : nullptr);
	FaceCoverComponent->SetRelativeTransform(FaceCoverOffset);
	FaceCoverComponent->SetVisibility(Appearance.bFaceCovered && FaceCoverMesh != nullptr);

	OnAppearanceChanged.Broadcast(Appearance);
}

void AHVPlayerCharacter::AddMoney(int32 Amount)
{
	Money = FMath::Max(0, Money + Amount);
	OnMoneyChanged.Broadcast(Money);
}

bool AHVPlayerCharacter::TrySpendMoney(int32 Amount)
{
	if (Amount < 0 || Money < Amount)
	{
		return false;
	}
	Money -= Amount;
	OnMoneyChanged.Broadcast(Money);
	return true;
}

void AHVPlayerCharacter::HandleDeath(AActor* Killer)
{
	// BP equivalent: Event "On Died" -> Parent: On Died -> Ragdoll Start -> Fail Mission.
	Super::HandleDeath(Killer); // CancelAttack
	InventoryComponent->PrimaryActionReleased(); // a dead player must not keep shooting
	if (AHVWeaponBase* Gun = InventoryComponent->GetEquippedWeapon())
	{
		Gun->CancelReload();
	}
	SetAimHeld(false);
	EndHipFireFacing();
	CameraRig->SetDead(true); // pull the camera back to see the body
	RagdollStart();
	if (UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr)
	{
		Mission->FailMission();
	}
}

void AHVPlayerCharacter::ReviveAt(const FVector& Location, const FRotator& Rotation)
{
	// Same steps as AHVNPCCharacter::RespawnAt (the gang ally's proven ragdoll -> standing path), for the player.
	USkeletalMeshComponent* MeshComp = GetMesh();
	GetWorldTimerManager().ClearTimer(RagdollRestTimer);
	if (GetMovementState() == EALSMovementState::Ragdoll)
	{
		// ALS ragdoll end: capsule collision back, mesh physics off. It may start the get-up montage: stop it at once.
		MeshComp->SetAllBodiesSimulatePhysics(false);
		RagdollEnd();
		if (UAnimInstance* Anim = MeshComp->GetAnimInstance())
		{
			Anim->Montage_Stop(0.f);
		}
		// The simulated bodies dragged the mesh away from the capsule: snap it back to its Blueprint offset.
		// BP equivalent: Attach Component To Component + Set Relative Location And Rotation.
		MeshComp->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MeshComp->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset());
	}
	// Death made the corpse transparent to bullets and sight traces: back to the Blueprint's own responses.
	if (const AHVCharacterBase* Defaults = GetClass()->GetDefaultObject<AHVCharacterBase>())
	{
		MeshComp->SetCollisionResponseToChannel(ECC_Visibility, Defaults->GetMesh()->GetCollisionResponseToChannel(ECC_Visibility));
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, Defaults->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Visibility));
	}
	ApplyWeaponCollision(); // mesh blocks bullets (headshots), capsule ignores them

	GetCharacterMovement()->StopMovementImmediately();
	TeleportTo(Location, Rotation, false, true); // BP equivalent: Teleport (no sweep)
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetMovementState(EALSMovementState::Grounded, true);
	SetDesiredStance(EALSStance::Standing);
	if (AController* Ctrl = GetController())
	{
		Ctrl->SetControlRotation(Rotation);
	}

	HealthComponent->ResetHealth(); // alive, full HP
	if (StimuliSource)
	{
		StimuliSource->RegisterWithPerceptionSystem(); // cops can see him again
	}
	CameraRig->SetDead(false);
	UpdateGunRotation(); // gun pose / rotation mode as before death
}

void AHVPlayerCharacter::GivePistol()
{
	bHasPistol = true;
	// Goes through the inventory: the pistol shows up in the weapon wheel, and (bAutoEquipOnPickup) is equipped, which
	// sets the ALS pistol pose. BP equivalent: "Add Weapon" on the Inventory component.
	if (!InventoryComponent->AddWeapon(HVWeaponIds::Pistol(), true))
	{
		SetOverlayState(EALSOverlayState::PistolTwoHanded); // fallback if DA_Weapons has no Pistol row yet
	}
	OnPistolGiven.Broadcast();
}

void AHVPlayerCharacter::SetStoryLocked(bool bLock)
{
	bStoryLocked = bLock;
	if (bLock)
	{
		// Let go of everything that was held when the card came up.
		SetAimHeld(false);
		ReleaseAttack();
		Super::SprintAction_Implementation(false);
	}
}

void AHVPlayerCharacter::SetFinisherLocked(bool bLock)
{
	bFinisherLocked = bLock;
	if (bLock)
	{
		// Let go of everything held when the finisher starts (same as the story lock).
		SetAimHeld(false);
		ReleaseAttack();
		Super::SprintAction_Implementation(false);
	}
}

bool AHVPlayerCharacter::PressFinisher()
{
	return !bStoryLocked && FinisherComponent && FinisherComponent->TryStartFinisher();
}

void AHVPlayerCharacter::JumpAction_Implementation(bool bValue)
{
	if (IsInputLocked() && bValue)
	{
		return;
	}
	Super::JumpAction_Implementation(bValue);
}

void AHVPlayerCharacter::SprintAction_Implementation(bool bValue)
{
	if (IsInputLocked() && bValue)
	{
		return;
	}
	Super::SprintAction_Implementation(bValue);
}

void AHVPlayerCharacter::StanceAction_Implementation()
{
	if (IsInputLocked())
	{
		return;
	}
	Super::StanceAction_Implementation();
}

void AHVPlayerCharacter::Punch()
{
	UWorld* World = GetWorld();
	if (!World || HealthComponent->IsDead() || IsInputLocked())
	{
		return;
	}
	// No punching while a dialogue is open or after the mission failed.
	const UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>();
	if ((Dialogue && Dialogue->IsDialogueActive()) || (Mission && Mission->IsFailed()))
	{
		return;
	}
	// Finisher window open (after the 2nd clean hit): this punch IS the finisher. One button on touch, no new key.
	if (FinisherComponent && FinisherComponent->IsPromptOpen() && FinisherComponent->TryStartFinisher())
	{
		return;
	}
	// Equipped melee weapon (fists) -> combo in the combat component; ranged weapon -> OnPrimaryAction (M3 fires).
	// Blocked while the weapon wheel is open.
	if (HasGunEquipped())
	{
		PlayerCoverComponent->NotifyFirePressed(); // in cover without AIM: pop out to shoot
	}
	InventoryComponent->PrimaryAction();
}

void AHVPlayerCharacter::HandleMeleeHit(AActor* Victim, float Damage)
{
	FlagCrimeAgainst(Victim, EHVCrimeType::Melee); // witnesses react; punching a cop is a higher crime level (Police v2)
}

void AHVPlayerCharacter::HandleShotFired()
{
	FlagCrimeOfType(EHVCrimeType::Gunshot); // a gunshot is a crime too (and can be heard)

	// GTA V hip fire: a shot without AIM turns the body to the shot for a moment, then free running again.
	if (!bAimHeld && HipFireFaceTime > 0.f)
	{
		bHipFireFacing = true;
		// BP equivalent: "Set Timer by Event" (restarted by every shot, so holding fire keeps facing).
		GetWorldTimerManager().SetTimer(HipFireTimer, this, &AHVPlayerCharacter::EndHipFireFacing, HipFireFaceTime, false);
		UpdateGunRotation();
	}
}

// ---------------------------------------------------------------- camera + aim

bool AHVPlayerCharacter::HasGunEquipped() const
{
	return InventoryComponent && InventoryComponent->IsRangedEquipped();
}

void AHVPlayerCharacter::UpdateGunRotation()
{
	if (!HasGunEquipped())
	{
		return; // fists: ALS decides (its own AimAction / desired rotation mode)
	}
	// Aiming = the body turns with the camera (ALS "Aiming" rotation mode); otherwise free running (LookingDirection,
	// from BP_HVPlayer's DesiredRotationMode). BP equivalent: Branch -> "Set Rotation Mode".
	const EALSRotationMode Wanted = (bAimHeld || bHipFireFacing) ? EALSRotationMode::Aiming : GetDesiredRotationMode();
	if (GetRotationMode() != Wanted)
	{
		SetRotationMode(Wanted);
	}
}

void AHVPlayerCharacter::EndHipFireFacing()
{
	GetWorldTimerManager().ClearTimer(HipFireTimer);
	if (bHipFireFacing)
	{
		bHipFireFacing = false;
		UpdateGunRotation();
	}
}

void AHVPlayerCharacter::SetAimHeld(bool bHeld)
{
	// Only a gun gives the GTA V aim (zoom + face camera). Releasing always works.
	const bool bNew = bHeld && HasGunEquipped() && !HealthComponent->IsDead();
	if (bNew == bAimHeld)
	{
		return;
	}
	bAimHeld = bNew;
	if (bAimHeld)
	{
		EndHipFireFacing(); // aiming takes over the facing
	}
	CameraRig->SetAiming(bAimHeld);
	UpdateGunRotation();
	AimAssistComponent->NotifyAimChanged(bAimHeld); // snap to the enemy near the crosshair on press
	OnAimChanged.Broadcast(bAimHeld);
}

void AHVPlayerCharacter::SwapShoulder()
{
	CameraRig->SwapShoulder();
	SetRightShoulder(CameraRig->IsShoulderRight()); // keep ALS's flag in sync (some ALS anims read it)
}

void AHVPlayerCharacter::HandleEquippedChanged(FName NewWeaponId, FName OldWeaponId)
{
	// Per-gun aim camera (e.g. the rifle zooms more). BP equivalent: "Break" the gun data asset -> Set Aim Override.
	const FHVWeaponEntry* Entry = InventoryComponent->GetEquippedEntry();
	const UHVGunDataAsset* Gun = (Entry && Entry->Kind == EHVWeaponKind::Ranged) ? Entry->GunData.Get() : nullptr;
	CameraRig->SetAimOverride(Gun && Gun->bOverrideAimCamera ? &Gun->AimCamera : nullptr);

	if (!HasGunEquipped())
	{
		// Back to fists: drop the gun aim and give ALS its normal rotation mode back.
		const bool bWasAiming = bAimHeld;
		bAimHeld = false;
		bHipFireFacing = false;
		GetWorldTimerManager().ClearTimer(HipFireTimer);
		CameraRig->SetAiming(false);
		SetRotationMode(GetDesiredRotationMode());
		AimAssistComponent->NotifyAimChanged(false); // stop the aim-time tick
		if (bWasAiming)
		{
			OnAimChanged.Broadcast(false);
		}
		return;
	}
	UpdateGunRotation();
}

void AHVPlayerCharacter::AimAction_Implementation(bool bValue)
{
	// Every AIM input (ALS mouse binding, touch AIM button) arrives here.
	if (!CanAim() || (IsInputLocked() && bValue))
	{
		// Fists (the punch state): no aim at all, so no zoom camera and no turning with the camera. We don't call
		// Super either, which is ALS's own aim. A stuck aim from before is released.
		if (bAimHeld)
		{
			SetAimHeld(false);
		}
		return;
	}
	// Hold: aim while pressed. Toggle: a press flips it, the release is ignored. Saved setting, see HVPlayerSettings.h.
	// BP equivalent: Branch on "Aim Input Mode" -> Set Aim Held (Hold) or Set Aim Held (NOT Is Aim Held) (Toggle).
	if (UHVPlayerSettings::Get()->AimInputMode == EHVAimInputMode::Toggle)
	{
		if (bValue)
		{
			SetAimHeld(!bAimHeld);
		}
		return;
	}
	SetAimHeld(bValue);
}

bool AHVPlayerCharacter::CanAim() const
{
	// Today only a gun aims. A throwable weapon kind adds its own check here later.
	return HasGunEquipped() && !HealthComponent->IsDead();
}

void AHVPlayerCharacter::CameraTapAction_Implementation()
{
	SwapShoulder(); // ALS "camera tap" = shoulder swap, now on our camera
}

void AHVPlayerCharacter::CameraHeldAction_Implementation()
{
	// ALS "camera hold" switches to first person, which needs the ALS camera. Disabled for the player.
}

void AHVPlayerCharacter::CameraUpAction_Implementation(float Value)
{
	if (IsInputLocked())
	{
		return; // touch look area calls this directly
	}
	// Slower look while aiming; the aim assist adds friction near an enemy and notes touch vs mouse.
	Super::CameraUpAction_Implementation(AimAssistComponent->ProcessLookInput(Value * CameraRig->GetLookSensitivityScale()));
}

void AHVPlayerCharacter::CameraRightAction_Implementation(float Value)
{
	if (IsInputLocked())
	{
		return;
	}
	Super::CameraRightAction_Implementation(AimAssistComponent->ProcessLookInput(Value * CameraRig->GetLookSensitivityScale()));
}

void AHVPlayerCharacter::OnViewModeChanged(EALSViewMode PreviousViewMode)
{
	Super::OnViewModeChanged(PreviousViewMode);
	if (GetViewMode() != EALSViewMode::ThirdPerson)
	{
		SetViewMode(EALSViewMode::ThirdPerson); // no first person without the ALS camera
	}
}

void AHVPlayerCharacter::OnStanceChanged(EALSStance PreviousStance)
{
	Super::OnStanceChanged(PreviousStance);
	CameraRig->SetCrouched(GetStance() == EALSStance::Crouching);
}

bool AHVPlayerCharacter::CanUseWeapons() const
{
	const UWorld* World = GetWorld();
	if (!World || HealthComponent->IsDead() || IsInputLocked())
	{
		return false;
	}
	const UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>();
	return !((Dialogue && Dialogue->IsDialogueActive()) || (Mission && Mission->IsFailed()));
}

void AHVPlayerCharacter::ReleaseAttack()
{
	InventoryComponent->PrimaryActionReleased(); // always allowed: letting go must never be blocked
	PlayerCoverComponent->NotifyFireReleased();   // in cover: duck back a moment after the last shot
}

void AHVPlayerCharacter::ForwardMovementAction_Implementation(float Value)
{
	if (IsInputLocked())
	{
		return; // story lock (the touch joystick calls this directly)
	}
	// Same camera-relative direction ALS uses; cover gets the first look at it (slide along / leave / cancel the run).
	const FVector Dir = FRotator(0.f, AimingRotation.Yaw, 0.f).Vector();
	if (Value != 0.f && PlayerCoverComponent->ConsumeMoveInput(Dir * Value))
	{
		return;
	}
	Super::ForwardMovementAction_Implementation(Value);
}

void AHVPlayerCharacter::RightMovementAction_Implementation(float Value)
{
	if (IsInputLocked())
	{
		return;
	}
	const FVector Dir = FRotationMatrix(FRotator(0.f, AimingRotation.Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	if (Value != 0.f && PlayerCoverComponent->ConsumeMoveInput(Dir * Value))
	{
		return;
	}
	Super::RightMovementAction_Implementation(Value);
}

void AHVPlayerCharacter::ReloadWeapon()
{
	if (CanUseWeapons())
	{
		InventoryComponent->ReloadEquipped();
	}
}

void AHVPlayerCharacter::CycleFireMode()
{
	if (CanUseWeapons())
	{
		InventoryComponent->ToggleEquippedFireMode();
	}
}

bool AHVPlayerCharacter::GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const
{
	// The player aims where the camera looks. BP equivalent: "Get Player Viewpoint".
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		FVector Location;
		FRotator Rotation;
		PC->GetPlayerViewPoint(Location, Rotation);
		OutOrigin = Location;
		OutDirection = Rotation.Vector();
		bOutOriginIsCamera = true;
		return true;
	}
	return false;
}

bool AHVPlayerCharacter::IsAiming() const
{
	// Accurate (aim spread) only while AIM is held; hip shots use the hip spread even though the body faces the shot.
	return bAimHeld;
}

void AHVPlayerCharacter::FlagCrime()
{
	FlagCrimeOfType(EHVCrimeType::Melee);
}

void AHVPlayerCharacter::FlagCrimeOfType(EHVCrimeType Type)
{
	FlagCrimeAgainst(nullptr, Type);
}

void AHVPlayerCharacter::FlagCrimeAgainst(AActor* Victim, EHVCrimeType Type)
{
	bIsCommittingCrime = true;
	// Restarting the timer extends the flag while the player keeps fighting.
	GetWorldTimerManager().SetTimer(CrimeTimer, this, &AHVPlayerCharacter::ClearCrimeFlag, CrimeFlagDuration, false);
	// Police memory (M8): witnesses who see it may run to the phone; a cop who sees / hears it reacts.
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->NotifyCrimeAgainst(this, Victim, GetActorLocation(), Type);
	}
}

void AHVPlayerCharacter::HandleAttackStarted(int32 ComboIndex, UAnimMontage* Montage)
{
	// A punch swing (hit or miss) scares a nearby witness who is running to the phone.
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->NotifyThreat(this, GetActorLocation());
	}
}

void AHVPlayerCharacter::RestoreFromCheckpoint(int32 InMoney, const FHVAppearance& InAppearance, const TArray<FName>& WeaponIds, FName EquippedId, bool bInHasPistol)
{
	// No toasts / rewards: the checkpoint only puts things back. BP equivalent: a "Load" function setting variables.
	AddMoney(InMoney - Money);
	SetAppearance(InAppearance);
	bHasPistol = bInHasPistol;
	for (const FName& Id : WeaponIds)
	{
		if (!InventoryComponent->HasWeapon(Id))
		{
			InventoryComponent->AddWeapon(Id, false);
		}
	}
	if (!EquippedId.IsNone() && InventoryComponent->HasWeapon(EquippedId))
	{
		InventoryComponent->Equip(EquippedId);
	}
}

void AHVPlayerCharacter::ClearCrimeFlag()
{
	bIsCommittingCrime = false;
}

void AHVPlayerCharacter::UpdateDebugText()
{
#if !UE_BUILD_SHIPPING
	if (bShowDebugText && GEngine)
	{
		// BP equivalent: "Print String" with a Key so it overwrites itself instead of stacking.
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.6f, FColor::Yellow,
			FString::Printf(TEXT("%s | Money %d | Crime %s"), *UHVTypesLibrary::DebugDescribeAppearance(Appearance), Money,
				bIsCommittingCrime ? TEXT("YES") : TEXT("no")));
	}
#endif
}

