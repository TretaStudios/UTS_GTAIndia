#include "Combat/HVInventoryComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Misc/ScopeExit.h"
#include "TimerManager.h"
#include "Character/ALSBaseCharacter.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVGunData.h"
#include "Combat/HVMeleeData.h"
#include "Combat/HVWeaponBase.h"
#include "Combat/HVWeaponPickup.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

UHVInventoryComponent::UHVInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // event driven
}

void UHVInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	// Remember the character's own melee data (DA_Melee_Player) so fists can restore it after a weapon swap.
	if (const UHVCombatComponent* Combat = GetOwner() ? GetOwner()->FindComponentByClass<UHVCombatComponent>() : nullptr)
	{
		BaseMeleeData = Combat->MeleeData;
	}

	// Fists are always owned. BP equivalent: "Add" to the Owned array in BeginPlay.
	Owned.Reset();
	FHVOwnedWeapon Fists;
	Fists.Id = HVWeaponIds::Fists();
	Owned.Add(Fists);

	EquippedId = DefaultWeaponId.IsNone() ? HVWeaponIds::Fists() : DefaultWeaponId;
	if (!FindOwned(EquippedId))
	{
		EquippedId = HVWeaponIds::Fists();
	}
	ApplyEquipped();
}

void UHVInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyWeaponActor(); // the gun actor is owned by the world, not by us: don't leave it floating
	FinishHolster();
	UnbindAnimNotifies();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RevealTimer);
		World->GetTimerManager().ClearTimer(HolsterTimer);
	}
	Super::EndPlay(EndPlayReason);
}

const FHVOwnedWeapon* UHVInventoryComponent::FindOwned(FName WeaponId) const
{
	return Owned.FindByPredicate([WeaponId](const FHVOwnedWeapon& W) { return W.Id == WeaponId; });
}

FHVOwnedWeapon* UHVInventoryComponent::FindOwnedMutable(FName WeaponId)
{
	return Owned.FindByPredicate([WeaponId](const FHVOwnedWeapon& W) { return W.Id == WeaponId; });
}

const FHVWeaponEntry* UHVInventoryComponent::FindEntry(FName WeaponId) const
{
	return WeaponData ? WeaponData->Find(WeaponId) : nullptr;
}

const FHVWeaponEntry* UHVInventoryComponent::GetEquippedEntry() const
{
	return FindEntry(EquippedId);
}

bool UHVInventoryComponent::IsRangedEquipped() const
{
	const FHVWeaponEntry* Entry = GetEquippedEntry();
	return Entry && Entry->Kind == EHVWeaponKind::Ranged;
}

TArray<FName> UHVInventoryComponent::GetOwnedIdsInWheelOrder() const
{
	TArray<FName> Ids;
	if (WeaponData)
	{
		for (const FHVWeaponEntry& Entry : WeaponData->Weapons)
		{
			if (FindOwned(Entry.Id))
			{
				Ids.Add(Entry.Id);
			}
		}
	}
	if (Ids.Num() == 0)
	{
		Ids.Add(HVWeaponIds::Fists()); // no data asset: the wheel still shows fists
	}
	return Ids;
}

TArray<FName> UHVInventoryComponent::GetAllWeaponIdsInWheelOrder() const
{
	TArray<FName> Ids;
	if (WeaponData)
	{
		for (const FHVWeaponEntry& Entry : WeaponData->Weapons)
		{
			Ids.Add(Entry.Id);
		}
	}
	if (Ids.Num() == 0)
	{
		Ids.Add(HVWeaponIds::Fists());
	}
	return Ids;
}

FText UHVInventoryComponent::GetAmmoText(FName WeaponId) const
{
	const FHVWeaponEntry* Entry = FindEntry(WeaponId);
	const FHVOwnedWeapon* Mine = FindOwned(WeaponId);
	if (!Entry || !Mine || Entry->bHideAmmo || Entry->Kind != EHVWeaponKind::Ranged)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FString::Printf(TEXT("%d / %d"), Mine->State.AmmoInMag, Mine->State.AmmoReserve));
}

int32 UHVInventoryComponent::MaxReserveFor(FName WeaponId) const
{
	const FHVWeaponEntry* Entry = FindEntry(WeaponId);
	return (Entry && Entry->GunData) ? Entry->GunData->MaxReserve : TNumericLimits<int32>::Max();
}

// ---------------------------------------------------------------- collecting / dropping

bool UHVInventoryComponent::AddWeapon(FName WeaponId, bool bEquipIt)
{
	const FHVWeaponEntry* Entry = FindEntry(WeaponId);
	if (!Entry)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVInventory: unknown weapon id '%s' (not in WeaponData)"), *WeaponId.ToString());
		return false;
	}
	const int32 StartReserve = Entry->GunData ? Entry->GunData->StartReserve : Entry->StartReserveAmmo;
	if (FindOwned(WeaponId))
	{
		AddAmmo(WeaponId, StartReserve); // collected again: it's ammo
		if (bEquipIt)
		{
			Equip(WeaponId);
		}
		return true;
	}

	FHVOwnedWeapon Mine;
	Mine.Id = WeaponId;
	if (Entry->Kind == EHVWeaponKind::Ranged)
	{
		if (Entry->GunData)
		{
			Mine.State = Entry->GunData->MakeStartState();
		}
		else
		{
			Mine.State.AmmoInMag = Entry->MagazineSize;
			Mine.State.AmmoReserve = Entry->StartReserveAmmo;
		}
	}
	Owned.Add(Mine);
	OnWeaponAdded.Broadcast(WeaponId);

	if (bEquipIt || bAutoEquipOnPickup)
	{
		Equip(WeaponId);
	}
	return true;
}

bool UHVInventoryComponent::AddWeaponWithState(FName WeaponId, const FHVWeaponState& State, bool bEquipIt)
{
	const FHVWeaponEntry* Entry = FindEntry(WeaponId);
	if (!Entry)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVInventory: unknown weapon id '%s' (not in WeaponData)"), *WeaponId.ToString());
		return false;
	}
	if (FindOwned(WeaponId))
	{
		AddAmmo(WeaponId, State.AmmoInMag + State.AmmoReserve); // already have one: take its rounds
		if (bEquipIt)
		{
			Equip(WeaponId);
		}
		return true;
	}

	FHVOwnedWeapon Mine;
	Mine.Id = WeaponId;
	Mine.State = State;
	Owned.Add(Mine);
	OnWeaponAdded.Broadcast(WeaponId);
	if (bEquipIt)
	{
		Equip(WeaponId);
	}
	return true;
}

bool UHVInventoryComponent::RemoveWeapon(FName WeaponId)
{
	if (WeaponId == HVWeaponIds::Fists() || !FindOwned(WeaponId))
	{
		return false;
	}
	if (WeaponId == EquippedId)
	{
		SyncStateFromWeapon();
	}
	Owned.RemoveAll([WeaponId](const FHVOwnedWeapon& W) { return W.Id == WeaponId; });
	OnWeaponRemoved.Broadcast(WeaponId);
	if (EquippedId == WeaponId)
	{
		Equip(DefaultWeaponId.IsNone() ? HVWeaponIds::Fists() : DefaultWeaponId);
	}
	return true;
}

bool UHVInventoryComponent::DropWeapon(FName WeaponId)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const FHVWeaponEntry* Entry = FindEntry(WeaponId);
	if (!Owner || !World || WeaponId == HVWeaponIds::Fists() || !FindOwned(WeaponId) || !Entry || !Entry->GunData || !Entry->GunData->PickupClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVInventory: cannot drop '%s' (not owned, fists, or no GunData / PickupClass)"), *WeaponId.ToString());
		return false;
	}
	if (WeaponId == EquippedId)
	{
		SyncStateFromWeapon(); // the live ammo in the gun, not the last saved copy
		if (EquippedWeapon)
		{
			EquippedWeapon->Unequip(true); // fires the weapon Blueprint's "On Dropped"
		}
	}
	const FHVWeaponState DroppedState = FindOwned(WeaponId)->State;
	bSkipHolsterAnim = true; // a dropped gun leaves the hand at once (RemoveWeapon below re-equips fists)
	ON_SCOPE_EXIT { bSkipHolsterAnim = false; };

	// Land in front of the character, on the floor. BP equivalent: Line Trace down + "Spawn Actor".
	FVector Location = Owner->GetActorLocation() + Owner->GetActorForwardVector() * DropDistance;
	FHitResult Floor;
	if (World->LineTraceSingleByChannel(Floor, Location, Location - FVector(0.f, 0.f, 400.f), ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(HVDropFloor), false, Owner)))
	{
		Location = Floor.ImpactPoint + FVector(0.f, 0.f, 15.f);
	}

	// Deferred spawn: the state must be set BEFORE BeginPlay runs.
	const FTransform Transform(FRotator(0.f, Owner->GetActorRotation().Yaw, 0.f), Location);
	if (AHVWeaponPickup* Pickup = World->SpawnActorDeferred<AHVWeaponPickup>(Entry->GunData->PickupClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Pickup->InitializeAsDrop(Entry->GunData, DroppedState, DropPickupDelay);
		Pickup->FinishSpawning(Transform);
	}
	return RemoveWeapon(WeaponId);
}

void UHVInventoryComponent::AddAmmo(FName WeaponId, int32 Rounds)
{
	FHVOwnedWeapon* Mine = FindOwnedMutable(WeaponId);
	if (!Mine)
	{
		return;
	}
	if (EquippedWeapon && WeaponId == EquippedId)
	{
		// The live gun owns the numbers while it is in the hand (it syncs back through HandleWeaponAmmo).
		// Taking rounds away from a gun in the hand is not supported: no gameplay needs it.
		if (Rounds > 0)
		{
			EquippedWeapon->AddReserveAmmo(Rounds);
		}
		return;
	}
	Mine->State.AmmoReserve = FMath::Clamp(Mine->State.AmmoReserve + Rounds, 0, MaxReserveFor(WeaponId));
	OnWeaponStateChanged.Broadcast(WeaponId);
}

// ---------------------------------------------------------------- equipping

bool UHVInventoryComponent::Equip(FName WeaponId)
{
	if (!FindOwned(WeaponId))
	{
		return false;
	}
	const FName Old = EquippedId;
	EquippedId = WeaponId;
	ApplyEquipped();
	if (Old != EquippedId)
	{
		OnEquippedChanged.Broadcast(EquippedId, Old);
	}
	return true;
}

void UHVInventoryComponent::ApplyEquipped()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	UHVCombatComponent* Combat = Owner->FindComponentByClass<UHVCombatComponent>();
	if (Combat)
	{
		Combat->CancelAttack(); // never switch mid-swing
	}
	const FHVWeaponEntry* Entry = GetEquippedEntry();

	// Put the old gun away (writes its final state back first). Gun -> fists: unequip montage, the gun leaves the hand
	// on its UnequipDetach notify. Gun -> gun (or a drop): it goes at once and the new gun's equip montage plays.
	const bool bNextIsGun = Entry && Entry->Kind == EHVWeaponKind::Ranged && Entry->GunData;
	HolsterWeaponActor(!bNextIsGun && !bSkipHolsterAnim);
	EALSOverlayState Overlay = Entry ? Entry->OverlayState : EALSOverlayState::Default;
	if (Entry && Entry->GunData)
	{
		Overlay = Entry->GunData->OverlayState; // the gun asset decides the pose
	}
	if (AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(Owner))
	{
		Character->SetOverlayState(Overlay); // BP equivalent: "Set Overlay State"
	}
	if (Combat && (!Entry || Entry->Kind == EHVWeaponKind::Melee))
	{
		Combat->MeleeData = (Entry && Entry->MeleeData) ? Entry->MeleeData.Get() : BaseMeleeData.Get();
	}
	if (Entry && Entry->Kind == EHVWeaponKind::Ranged && Entry->GunData)
	{
		if (const FHVOwnedWeapon* Mine = FindOwned(EquippedId))
		{
			SpawnWeaponActor(*Entry, *Mine);
		}
	}
	OnWeaponStateChanged.Broadcast(EquippedId); // HUD: dot / ammo block show or hide
}

void UHVInventoryComponent::SpawnWeaponActor(const FHVWeaponEntry& Entry, const FHVOwnedWeapon& Mine)
{
	UHVGunDataAsset* Gun = Entry.GunData;
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Gun || !Gun->WeaponClass || !Char || !World)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVInventory: '%s' has no WeaponClass in its GunData - no gun spawned"), *EquippedId.ToString());
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = Char;
	Params.Instigator = Char;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHVWeaponBase* Weapon = World->SpawnActor<AHVWeaponBase>(Gun->WeaponClass, Char->GetActorTransform(), Params);
	if (!Weapon)
	{
		return;
	}
	// BP equivalent: "Attach Actor To Component" (Snap to Target) on the hand socket, then a relative offset.
	Weapon->AttachToComponent(Char->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Gun->AttachSocket);
	Weapon->SetActorRelativeTransform(Gun->AttachOffset);

	Weapon->OnAmmoChangedDelegate.AddDynamic(this, &UHVInventoryComponent::HandleWeaponAmmo);
	Weapon->OnFireModeChangedDelegate.AddDynamic(this, &UHVInventoryComponent::HandleWeaponMode);
	Weapon->OnFiredDelegate.AddDynamic(this, &UHVInventoryComponent::HandleWeaponFired);
	Weapon->OnReloadStartDelegate.AddDynamic(this, &UHVInventoryComponent::HandleWeaponReloadStart);
	Weapon->OnReloadEndDelegate.AddDynamic(this, &UHVInventoryComponent::HandleWeaponReloadEnd);
	EquippedWeapon = Weapon;

	Weapon->Initialize(Gun, Mine.State, Char);
	Weapon->LockFireFor(Gun->EquipLockTime); // no shots while the gun is being drawn

	World->GetTimerManager().ClearTimer(RevealTimer);
	bRevealPending = false;
	if (Gun->EquipMontage)
	{
		// The gun stays hidden until the hand reaches it: EquipAttach notify, or a fallback point in the montage.
		// BP equivalent: "Set Actor Hidden In Game" -> Play Anim Montage -> On Notify Begin -> unhide.
		BindAnimNotifies();
		Weapon->SetActorHiddenInGame(true);
		bRevealPending = true;
		const float Rate = FMath::Max(0.1f, Gun->EquipMontagePlayRate);
		Char->PlayAnimMontage(Gun->EquipMontage, Rate);
		const float FallbackTime = FMath::Max(0.01f, Gun->EquipMontage->GetPlayLength() * Gun->EquipAttachFallback / Rate);
		TWeakObjectPtr<UHVInventoryComponent> WeakThis(this);
		World->GetTimerManager().SetTimer(RevealTimer, FTimerDelegate::CreateWeakLambda(this, [WeakThis]()
		{
			UHVInventoryComponent* Self = WeakThis.Get();
			if (!Self || !Self->bRevealPending)
			{
				return;
			}
			if (!Self->bWarnedNoEquipNotify && Self->EquippedWeapon && Self->EquippedWeapon->GetGunData())
			{
				Self->bWarnedNoEquipNotify = true;
				const UHVGunDataAsset* G = Self->EquippedWeapon->GetGunData();
				UE_LOG(LogTemp, Warning, TEXT("HVInventory: no '%s' notify in %s - gun shown at %.0f%% of the montage."),
					*G->EquipAttachNotifyName.ToString(), *GetNameSafe(G->EquipMontage), G->EquipAttachFallback * 100.f);
			}
			Self->RevealEquippedWeapon();
		}), FallbackTime, false);
	}
}

void UHVInventoryComponent::RevealEquippedWeapon()
{
	bRevealPending = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RevealTimer);
	}
	if (EquippedWeapon)
	{
		EquippedWeapon->SetActorHiddenInGame(false);
	}
}

void UHVInventoryComponent::BindAnimNotifies()
{
	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || NotifyAnim.Get() == Anim)
	{
		return; // none yet, or already bound to this one
	}
	UnbindAnimNotifies();
	Anim->OnPlayMontageNotifyBegin.AddDynamic(this, &UHVInventoryComponent::HandleMontageNotify);
	NotifyAnim = Anim;
}

void UHVInventoryComponent::UnbindAnimNotifies()
{
	if (UAnimInstance* Anim = NotifyAnim.Get())
	{
		Anim->OnPlayMontageNotifyBegin.RemoveDynamic(this, &UHVInventoryComponent::HandleMontageNotify);
	}
	NotifyAnim.Reset();
}

void UHVInventoryComponent::HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	// Equip: the hand grabbed the gun -> show it.
	if (bRevealPending && EquippedWeapon && EquippedWeapon->GetGunData() && NotifyName == EquippedWeapon->GetGunData()->EquipAttachNotifyName)
	{
		RevealEquippedWeapon();
		return;
	}
	// Unequip: the hand let go -> remove it. (Reversed equip montage: its EquipAttach notify is the same moment.)
	if (HolsteringWeapon && HolsteringWeapon->GetGunData())
	{
		const UHVGunDataAsset* G = HolsteringWeapon->GetGunData();
		if (NotifyName == G->UnequipDetachNotifyName || (!G->UnequipMontage && NotifyName == G->EquipAttachNotifyName))
		{
			FinishHolster();
		}
	}
}

void UHVInventoryComponent::HolsterWeaponActor(bool bAnimated)
{
	FinishHolster(); // an older put-away still running: done now
	if (!EquippedWeapon)
	{
		return;
	}
	UHVGunDataAsset* Gun = EquippedWeapon->GetGunData();
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = Gun ? (Gun->UnequipMontage ? Gun->UnequipMontage.Get() : (Gun->bReverseEquipForUnequip ? Gun->EquipMontage.Get() : nullptr)) : nullptr;
	if (!bAnimated || !Montage || !Anim || bRevealPending)
	{
		DestroyWeaponActor(); // instant (gun->gun switch, drop, death, or it never even appeared)
		return;
	}

	// Detach it from the HUD/state now (like DestroyWeaponActor) but keep the actor until the hand lets go.
	SyncStateFromWeapon();
	AHVWeaponBase* Weapon = EquippedWeapon;
	EquippedWeapon = nullptr;
	Weapon->OnAmmoChangedDelegate.RemoveAll(this);
	Weapon->OnFireModeChangedDelegate.RemoveAll(this);
	Weapon->OnFiredDelegate.RemoveAll(this);
	Weapon->OnReloadStartDelegate.RemoveAll(this);
	Weapon->OnReloadEndDelegate.RemoveAll(this);
	Weapon->Unequip(false);
	HolsteringWeapon = Weapon;
	BindAnimNotifies();

	const float Rate = FMath::Max(0.1f, Gun->UnequipMontagePlayRate);
	const bool bReverse = Gun->UnequipMontage == nullptr;
	const float Length = Montage->GetPlayLength();
	float DetachAfter = Length / Rate; // real unequip montage: at the end if its notify is missing
	if (bReverse)
	{
		// Equip montage backwards, from its end. BP equivalent: "Montage Play" with a negative Play Rate + Starting Position.
		Anim->Montage_Play(Montage, -Rate, EMontagePlayReturnType::MontageLength, FMath::Max(0.f, Length - 0.01f));
		DetachAfter = Length * (1.f - Gun->EquipAttachFallback) / Rate;
	}
	else
	{
		Anim->Montage_Play(Montage, Rate);
	}

	TWeakObjectPtr<UHVInventoryComponent> WeakThis(this);
	const bool bRealUnequip = !bReverse;
	GetWorld()->GetTimerManager().SetTimer(HolsterTimer, FTimerDelegate::CreateWeakLambda(this, [WeakThis, bRealUnequip]()
	{
		UHVInventoryComponent* Self = WeakThis.Get();
		if (!Self || !Self->HolsteringWeapon)
		{
			return;
		}
		if (bRealUnequip && !Self->bWarnedNoUnequipNotify && Self->HolsteringWeapon->GetGunData())
		{
			Self->bWarnedNoUnequipNotify = true;
			UE_LOG(LogTemp, Warning, TEXT("HVInventory: no '%s' notify in %s - gun removed at the montage end."),
				*Self->HolsteringWeapon->GetGunData()->UnequipDetachNotifyName.ToString(), *GetNameSafe(Self->HolsteringWeapon->GetGunData()->UnequipMontage));
		}
		Self->FinishHolster();
	}), FMath::Max(0.01f, DetachAfter), false);
}

void UHVInventoryComponent::FinishHolster()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HolsterTimer);
	}
	if (HolsteringWeapon)
	{
		AHVWeaponBase* Weapon = HolsteringWeapon;
		HolsteringWeapon = nullptr;
		Weapon->Destroy();
	}
}

void UHVInventoryComponent::DestroyWeaponActor()
{
	bRevealPending = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RevealTimer);
	}
	if (!EquippedWeapon)
	{
		return;
	}
	SyncStateFromWeapon();
	AHVWeaponBase* Weapon = EquippedWeapon;
	EquippedWeapon = nullptr; // first, so the handlers below (fired by Unequip) see "no gun"
	Weapon->OnAmmoChangedDelegate.RemoveAll(this);
	Weapon->OnFireModeChangedDelegate.RemoveAll(this);
	Weapon->OnFiredDelegate.RemoveAll(this);
	Weapon->OnReloadStartDelegate.RemoveAll(this);
	Weapon->OnReloadEndDelegate.RemoveAll(this);
	Weapon->Unequip(false);
	Weapon->Destroy();
}

void UHVInventoryComponent::SyncStateFromWeapon()
{
	if (EquippedWeapon)
	{
		if (FHVOwnedWeapon* Mine = FindOwnedMutable(EquippedId))
		{
			Mine->State = EquippedWeapon->GetState();
		}
	}
}

// ---------------------------------------------------------------- weapon -> inventory handlers (keep the state)

void UHVInventoryComponent::HandleWeaponAmmo(int32 AmmoInMag, int32 AmmoReserve)
{
	SyncStateFromWeapon();
	OnWeaponStateChanged.Broadcast(EquippedId);
}

void UHVInventoryComponent::HandleWeaponMode(EHVFireMode NewMode)
{
	SyncStateFromWeapon();
	OnWeaponStateChanged.Broadcast(EquippedId);
}

void UHVInventoryComponent::HandleWeaponFired(AHVWeaponBase* Weapon, FTransform MuzzleTransform)
{
	OnShotFired.Broadcast();
}

void UHVInventoryComponent::HandleWeaponReloadStart(float Duration)
{
	OnWeaponStateChanged.Broadcast(EquippedId);
}

void UHVInventoryComponent::HandleWeaponReloadEnd()
{
	OnWeaponStateChanged.Broadcast(EquippedId);
}

// ---------------------------------------------------------------- gun controls

void UHVInventoryComponent::ReloadEquipped()
{
	if (EquippedWeapon && !bWheelOpen)
	{
		EquippedWeapon->Reload();
	}
}

void UHVInventoryComponent::ToggleEquippedFireMode()
{
	if (EquippedWeapon && !bWheelOpen)
	{
		EquippedWeapon->ToggleFireMode();
	}
}

void UHVInventoryComponent::SetWheelOpen(bool bOpen)
{
	bWheelOpen = bOpen;
	if (bOpen && EquippedWeapon)
	{
		EquippedWeapon->StopFire(); // the wheel is modal: let go of the trigger
	}
}

bool UHVInventoryComponent::PrimaryAction()
{
	if (bWheelOpen)
	{
		return false;
	}
	const FHVWeaponEntry* Entry = GetEquippedEntry();
	if (Entry && Entry->Kind == EHVWeaponKind::Ranged)
	{
		OnPrimaryAction.Broadcast(EquippedId);
		if (EquippedWeapon)
		{
			EquippedWeapon->StartFire();
		}
		return true;
	}
	if (UHVCombatComponent* Combat = GetOwner() ? GetOwner()->FindComponentByClass<UHVCombatComponent>() : nullptr)
	{
		return Combat->RequestAttack();
	}
	return false;
}

void UHVInventoryComponent::PrimaryActionReleased()
{
	if (EquippedWeapon)
	{
		EquippedWeapon->StopFire();
	}
}
