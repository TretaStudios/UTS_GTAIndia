#include "Player/HVPlayerDevMenu.h"

#include "Combat/HVCombatComponent.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHitReactComponent.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Combat/HVWeaponData.h"
#include "Core/HVPlayerController.h"
#include "Core/HVPlayerSettings.h"
#include "Components/ALSDebugComponent.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "Engine/World.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "Player/HVPlayerCharacter.h"
#include "Player/HVAimAssistComponent.h"
#include "Player/HVCameraRigComponent.h"

namespace
{
	/** Display name of any UENUM value, e.g. EALSGait::Running -> "Running". */
	template <typename TEnum>
	FString EnumName(TEnum Value)
	{
		return UEnum::GetDisplayValueAsText(Value).ToString();
	}

	/** Next/previous value of a UENUM, wrapping, skipping the hidden _MAX entry. */
	template <typename TEnum>
	TEnum StepEnum(TEnum Value, int32 Direction)
	{
		const int32 Count = StaticEnum<TEnum>()->NumEnums() - 1;
		return static_cast<TEnum>((static_cast<int32>(Value) + (Direction < 0 ? Count - 1 : 1)) % Count);
	}
}

void HVPlayerDevMenu::Register(AHVPlayerCharacter* Player)
{
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	UHVDevMenuSubsystem* Menu = World ? World->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}

	// Weak pointer: rows must never keep a destroyed player alive or crash after respawn.
	TWeakObjectPtr<AHVPlayerCharacter> Weak(Player);
	const FString Tab = TEXT("Player");

	// --- Appearance (police memory) ---
	FString Section = TEXT("Appearance");
	Menu->AddCycle(Player, Tab, Section, TEXT("Shirt colour"),
		[Weak]() { return Weak.IsValid() ? EnumName(Weak->GetAppearance().ShirtColor) : FString(); },
		[Weak](int32 Dir) { if (Weak.IsValid()) { Weak->CycleShirtColor(Dir); } });
	Menu->AddCycle(Player, Tab, Section, TEXT("Headgear"),
		[Weak]() { return Weak.IsValid() ? Weak->GetAppearance().Headgear.ToString() : FString(); },
		[Weak](int32 Dir) { if (Weak.IsValid()) { Weak->CycleHeadgear(Dir); } });
	Menu->AddToggle(Player, Tab, Section, TEXT("Gamchha (face cover)"),
		[Weak]() { return Weak.IsValid() && Weak->GetAppearance().bFaceCovered; },
		[Weak]() { if (Weak.IsValid()) { Weak->ToggleFaceCover(); } });

	// --- Money ---
	Section = TEXT("Money");
	Menu->AddInfo(Player, Tab, Section, TEXT("Cash (Rs)"),
		[Weak]() { return Weak.IsValid() ? FString::FromInt(Weak->GetMoney()) : FString(); });
	Menu->AddButton(Player, Tab, Section, TEXT("Add money"), TEXT("+100"),
		[Weak]() { if (Weak.IsValid()) { Weak->AddMoney(100); } });
	Menu->AddButton(Player, Tab, Section, TEXT("Add money"), TEXT("+1000"),
		[Weak]() { if (Weak.IsValid()) { Weak->AddMoney(1000); } });
	Menu->AddButton(Player, Tab, Section, TEXT("Reset to start money"), TEXT("Reset"),
		[Weak]() { if (Weak.IsValid()) { Weak->AddMoney(Weak->StartMoney - Weak->GetMoney()); } });

	// --- Crime flag (witnesses, M8) ---
	Section = TEXT("Crime");
	Menu->AddButton(Player, Tab, Section, TEXT("Committing crime"), TEXT("Flag now"),
		[Weak]() { if (Weak.IsValid()) { Weak->FlagCrime(); } },
		[Weak]() { return Weak.IsValid() && Weak->IsCommittingCrime() ? FString(TEXT("YES")) : FString(TEXT("no")); });

	// --- ALS movement (works with or without ALS's debug component) ---
	Section = TEXT("ALS Movement");
	Menu->AddCycle(Player, Tab, Section, TEXT("Overlay pose"),
		[Weak]() { return Weak.IsValid() ? EnumName(Weak->GetOverlayState()) : FString(); },
		[Weak](int32 Dir) { if (Weak.IsValid()) { Weak->SetOverlayState(StepEnum(Weak->GetOverlayState(), Dir)); } });
	Menu->AddCycle(Player, Tab, Section, TEXT("Rotation mode"),
		[Weak]() { return Weak.IsValid() ? EnumName(Weak->GetRotationMode()) : FString(); },
		[Weak](int32 Dir) { if (Weak.IsValid()) { Weak->SetDesiredRotationMode(StepEnum(Weak->GetDesiredRotationMode(), Dir)); } });
	Menu->AddCycle(Player, Tab, Section, TEXT("Gait (desired)"),
		[Weak]() { return Weak.IsValid() ? EnumName(Weak->GetDesiredGait()) : FString(); },
		[Weak](int32 Dir) { if (Weak.IsValid()) { Weak->SetDesiredGait(StepEnum(Weak->GetDesiredGait(), Dir)); } });
	Menu->AddToggle(Player, Tab, Section, TEXT("Crouch"),
		[Weak]() { return Weak.IsValid() && Weak->GetStance() == EALSStance::Crouching; },
		[Weak]()
		{
			if (Weak.IsValid())
			{
				Weak->SetDesiredStance(Weak->GetStance() == EALSStance::Crouching ? EALSStance::Standing : EALSStance::Crouching);
			}
		});
	Menu->AddToggle(Player, Tab, Section, TEXT("Camera right shoulder"),
		[Weak]() { return Weak.IsValid() && Weak->CameraRig && Weak->CameraRig->IsShoulderRight(); },
		[Weak]() { if (Weak.IsValid()) { Weak->SwapShoulder(); } });
	Menu->AddButton(Player, Tab, Section, TEXT("Ragdoll"), TEXT("Toggle"),
		[Weak]() { if (Weak.IsValid()) { Weak->RagdollAction(); } },
		[Weak]() { return Weak.IsValid() ? EnumName(Weak->GetMovementState()) : FString(); });

	// --- ALS debug component (only when BP_HVPlayer has it - see Content/Main/Python/toggle_als_debug.py) ---
	Section = TEXT("ALS Debug");
	auto Debug = [Weak]() -> UALSDebugComponent*
	{
		return Weak.IsValid() ? Weak->FindComponentByClass<UALSDebugComponent>() : nullptr;
	};
	if (!Debug())
	{
		Menu->AddInfo(Player, Tab, Section, TEXT("ALS debug component"),
			[]() { return FString(TEXT("not on BP_HVPlayer (run toggle_als_debug.py)")); });
	}
	else
	{
		Menu->AddToggle(Player, Tab, Section, TEXT("ALS HUD"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->bShowHud; },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleHud(); } });
		Menu->AddToggle(Player, Tab, Section, TEXT("Character info"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->bShowCharacterInfo; },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleCharacterInfo(); } });
		Menu->AddToggle(Player, Tab, Section, TEXT("Debug view (camera)"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->GetDebugView(); },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleDebugView(); } });
		Menu->AddToggle(Player, Tab, Section, TEXT("Layer colours"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->GetShowLayerColors(); },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleLayerColors(); } });
		// DrawDebug lines/shapes are compiled out of Shipping by the engine: the switch works, nothing draws there.
		Menu->AddToggle(Player, Tab, Section, TEXT("Traces (not drawn in Shipping)"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->GetShowTraces(); },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleTraces(); } });
		Menu->AddToggle(Player, Tab, Section, TEXT("Debug shapes (not drawn in Shipping)"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->GetShowDebugShapes(); },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleDebugShapes(); } });
		Menu->AddButton(Player, Tab, Section, TEXT("Debug mesh"), TEXT("Toggle"),
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleDebugMesh(); } });
		Menu->AddToggle(Player, Tab, Section, TEXT("ALS slow motion"),
			[Debug]() { UALSDebugComponent* D = Debug(); return D && D->bSlomo; },
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->ToggleSlomo(); } });
		Menu->AddButton(Player, Tab, Section, TEXT("Focus next debug character"), TEXT("Next"),
			[Debug]() { if (UALSDebugComponent* D = Debug()) { D->FocusedDebugCharacterCycle(true); } });
	}

	// --- Combat tab (melee) ---
	{
		const FString CombatTab = TEXT("Combat");
		const FString Melee = TEXT("Melee");
		Menu->AddInfo(Player, CombatTab, Melee, TEXT("Combo index / attacking / staggered"),
			[Weak]()
			{
				if (!Weak.IsValid() || !Weak->CombatComponent) { return FString(); }
				return FString::Printf(TEXT("%d / %s / %s"), Weak->CombatComponent->GetComboIndex(),
					Weak->CombatComponent->IsAttacking() ? TEXT("yes") : TEXT("no"), Weak->CombatComponent->IsStaggered() ? TEXT("yes") : TEXT("no"));
			});
		Menu->AddToggle(Player, CombatTab, Melee, TEXT("Draw hit boxes, all fighters (PC only)"),
			[]() { return UHVCombatComponent::bDebugDrawAll; },
			[]() { UHVCombatComponent::bDebugDrawAll = !UHVCombatComponent::bDebugDrawAll; });
		Menu->AddToggle(Player, CombatTab, Melee, TEXT("Hit flinch (no-montage hit react), all characters"),
			[]() { return UHVHitReactComponent::bGlobalEnable; },
			[]() { UHVHitReactComponent::bGlobalEnable = !UHVHitReactComponent::bGlobalEnable; });
		Menu->AddInfo(Player, CombatTab, Melee, TEXT("Flinches running now"),
			[]() { return FString::FromInt(UHVHitReactComponent::GetActiveCount()); });
		Menu->AddToggle(Player, CombatTab, Melee, TEXT("Hit-stop"),
			[Weak]() { return Weak.IsValid() && Weak->CombatComponent && Weak->CombatComponent->bEnableHitStop; },
			[Weak]() { if (Weak.IsValid() && Weak->CombatComponent) { Weak->CombatComponent->bEnableHitStop = !Weak->CombatComponent->bEnableHitStop; } });
		Menu->AddButton(Player, CombatTab, Melee, TEXT("Punch"), TEXT("Punch"),
			[Weak]() { if (Weak.IsValid()) { Weak->Punch(); } });
	}

	// --- Weapons (inventory + wheel) ---
	{
		const FString CombatTab = TEXT("Combat");
		const FString Weapons = TEXT("Weapons");
		auto Inventory = [Weak]() -> UHVInventoryComponent* { return Weak.IsValid() ? Weak->InventoryComponent.Get() : nullptr; };

		Menu->AddInfo(Player, CombatTab, Weapons, TEXT("Equipped"),
			[Inventory]() { const UHVInventoryComponent* I = Inventory(); return I ? I->GetEquippedId().ToString() : FString(); });
		Menu->AddCycle(Player, CombatTab, Weapons, TEXT("Equip (owned weapons)"),
			[Inventory]() { const UHVInventoryComponent* I = Inventory(); return I ? I->GetEquippedId().ToString() : FString(); },
			[Inventory](int32 Dir)
			{
				UHVInventoryComponent* I = Inventory();
				if (!I)
				{
					return;
				}
				const TArray<FName> Ids = I->GetOwnedIdsInWheelOrder();
				const int32 Current = FMath::Max(0, Ids.IndexOfByKey(I->GetEquippedId()));
				I->Equip(Ids[(Current + Dir + Ids.Num()) % Ids.Num()]);
			});
		Menu->AddButton(Player, CombatTab, Weapons, TEXT("Open weapon wheel (touch style)"), TEXT("Open"),
			[Weak]()
			{
				if (Weak.IsValid())
				{
					if (AHVPlayerController* PC = Cast<AHVPlayerController>(Weak->GetController())) { PC->OpenWeaponWheel(true); }
				}
			});

		// One grant/remove toggle per weapon in DA_Weapons (Fists is always owned, so it's skipped).
		if (Player->InventoryComponent && Player->InventoryComponent->WeaponData)
		{
			for (const FHVWeaponEntry& Entry : Player->InventoryComponent->WeaponData->Weapons)
			{
				if (Entry.Id == HVWeaponIds::Fists())
				{
					continue;
				}
				const FName Id = Entry.Id;
				const FString Label = FString::Printf(TEXT("Own: %s"), *Id.ToString());
				Menu->AddToggle(Player, CombatTab, Weapons, Label,
					[Inventory, Id]() { const UHVInventoryComponent* I = Inventory(); return I && I->HasWeapon(Id); },
					[Inventory, Id]()
					{
						UHVInventoryComponent* I = Inventory();
						if (!I)
						{
							return;
						}
						if (I->HasWeapon(Id)) { I->RemoveWeapon(Id); } else { I->AddWeapon(Id, false); }
					});
			}
		}
	}

	// --- Weapons tab (guns, M3) ---
	{
		const FString GunTab = TEXT("Weapons");
		const FString Gun = TEXT("Gun in hand");
		auto Inventory = [Weak]() -> UHVInventoryComponent* { return Weak.IsValid() ? Weak->InventoryComponent.Get() : nullptr; };
		auto Weapon = [Inventory]() -> AHVWeaponBase* { UHVInventoryComponent* I = Inventory(); return I ? I->GetEquippedWeapon() : nullptr; };

		Menu->AddInfo(Player, GunTab, Gun, TEXT("Gun / mode"),
			[Weapon]()
			{
				const AHVWeaponBase* W = Weapon();
				return W ? FString::Printf(TEXT("%s / %s"), *W->GetGunData()->WeaponId.ToString(), *UEnum::GetDisplayValueAsText(W->GetFireMode()).ToString()) : FString(TEXT("no gun (fists)"));
			});
		Menu->AddInfo(Player, GunTab, Gun, TEXT("Mag / reserve / reloading"),
			[Weapon]()
			{
				const AHVWeaponBase* W = Weapon();
				return W ? FString::Printf(TEXT("%d / %d / %s"), W->GetState().AmmoInMag, W->GetState().AmmoReserve, W->IsReloading() ? TEXT("yes") : TEXT("no")) : FString();
			});
		Menu->AddButton(Player, GunTab, Gun, TEXT("Give pistol (and equip)"), TEXT("Give"),
			[Inventory]() { if (UHVInventoryComponent* I = Inventory()) { I->AddWeapon(HVWeaponIds::Pistol(), true); } });
		Menu->AddButton(Player, GunTab, Gun, TEXT("Fill ammo (+999 reserve)"), TEXT("Fill"),
			[Inventory]()
			{
				if (UHVInventoryComponent* I = Inventory())
				{
					I->AddAmmo(I->GetEquippedId(), 999);
				}
			});
		Menu->AddButton(Player, GunTab, Gun, TEXT("Switch fire mode"), TEXT("Next"),
			[Inventory]() { if (UHVInventoryComponent* I = Inventory()) { I->ToggleEquippedFireMode(); } });
		Menu->AddButton(Player, GunTab, Gun, TEXT("Reload"), TEXT("Reload"),
			[Inventory]() { if (UHVInventoryComponent* I = Inventory()) { I->ReloadEquipped(); } });
		Menu->AddButton(Player, GunTab, Gun, TEXT("Drop gun in hand (ammo stays with it)"), TEXT("Drop"),
			[Inventory]() { if (UHVInventoryComponent* I = Inventory()) { I->DropWeapon(I->GetEquippedId()); } });

		const FString DebugSection = TEXT("Debug");
		Menu->AddToggle(Player, GunTab, DebugSection, TEXT("Infinite ammo"),
			[]() { return AHVWeaponBase::bDevInfiniteAmmo; },
			[]() { AHVWeaponBase::bDevInfiniteAmmo = !AHVWeaponBase::bDevInfiniteAmmo; });
		Menu->AddToggle(Player, GunTab, DebugSection, TEXT("Draw shot traces (PC only, not on phone)"),
			[]() { return AHVWeaponBase::bDevDrawTraces; },
			[]() { AHVWeaponBase::bDevDrawTraces = !AHVWeaponBase::bDevDrawTraces; });
		Menu->AddToggle(Player, GunTab, DebugSection, TEXT("No spread (perfect aim)"),
			[]() { return AHVWeaponBase::bDevNoSpread; },
			[]() { AHVWeaponBase::bDevNoSpread = !AHVWeaponBase::bDevNoSpread; });
		Menu->AddToggle(Player, GunTab, DebugSection, TEXT("Impact FX (sparks)"),
			[]() { return AHVWeaponBase::bDevImpactFX; },
			[]() { AHVWeaponBase::bDevImpactFX = !AHVWeaponBase::bDevImpactFX; });
	}

	// --- Aim assist (Player tab). Mode is saved on the device; the three switches are runtime only. ---
	{
		const FString AssistSection = TEXT("Aim assist");
		auto Assist = [Weak]() -> UHVAimAssistComponent* { return Weak.IsValid() ? Weak->AimAssistComponent.Get() : nullptr; };
		Menu->AddCycle(Player, Tab, AssistSection, TEXT("Mode (Auto = touch only)"),
			[]()
			{
				switch (UHVPlayerSettings::Get()->AimAssistMode)
				{
				case EHVAimAssistMode::On:  return FString(TEXT("On"));
				case EHVAimAssistMode::Off: return FString(TEXT("Off"));
				default:                    return FString(TEXT("Auto"));
				}
			},
			[](int32 Dir)
			{
				UHVPlayerSettings* S = UHVPlayerSettings::Get();
				const int32 Next = (static_cast<int32>(S->AimAssistMode) + (Dir >= 0 ? 1 : 2)) % 3; // 3 entries, wraps both ways
				S->SetAimAssistMode(static_cast<EHVAimAssistMode>(Next));
			});
		Menu->AddToggle(Player, Tab, AssistSection, TEXT("Snap on AIM"),
			[Assist]() { const UHVAimAssistComponent* A = Assist(); return A && A->bSnapEnabled; },
			[Assist]() { if (UHVAimAssistComponent* A = Assist()) { A->bSnapEnabled = !A->bSnapEnabled; } });
		Menu->AddToggle(Player, Tab, AssistSection, TEXT("Friction"),
			[Assist]() { const UHVAimAssistComponent* A = Assist(); return A && A->bFrictionEnabled; },
			[Assist]() { if (UHVAimAssistComponent* A = Assist()) { A->bFrictionEnabled = !A->bFrictionEnabled; } });
		Menu->AddToggle(Player, Tab, AssistSection, TEXT("Magnetism"),
			[Assist]() { const UHVAimAssistComponent* A = Assist(); return A && A->bMagnetEnabled; },
			[Assist]() { if (UHVAimAssistComponent* A = Assist()) { A->bMagnetEnabled = !A->bMagnetEnabled; } });
		Menu->AddInfo(Player, Tab, AssistSection, TEXT("Assist active now"),
			[Assist]() { const UHVAimAssistComponent* A = Assist(); return A && A->IsAssistActive() ? FString(TEXT("yes")) : FString(TEXT("no")); });
		Menu->AddInfo(Player, Tab, AssistSection, TEXT("Target"),
			[Assist]()
			{
				const UHVAimAssistComponent* A = Assist();
				const AHVCharacterBase* T = A ? A->GetCurrentTarget() : nullptr;
				return T ? FString::Printf(TEXT("%s  %.1f deg"), *T->GetName(), A->GetTargetAngleDeg()) : FString(TEXT("none"));
			});
		Menu->AddInfo(Player, Tab, AssistSection, TEXT("Crosshair over enemy"),
			[Assist]() { const UHVAimAssistComponent* A = Assist(); return A && A->IsCrosshairOverEnemy() ? FString(TEXT("yes")) : FString(TEXT("no")); });
	}

	// --- Camera tab (our SpringArm camera; live-edits the profile being shown, values are NOT saved to the asset) ---
	{
		const FString CamTab = TEXT("Camera");
		const FString Live = TEXT("Live profile (edit, then copy the numbers into DA_CameraProfiles)");
		auto Rig = [Weak]() -> UHVCameraRigComponent* { return Weak.IsValid() ? Weak->CameraRig.Get() : nullptr; };

		Menu->AddInfo(Player, CamTab, Live, TEXT("Active profile"),
			[Rig]() { const UHVCameraRigComponent* R = Rig(); return R ? R->GetActiveProfileName() : FString(); });
		// Saved on the device (GameUserSettings.ini). A future Settings screen calls UHVPlayerSettings::SetAimInputMode.
		Menu->AddCycle(Player, CamTab, Live, TEXT("Aim input (Hold / Toggle)"),
			[]() { return UHVPlayerSettings::Get()->AimInputMode == EHVAimInputMode::Toggle ? FString(TEXT("Toggle")) : FString(TEXT("Hold")); },
			[Weak](int32 Dir)
			{
				UHVPlayerSettings* S = UHVPlayerSettings::Get();
				S->SetAimInputMode(S->AimInputMode == EHVAimInputMode::Toggle ? EHVAimInputMode::Hold : EHVAimInputMode::Toggle);
				if (Weak.IsValid() && Weak->IsAimHeld())
				{
					Weak->SetAimHeld(false); // switching mid-aim: start clean
				}
			});
		// Which guns have a dot is weapon data (DA_Weapon_* -> Crosshair Type); this is the player's "when".
		// Cycles: project default -> Gun held -> Only aiming. The default is set in Project Settings > Hafta Player Defaults.
		Menu->AddCycle(Player, CamTab, Live, TEXT("Aim dot (Default / Gun held / Only aiming)"),
			[]()
			{
				const UHVPlayerSettings* S = UHVPlayerSettings::Get();
				const FString Eff = S->GetEffectiveAimDotMode() == EHVAimDotMode::OnlyWhileAiming ? TEXT("Only aiming") : TEXT("Gun held");
				return S->AimDotMode == EHVAimDotMode::UseProjectDefault ? FString::Printf(TEXT("Default (%s)"), *Eff) : Eff;
			},
			[](int32 Dir)
			{
				UHVPlayerSettings* S = UHVPlayerSettings::Get();
				const int32 Next = (static_cast<int32>(S->AimDotMode) + (Dir >= 0 ? 1 : 2)) % 3; // 3 entries, wraps both ways
				S->SetAimDotMode(static_cast<EHVAimDotMode>(Next));
			});
		Menu->AddToggle(Player, CamTab, Live, TEXT("Aim (needs a gun)"),
			[Weak]() { return Weak.IsValid() && Weak->IsAimHeld(); },
			[Weak]() { if (Weak.IsValid()) { Weak->SetAimHeld(!Weak->IsAimHeld()); } });
		Menu->AddToggle(Player, CamTab, Live, TEXT("Right shoulder"),
			[Rig]() { const UHVCameraRigComponent* R = Rig(); return R && R->IsShoulderRight(); },
			[Weak]() { if (Weak.IsValid()) { Weak->SwapShoulder(); } });

		// One +/- row per value. BP equivalent: buttons that add to a struct field and re-apply.
		// Template so a field can be float (ArmLength) or double (FVector components in UE5).
		auto AddValue = [Menu, Player, &CamTab, &Live, Rig](const TCHAR* Label, float Step, auto FieldFn)
		{
			TFunction<decltype(FieldFn(std::declval<FHVCameraProfile&>()))(FHVCameraProfile&)> Field = FieldFn;
			Menu->AddCycle(Player, CamTab, Live, Label,
				[Rig, Field]()
				{
					UHVCameraRigComponent* R = Rig();
					FHVCameraProfile* P = R ? R->GetEditableTargetProfile() : nullptr;
					return P ? FString::SanitizeFloat(Field(*P)) : FString();
				},
				[Rig, Field, Step](int32 Dir)
				{
					UHVCameraRigComponent* R = Rig();
					if (FHVCameraProfile* P = R ? R->GetEditableTargetProfile() : nullptr)
					{
						Field(*P) += Step * Dir;
						R->RefreshNow();
					}
				});
		};
		AddValue(TEXT("Arm length"), 10.f, [](FHVCameraProfile& P) -> float& { return P.ArmLength; });
		AddValue(TEXT("Shoulder offset (Y)"), 5.f, [](FHVCameraProfile& P) -> double& { return P.SocketOffset.Y; });
		AddValue(TEXT("Camera height (socket Z)"), 5.f, [](FHVCameraProfile& P) -> double& { return P.SocketOffset.Z; });
		AddValue(TEXT("Pivot height (target Z)"), 5.f, [](FHVCameraProfile& P) -> double& { return P.TargetOffset.Z; });
		AddValue(TEXT("FOV"), 2.f, [](FHVCameraProfile& P) -> float& { return P.FOV; });
		AddValue(TEXT("Lag speed"), 1.f, [](FHVCameraProfile& P) -> float& { return P.LagSpeed; });
		AddValue(TEXT("Look sensitivity x"), 0.05f, [](FHVCameraProfile& P) -> float& { return P.LookSensitivityScale; });
		AddValue(TEXT("Blend time (into this)"), 0.05f, [](FHVCameraProfile& P) -> float& { return P.BlendTime; });
		Menu->AddCycle(Player, CamTab, TEXT("Gun stance"), TEXT("Hip-fire face time (s)"),
			[Weak]() { return Weak.IsValid() ? FString::SanitizeFloat(Weak->HipFireFaceTime) : FString(); },
			[Weak](int32 Dir) { if (Weak.IsValid()) { Weak->HipFireFaceTime = FMath::Max(0.f, Weak->HipFireFaceTime + 0.1f * Dir); } });
	}

	// --- Our debug text ---
	Section = TEXT("Debug");
	Menu->AddToggle(Player, Tab, Section, TEXT("Appearance/money debug text"),
		[Weak]() { return Weak.IsValid() && Weak->bShowDebugText; },
		[Weak]() { if (Weak.IsValid()) { Weak->bShowDebugText = !Weak->bShowDebugText; } });
}

