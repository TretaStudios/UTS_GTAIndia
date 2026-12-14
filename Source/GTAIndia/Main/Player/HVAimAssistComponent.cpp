#include "Player/HVAimAssistComponent.h"

#include "Combat/HVGunData.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/HVCharacterBase.h"
#include "Core/HVPlayerSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Player/HVAimAssistTuning.h"
#include "Player/HVPlayerCharacter.h"
#include "TimerManager.h"

UHVAimAssistComponent::UHVAimAssistComponent()
{
	// Tick is switched on only while AIM is held (snap + magnet). BP equivalent: "Set Component Tick Enabled".
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UHVAimAssistComponent::BeginPlay()
{
	Super::BeginPlay();
	// Auto mode: on a phone the player is a touch player from the start; on PC it flips on the first touch drag.
	bLastLookWasTouch = PLATFORM_ANDROID || PLATFORM_IOS;

	if (UWorld* World = GetWorld())
	{
		const float Interval = 1.f / FMath::Max(1.f, GetTuning()->ScanRateHz);
		// BP equivalent: "Set Timer by Function Name" (looping). Random first delay so scans don't line up with other 20 Hz timers.
		World->GetTimerManager().SetTimer(ScanTimer, this, &UHVAimAssistComponent::Scan, Interval, true, FMath::FRandRange(0.f, Interval));
	}
}

void UHVAimAssistComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
	}
	Super::EndPlay(EndPlayReason);
}

const UHVAimAssistTuning* UHVAimAssistComponent::GetTuning() const
{
	return Tuning ? Tuning.Get() : GetDefault<UHVAimAssistTuning>();
}

AHVPlayerCharacter* UHVAimAssistComponent::GetPlayer() const
{
	return Cast<AHVPlayerCharacter>(GetOwner());
}

AHVCharacterBase* UHVAimAssistComponent::GetCurrentTarget() const
{
	AHVCharacterBase* T = Target.Get();
	return (T && bTargetVisible && !T->IsDead() && !T->IsDowned()) ? T : nullptr;
}

bool UHVAimAssistComponent::IsEnemyOf(const AHVCharacterBase* Viewer, const AHVCharacterBase* Other)
{
	if (!Viewer || !Other || Viewer == Other)
	{
		return false;
	}
	// Enemy team, OR he is deliberately hunting us (a gang member with a grudge). BP equivalent: Get Team Attitude + a Branch.
	return Viewer->GetTeamAttitudeTowards(*Other) == ETeamAttitude::Hostile || Other->IsHuntingActor(Viewer);
}

bool UHVAimAssistComponent::IsAssistActive() const
{
	switch (UHVPlayerSettings::Get()->AimAssistMode)
	{
	case EHVAimAssistMode::On:  return true;
	case EHVAimAssistMode::Off: return false;
	default:                    return bLastLookWasTouch; // Auto
	}
}

bool UHVAimAssistComponent::GetView(FVector& OutLocation, FRotator& OutRotation) const
{
	if (const APlayerController* PC = Cast<APlayerController>(GetPlayer() ? GetPlayer()->GetController() : nullptr))
	{
		PC->GetPlayerViewPoint(OutLocation, OutRotation);
		return true;
	}
	return false;
}

FVector UHVAimAssistComponent::GetAimPoint(const AHVCharacterBase* Who) const
{
	const UHVAimAssistTuning* T = GetTuning();
	const USkeletalMeshComponent* Mesh = Who->GetMesh();
	if (Mesh && !T->ChestBone.IsNone() && Mesh->GetBoneIndex(T->ChestBone) != INDEX_NONE)
	{
		return Mesh->GetSocketLocation(T->ChestBone); // a bone name works as a socket name
	}
	return Who->GetActorLocation() + FVector(0.f, 0.f, T->ChestHeight);
}

float UHVAimAssistComponent::AngleToDeg(const FVector& ViewLocation, const FRotator& ViewRotation, const FVector& Point) const
{
	const FVector ToPoint = (Point - ViewLocation).GetSafeNormal();
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ViewRotation.Vector(), ToPoint), -1.f, 1.f)));
}

float UHVAimAssistComponent::GetTargetAngleDeg() const
{
	FVector Loc;
	FRotator Rot;
	const AHVCharacterBase* T = GetCurrentTarget();
	return (T && GetView(Loc, Rot)) ? AngleToDeg(Loc, Rot, GetAimPoint(T)) : -1.f;
}

bool UHVAimAssistComponent::IsCrosshairOverEnemy() const
{
	FVector Loc;
	FRotator Rot;
	const AHVCharacterBase* T = GetCurrentTarget();
	if (!T || !GetView(Loc, Rot))
	{
		return false;
	}
	const UHVAimAssistTuning* Tune = GetTuning();
	const FVector Point = GetAimPoint(T);
	const float Dist = FMath::Max(1.f, FVector::Dist(Loc, Point));
	// Close enemies are wide on screen, far ones are thin: the cone follows the body size, never below FrictionCone.
	const float HalfAngle = FMath::Max(Tune->FrictionCone, FMath::RadiansToDegrees(FMath::Atan2(Tune->FrictionRadius, Dist)));
	return AngleToDeg(Loc, Rot, Point) <= HalfAngle;
}

float UHVAimAssistComponent::ProcessLookInput(float Value)
{
	if (Value != 0.f)
	{
		bLastLookWasTouch = bInTouchLook; // Auto mode reads this: touch drag = assist on, mouse / pad = off
	}
	if (bFrictionEnabled && IsAssistActive() && IsCrosshairOverEnemy())
	{
		Value *= GetTuning()->FrictionScale;
	}
	return Value;
}

void UHVAimAssistComponent::SetTarget(AHVCharacterBase* NewTarget, bool bVisible)
{
	Target = NewTarget;
	bTargetVisible = NewTarget != nullptr && bVisible;
}

void UHVAimAssistComponent::Scan()
{
	AHVPlayerCharacter* Player = GetPlayer();
	UWorld* World = GetWorld();
	FVector ViewLoc;
	FRotator ViewRot;
	AHVWeaponBase* Gun = (Player && Player->InventoryComponent) ? Player->InventoryComponent->GetEquippedWeapon() : nullptr;
	// No gun (fists), dead, or no camera yet: nothing to assist. Skipping keeps the Phase 1 brawl free of this cost.
	if (!World || !Player || Player->IsDead() || !Player->HasGunEquipped() || !Gun || !GetView(ViewLoc, ViewRot))
	{
		SetTarget(nullptr, false);
		return;
	}

	const UHVAimAssistTuning* Tune = GetTuning();
	const UHVGunDataAsset* GunData = Gun->GetGunData();
	const float MaxRange = FMath::Min(Tune->MaxRange, GunData ? GunData->Range : Tune->MaxRange);

	// Best = smallest mix of angle (mostly) and distance (a little). BP equivalent: ForEachLoop over All Actors Of Class + a "best" variable.
	AHVCharacterBase* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<AHVCharacterBase> It(World); It; ++It)
	{
		AHVCharacterBase* C = *It;
		if (!IsEnemyOf(Player, C) || C->IsDead() || C->IsDowned())
		{
			continue;
		}
		const FVector Point = GetAimPoint(C);
		const float Dist = FVector::Dist(Player->GetActorLocation(), Point);
		if (Dist > MaxRange)
		{
			continue;
		}
		const float Angle = AngleToDeg(ViewLoc, ViewRot, Point);
		if (Angle > Tune->SnapCone)
		{
			continue;
		}
		const float Score = Angle / FMath::Max(0.1f, Tune->SnapCone) + 0.25f * (Dist / MaxRange);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = C;
		}
	}
	if (!Best)
	{
		SetTarget(nullptr, false);
		return;
	}

	// One visibility trace, to the best candidate only (cover / walls hide him). The same channel the bullets use.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVAimAssist), false);
	Params.AddIgnoredActor(Player);
	Params.AddIgnoredActor(Best);
	Params.AddIgnoredActor(Gun);
	const ECollisionChannel Channel = GunData ? static_cast<ECollisionChannel>(GunData->TraceChannel) : ECC_Visibility;
	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, ViewLoc, GetAimPoint(Best), Channel, Params);
	SetTarget(Best, !bBlocked);
}

void UHVAimAssistComponent::NotifyAimChanged(bool bAiming)
{
	bAimHeldNow = bAiming;
	bSnapping = false;
	SetComponentTickEnabled(bAiming);
	if (!bAiming)
	{
		return;
	}
	Scan(); // fresh target for the press (the timer's last result can be 50 ms old)

	FVector Loc;
	FRotator Rot;
	const AHVCharacterBase* T = GetCurrentTarget();
	APlayerController* PC = GetPlayer() ? Cast<APlayerController>(GetPlayer()->GetController()) : nullptr;
	if (T && PC && bSnapEnabled && IsAssistActive() && GetView(Loc, Rot)
		&& AngleToDeg(Loc, Rot, GetAimPoint(T)) <= GetTuning()->SnapCone)
	{
		bSnapping = true;
		SnapElapsed = 0.f;
		SnapStart = PC->GetControlRotation();
	}
}

void UHVAimAssistComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	APlayerController* PC = GetPlayer() ? Cast<APlayerController>(GetPlayer()->GetController()) : nullptr;
	const AHVCharacterBase* T = GetCurrentTarget();
	FVector Loc;
	FRotator Rot;
	if (!bAimHeldNow || !PC || !T || !IsAssistActive() || !GetView(Loc, Rot))
	{
		bSnapping = false;
		return;
	}
	const UHVAimAssistTuning* Tune = GetTuning();
	// The direction from the camera to his chest = the control rotation that puts the crosshair on him (the arm follows it).
	FRotator Desired = (GetAimPoint(T) - Loc).Rotation();
	Desired.Roll = 0.f;
	const FRotator Current = PC->GetControlRotation();

	if (bSnapping)
	{
		SnapElapsed += DeltaTime;
		const float Alpha = FMath::Clamp(SnapElapsed / FMath::Max(0.01f, Tune->SnapTime), 0.f, 1.f);
		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);
		FRotator NewRot = FQuat::Slerp(SnapStart.Quaternion(), Desired.Quaternion(), Eased).Rotator();
		NewRot.Roll = 0.f;
		PC->SetControlRotation(NewRot); // only the control rotation: the camera arm and ALS both follow it
		bSnapping = Alpha < 1.f;
		return;
	}

	if (bMagnetEnabled)
	{
		const float Angle = AngleToDeg(Loc, Rot, GetAimPoint(T));
		if (Angle > KINDA_SMALL_NUMBER && Angle <= Tune->MagnetCone)
		{
			const float Step = FMath::Min(Angle, Tune->MagnetRate * DeltaTime);
			const FRotator Delta = (Desired - Current).GetNormalized();
			FRotator NewRot = Current + Delta * (Step / Angle); // a fraction of the way: Step degrees of the Angle
			NewRot.Roll = 0.f;
			PC->SetControlRotation(NewRot);
		}
	}
}
