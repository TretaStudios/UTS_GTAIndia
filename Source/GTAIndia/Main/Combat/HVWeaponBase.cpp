#include "Combat/HVWeaponBase.h"

#include "Animation/AnimMontage.h"
#include "Camera/CameraShakeBase.h"
#include "Combat/HVFinisherSubsystem.h"
#include "Combat/HVAimProvider.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHitReactComponent.h"
#include "Combat/HVTracerSubsystem.h"
#include "Cover/HVCoverSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/HVCharacterBase.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"

bool AHVWeaponBase::bDevInfiniteAmmo = false;
bool AHVWeaponBase::bDevDrawTraces = false;
bool AHVWeaponBase::bDevNoSpread = false;
bool AHVWeaponBase::bDevImpactFX = true;

namespace
{
	// Mobile FX budget (plan section 5): shared by every gun so 4 cops firing together can't spawn 4 flashes + 4 impacts
	// each. Entries are "time this slot frees up". BP equivalent: a global counter in a manager Blueprint.
	TArray<double> GFlashSlots;
	TArray<double> GImpactSlots;

	bool ConsumeBudget(TArray<double>& Slots, double Now, double Lifetime, int32 Max)
	{
		// Also drop entries from a previous PIE session (world time restarts at 0).
		Slots.RemoveAll([Now, Lifetime](double Free) { return Free <= Now || Free > Now + Lifetime + 1.0; });
		if (Slots.Num() >= Max)
		{
			return false;
		}
		Slots.Add(Now + Lifetime);
		return true;
	}
}

AHVWeaponBase::AHVWeaponBase()
{
	PrimaryActorTick.bCanEverTick = false; // timers only
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // shots must never hit the gun itself
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false); // mobile: a small prop, the shadow is not worth the draw calls
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
	MuzzleFlashComp = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("MuzzleFlashComp"));
	MuzzleFlashComp->SetupAttachment(Mesh);
	MuzzleFlashComp->bAutoActivate = false;
}

void AHVWeaponBase::Initialize(UHVGunDataAsset* InData, const FHVWeaponState& InState, AActor* InShooter)
{
	Data = InData ? InData : GunData.Get();
	State = InState;
	Shooter = InShooter;
	bEquipped = true;
	bTriggerHeld = false;
	bTriggerLatched = false;
	bReloading = false;
	if (Data && !Data->IsModeAllowed(State.FireMode))
	{
		State.FireMode = Data->MakeStartState().FireMode; // saved mode the gun no longer allows
	}
	bShotPending = false;
	FireUnlockTime = 0.0;
	if (Data)
	{
		PlaySoundSoft(Data->EquipSound, GetActorLocation());
	}
	MuzzleParticleSetup();
	BindAnimNotifies();
	OnEquipped(InShooter);
	BroadcastAmmo();
	OnFireModeChanged(State.FireMode);
	OnFireModeChangedDelegate.Broadcast(State.FireMode);
}

void AHVWeaponBase::MuzzleParticleSetup()
{
	// MuzzleFlashComp is a default subobject made in the constructor (already registered), so we only configure it.
	// If the data asset has no Cascade particle, whatever template the weapon Blueprint set on the component stays.
	if (Data && MuzzleFlashComp)
	{
		if (Data->MuzzleFlashCascade)
		{
			MuzzleFlashComp->SetTemplate(Data->MuzzleFlashCascade);
		}
		MuzzleFlashComp->bAutoActivate = false;
		// Same placement rule as GetMuzzleTransform(): socket if it exists, else the data asset's local offset.
		if (Mesh->DoesSocketExist(Data->MuzzleSocket))
		{
			MuzzleFlashComp->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Data->MuzzleSocket);
		}
		else
		{
			MuzzleFlashComp->AttachToComponent(Mesh, FAttachmentTransformRules::KeepRelativeTransform);
			MuzzleFlashComp->SetRelativeLocationAndRotation(Data->MuzzleLocalOffset, Data->MuzzleLocalRotation);
		}
		if (Data->MuzzleFlashCascade)
		{
			MuzzleFlashComp->SetRelativeScale3D(Data->MuzzleFlashScale); // after attaching: snapping keeps the WORLD scale
		}
	}
}


void AHVWeaponBase::Unequip(bool bDropped)
{
	StopFire();
	CancelReload();
	GetWorldTimerManager().ClearTimer(BurstTimer);
	GetWorldTimerManager().ClearTimer(AutoReloadTimer);
	GetWorldTimerManager().ClearTimer(FireNotifyTimer);
	bShotPending = false; // a switched-away gun never fires its pending bullet
	UnbindAnimNotifies();
	if (bEquipped)
	{
		bEquipped = false;
		if (bDropped)
		{
			OnDropped();
		}
		OnUnequipped();
	}
}

void AHVWeaponBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	UnbindAnimNotifies();
	Super::EndPlay(EndPlayReason);
}

bool AHVWeaponBase::CanFire() const
{
	const UWorld* World = GetWorld();
	const bool bUnlocked = !World || World->GetTimeSeconds() >= FireUnlockTime;
	return bEquipped && Data && !bReloading && State.AmmoInMag > 0 && bUnlocked;
}

void AHVWeaponBase::LockFireFor(float Seconds)
{
	if (const UWorld* World = GetWorld())
	{
		FireUnlockTime = World->GetTimeSeconds() + FMath::Max(0.f, Seconds);
	}
}

// ---------------------------------------------------------------- anim notifies

void AHVWeaponBase::BindAnimNotifies()
{
	UnbindAnimNotifies();
	const ACharacter* Char = Cast<ACharacter>(Shooter);
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	if (Anim)
	{
		// Fires for every "Play Montage Notify" in any montage on the shooter; we filter by name.
		// BP equivalent: AnimBP "Montage Notify Begin" / the Play Montage node's "On Notify Begin" pin.
		Anim->OnPlayMontageNotifyBegin.AddDynamic(this, &AHVWeaponBase::HandleMontageNotify);
		BoundAnim = Anim;
	}
}

void AHVWeaponBase::UnbindAnimNotifies()
{
	if (UAnimInstance* Anim = BoundAnim.Get())
	{
		Anim->OnPlayMontageNotifyBegin.RemoveDynamic(this, &AHVWeaponBase::HandleMontageNotify);
	}
	BoundAnim.Reset();
}

void AHVWeaponBase::HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	if (!Data || !bEquipped)
	{
		return;
	}
	if (NotifyName == Data->FireNotifyName && bShotPending)
	{
		GetWorldTimerManager().ClearTimer(FireNotifyTimer);
		bShotPending = false;
		ExecuteShot();
	}
	else if (NotifyName == Data->ReloadRefillNotifyName && bReloading)
	{
		RefillMag(); // the new mag is in: ammo moves now; the reload ends at ReloadTime
	}
}

// ---------------------------------------------------------------- trigger

void AHVWeaponBase::StartFire()
{
	if (!bEquipped || !Data)
	{
		return;
	}
	bTriggerHeld = true;
	if (GetWorld()->GetTimeSeconds() < FireUnlockTime)
	{
		// Still drawing the gun: Auto fire starts when the draw ends (held trigger); a single tap is dropped.
		if (State.FireMode == EHVFireMode::Auto)
		{
			GetWorldTimerManager().SetTimer(LoopTimer, this, &AHVWeaponBase::LoopTick, FMath::Max(0.01, FireUnlockTime - GetWorld()->GetTimeSeconds()), false);
		}
		return;
	}
	FireTrigger();
}

void AHVWeaponBase::StopFire()
{
	bTriggerHeld = false;
	bTriggerLatched = false; // Single / Burst re-arm on release
	GetWorldTimerManager().ClearTimer(LoopTimer);
}

void AHVWeaponBase::FireTrigger()
{
	if (bReloading || bTriggerLatched)
	{
		return;
	}
	// A cinematic finisher is playing and our shooter isn't its attacker: hold fire (AI waits for it to end).
	if (UHVFinisherSubsystem::IsHoldingAttacks(Shooter))
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now < NextFireTime)
	{
		// Too soon after the last shot: Auto keeps going when the interval passes, a tap during cooldown is dropped.
		if (State.FireMode == EHVFireMode::Auto && !World->GetTimerManager().IsTimerActive(LoopTimer))
		{
			World->GetTimerManager().SetTimer(LoopTimer, this, &AHVWeaponBase::LoopTick, FMath::Max(0.01, NextFireTime - Now), false);
		}
		return;
	}
	if (State.AmmoInMag <= 0)
	{
		DryFire();
		return;
	}

	switch (State.FireMode)
	{
	case EHVFireMode::Single:
		FireOneShot();
		bTriggerLatched = true;
		break;
	case EHVFireMode::Auto:
		FireOneShot();
		World->GetTimerManager().SetTimer(LoopTimer, this, &AHVWeaponBase::LoopTick, Data->FireInterval, false);
		break;
	case EHVFireMode::Burst:
		BurstRemaining = FMath::Max(1, Data->BurstCount);
		bTriggerLatched = true;
		BurstTick();
		break;
	}
}

void AHVWeaponBase::LoopTick()
{
	if (!bTriggerHeld || !bEquipped || !Data || bReloading)
	{
		return;
	}
	if (State.AmmoInMag <= 0)
	{
		DryFire();
		return;
	}
	FireOneShot();
	GetWorldTimerManager().SetTimer(LoopTimer, this, &AHVWeaponBase::LoopTick, Data->FireInterval, false);
}

void AHVWeaponBase::BurstTick()
{
	if (!bEquipped || !Data || bReloading || State.AmmoInMag <= 0 || BurstRemaining <= 0)
	{
		BurstRemaining = 0;
		return;
	}
	FireOneShot();
	if (--BurstRemaining > 0)
	{
		GetWorldTimerManager().SetTimer(BurstTimer, this, &AHVWeaponBase::BurstTick, Data->BurstInterval, false);
	}
}

void AHVWeaponBase::DryFire()
{
	GetWorldTimerManager().ClearTimer(LoopTimer);
	// Empty mag: try to reload at once (mobile friendly), otherwise click.
	if (Data->bAutoReload && State.AmmoReserve > 0)
	{
		Reload();
		return;
	}
	NextFireTime = GetWorld()->GetTimeSeconds() + Data->FireInterval; // stops a held trigger spamming clicks
	PlaySoundSoft(Data->DryFireSound, GetMuzzleTransform().GetLocation());
	OnDryFire();
}

// ---------------------------------------------------------------- one shot

bool AHVWeaponBase::ResolveAim(FVector& OutOrigin, FVector& OutDirection, bool& bOutCamera) const
{
	if (const IHVAimProvider* Provider = Cast<IHVAimProvider>(Shooter))
	{
		return Provider->GetAimView(OutOrigin, OutDirection, bOutCamera);
	}
	if (const APawn* Pawn = Cast<APawn>(Shooter))
	{
		OutOrigin = Pawn->GetPawnViewLocation();
		OutDirection = Pawn->GetBaseAimRotation().Vector();
		bOutCamera = false;
		return true;
	}
	return false;
}

float AHVWeaponBase::GetCurrentSpreadDeg() const
{
	if (!Data)
	{
		return 0.f;
	}
	const IHVAimProvider* Provider = Cast<IHVAimProvider>(Shooter);
	const bool bAiming = Provider && Provider->IsAiming();
	const float Scale = Provider ? Provider->GetSpreadScale() : 1.f;
	return (bAiming ? Data->AimSpreadDeg : Data->HipSpreadDeg) * Scale;
}

void AHVWeaponBase::FireOneShot()
{
	UWorld* World = GetWorld();
	NextFireTime = World->GetTimeSeconds() + Data->FireInterval;

	if (bShotPending)
	{
		// The previous pull is still waiting for its notify (very fast burst): let it out now.
		GetWorldTimerManager().ClearTimer(FireNotifyTimer);
		bShotPending = false;
		ExecuteShot();
		if (State.AmmoInMag <= 0)
		{
			return;
		}
	}
	ACharacter* Char = Cast<ACharacter>(Shooter);
	if (Data->FireMontage && Char)
	{
		// Restart the fire montage; the bullet leaves on its "Fire" notify (HandleMontageNotify).
		// BP equivalent: "Play Anim Montage" -> On Notify Begin (Fire) -> shoot.
		Char->PlayAnimMontage(Data->FireMontage, Data->FireMontagePlayRate);
		bShotPending = true;
		// Safety net: no notify in time = shoot anyway (the user hasn't placed it yet).
		GetWorldTimerManager().SetTimer(FireNotifyTimer, this, &AHVWeaponBase::FireNotifyTimedOut, FMath::Max(0.01f, Data->FireNotifyTimeout), false);
		return;
	}
	ExecuteShot();
}

void AHVWeaponBase::FireNotifyTimedOut()
{
	if (!bShotPending)
	{
		return;
	}
	if (!bWarnedNoFireNotify && Data)
	{
		bWarnedNoFireNotify = true;
		UE_LOG(LogTemp, Warning, TEXT("HVWeapon %s: no '%s' notify in %s within %.2f s - shooting on a timer. Add a Play Montage Notify named '%s'."),
			*GetName(), *Data->FireNotifyName.ToString(), *GetNameSafe(Data->FireMontage), Data->FireNotifyTimeout, *Data->FireNotifyName.ToString());
	}
	bShotPending = false;
	ExecuteShot();
}

void AHVWeaponBase::ExecuteShot()
{
	if (!bEquipped || !Data || State.AmmoInMag <= 0)
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (!bDevInfiniteAmmo)
	{
		State.AmmoInMag = FMath::Max(0, State.AmmoInMag - 1);
	}

	const FTransform Muzzle = GetMuzzleTransform();
	const FVector MuzzleLoc = Muzzle.GetLocation();
	const FVector MuzzleForward = Muzzle.GetRotation().GetForwardVector();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVGunShot), false, this); // ignores the gun
	if (Shooter)
	{
		Params.AddIgnoredActor(Shooter); // ... and the shooter
	}
	Params.bReturnPhysicalMaterial = true;

	// Step 1 (camera shooters): which point is under the white dot? Step 2: shoot from the muzzle to that point.
	// Spread is applied ONCE, to the step-1 ray (around the dot, as the player sees it). Step 2 has no extra spread:
	// it only checks that nothing (cover right in front of the gun) is in the way. BP equivalent: two "Line Trace By Channel".
	const float Spread = bDevNoSpread ? 0.f : GetCurrentSpreadDeg();
	FVector AimPoint = MuzzleLoc + MuzzleForward * Data->Range;
	FVector AimOrigin, AimDir;
	FVector CamTraceStart = MuzzleLoc;
	bool bCamera = false;
	bool bAimHit = false;
	if (ResolveAim(AimOrigin, AimDir, bCamera))
	{
		if (Spread > 0.f)
		{
			AimDir = FMath::VRandCone(AimDir, FMath::DegreesToRadians(Spread)); // BP: "Random Unit Vector in Cone in Degrees"
		}
		if (bCamera)
		{
			// Start the camera ray at the shooter's depth, so the camera boom / things behind the player can't block it.
			// Moving the start ALONG the ray keeps it exactly on the screen centre.
			const float Ahead = FVector::DotProduct(MuzzleLoc - AimOrigin, AimDir);
			if (Ahead > 0.f)
			{
				AimOrigin += AimDir * Ahead;
			}
			CamTraceStart = AimOrigin;
			const FVector Far = AimOrigin + AimDir * Data->Range;
			FHitResult AimHit;
			bAimHit = World->LineTraceSingleByChannel(AimHit, AimOrigin, Far, Data->TraceChannel, Params);
			AimPoint = bAimHit ? AimHit.ImpactPoint : Far;
		}
		else
		{
			AimPoint = AimOrigin + AimDir * Data->Range; // NPCs: their aim already includes their own spread
		}
	}

	FVector ShotDir = (AimPoint - MuzzleLoc).GetSafeNormal();
	if (ShotDir.IsNearlyZero())
	{
		ShotDir = MuzzleForward;
	}
	// Go a little past the aim point so a surface exactly AT the aim point is still hit (float precision).
	const FVector End = bAimHit ? AimPoint + ShotDir * 10.f : MuzzleLoc + ShotDir * Data->Range;
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, MuzzleLoc, End, Data->TraceChannel, Params);

	// Engine debug drawing is skipped on phones: turning "Draw shot traces" on crashed the Android build in a test (no
	// crash log was captured, so this is a precaution). It still works on PC.
#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS
	if (bDevDrawTraces)
	{
		// Blue = camera ray through the dot (step 1), cyan point = aim point. Red/green = muzzle ray (step 2).
		// Yellow point + orange stick = the real impact and its surface normal (where sparks spawn).
		if (bCamera)
		{
			DrawDebugLine(World, CamTraceStart, AimPoint, FColor::Blue, false, 2.f, 0, 0.5f);
			DrawDebugPoint(World, AimPoint, 10.f, FColor::Cyan, false, 2.f);
		}
		DrawDebugLine(World, MuzzleLoc, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Red : FColor::Green, false, 2.f, 0, 1.f);
		if (bHit)
		{
			DrawDebugPoint(World, Hit.ImpactPoint, 8.f, FColor::Yellow, false, 2.f);
			DrawDebugLine(World, Hit.ImpactPoint, Hit.ImpactPoint + Hit.ImpactNormal * 20.f, FColor::Orange, false, 2.f, 0, 1.f);
		}
	}
#endif

	// Muzzle flash budget, then the Blueprint events (all particles live in the BP).
	const bool bAllowFlash = ConsumeBudget(GFlashSlots, Now, Data->MuzzleFlashLifetime, Data->MaxActiveMuzzleFlashes);
	PlaySoundSoft(Data->FireSound, MuzzleLoc);
	OnFired(Muzzle, bAllowFlash);
	if (bAllowFlash && MuzzleFlashComp)
	{
		MuzzleFlashComp->SetRelativeLocation(Data->MuzzleLocalOffset);
		MuzzleFlashComp->SetRelativeRotation(Data->MuzzleLocalRotation);
		MuzzleFlashComp->ActivateSystem(true); // true = reset, so rapid auto-fire restarts the same flash
	}
	OnFiredDelegate.Broadcast(this, Muzzle);
	SpawnTracer(MuzzleLoc, bHit ? Hit.ImpactPoint : End);
	if (UHVCoverSubsystem* CoverSystem = World->GetSubsystem<UHVCoverSubsystem>())
	{
		CoverSystem->ReportShot(Shooter, MuzzleLoc, bHit ? Hit.ImpactPoint : End); // close shots suppress enemies in cover
	}

	bool bHeadshot = false;
	bool bHitCharacter = false;
	if (bHit)
	{
		if (AActor* Victim = Hit.GetActor())
		{
			// Headshot = the bone the trace hit is in HeadBones. BP equivalent: "Break Hit Result" -> Bone Name -> Array Contains.
			bHeadshot = Data->HeadBones.Contains(Hit.BoneName);
			// OutgoingDamageScale: the shooter's own multiplier (gang followers deal half). BP: Multiply before Apply Point Damage.
				const AHVCharacterBase* ShooterChar = Cast<AHVCharacterBase>(Shooter);
				const float Dmg = Data->Damage * (bHeadshot ? Data->HeadshotMultiplier : 1.f) * (ShooterChar ? ShooterChar->OutgoingDamageScale : 1.f);
			AController* InstigatorController = Shooter ? Shooter->GetInstigatorController() : nullptr;
			AHVCharacterBase* VictimChar = Cast<AHVCharacterBase>(Victim);
			bHitCharacter = VictimChar != nullptr;
			const bool bWasAlive = VictimChar && !VictimChar->IsDead();
			// Causer = the shooter CHARACTER (not this actor) so UHVHealthComponent's no-friendly-fire team check works.
			UGameplayStatics::ApplyPointDamage(Victim, Dmg, ShotDir, Hit, InstigatorController, Shooter ? Shooter.Get() : this, UDamageType::StaticClass());
			if (bWasAlive && VictimChar->IsDead() && Data->DeathImpulse > 0.f)
			{
				// This bullet killed it: the ragdoll started inside ApplyPointDamage, so push the hit bone now.
				VictimChar->AddRagdollImpulse(ShotDir * Data->DeathImpulse, Hit.BoneName, true);
			}
			else if (bWasAlive && !VictimChar->IsDead() && VictimChar->HitReactComponent)
			{
				// Still alive: the hit body part flinches (head, chest, an arm) along the bullet. No montage needed.
				VictimChar->HitReactComponent->Flinch(Hit.BoneName, Hit.ImpactPoint, ShotDir, false);
			}
		}
		const bool bAllowImpact = ConsumeBudget(GImpactSlots, Now, 0.5, Data->MaxImpactFXPerWindow);
		if (bAllowImpact)
		{
			SpawnImpactFX(Hit, bHitCharacter);
		}
		OnHit(Hit, bHeadshot, bAllowImpact);
		OnHitDelegate.Broadcast(Hit, bHeadshot, bAllowImpact);
	}

	ApplyRecoil();
	BroadcastAmmo();

	if (State.AmmoInMag <= 0 && Data->bAutoReload && State.AmmoReserve > 0)
	{
		GetWorldTimerManager().SetTimer(AutoReloadTimer, this, &AHVWeaponBase::Reload, FMath::Max(0.01f, Data->AutoReloadDelay), false);
	}
}

void AHVWeaponBase::SpawnTracer(const FVector& MuzzleLoc, const FVector& EndLoc) const
{
	if (!Data || !Data->TracerCascade || !bDevImpactFX || FMath::FRand() > Data->TracerChance)
	{
		return;
	}
	const FVector Dir = (EndLoc - MuzzleLoc).GetSafeNormal();
	const float Dist = FVector::Dist(MuzzleLoc, EndLoc);
	if (Dist < FMath::Max(Data->TracerMinDistance, Data->TracerStartOffset + 1.f))
	{
		return; // target right in front of the gun: a streak would only flash inside the muzzle
	}
	if (UHVTracerSubsystem* Tracers = GetWorld()->GetSubsystem<UHVTracerSubsystem>())
	{
		Tracers->SpawnTracer(Data->TracerCascade, MuzzleLoc + Dir * Data->TracerStartOffset, EndLoc, Data->TracerSpeed,
			Data->TracerScale, Data->TracerRotationOffset, Data->MaxActiveTracers);
	}
}

void AHVWeaponBase::SpawnImpactFX(const FHitResult& Hit, bool bCharacter) const
{
	if (!Data || !bDevImpactFX)
	{
		return;
	}
	UWorld* World = GetWorld();
	// Character hit uses the character FX if any is set, else the world one. Niagara wins over Cascade.
	const bool bCharFX = bCharacter && (Data->ImpactFXCharacterNiagara || Data->ImpactFXCharacterCascade);
	UNiagaraSystem* Niagara = bCharFX ? Data->ImpactFXCharacterNiagara.Get() : Data->ImpactFXNiagara.Get();
	UParticleSystem* Cascade = bCharFX ? Data->ImpactFXCharacterCascade.Get() : Data->ImpactFXCascade.Get();
	if (!Niagara && !Cascade)
	{
		return;
	}

	// Distance cull from the local player's camera. BP equivalent: "Get Player Camera Manager" -> "Get Camera Location" -> Distance.
	if (Data->ImpactFXMaxDistance > 0.f)
	{
		const APlayerController* PC = World->GetFirstPlayerController();
		if (PC && PC->PlayerCameraManager
			&& FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), Hit.ImpactPoint) > FMath::Square(Data->ImpactFXMaxDistance))
		{
			return;
		}
	}

	// X axis out of the surface, then the designer's offset. BP equivalent: "Make Rot from X" (Impact Normal).
	const FRotator Rot = (FRotationMatrix::MakeFromX(Hit.ImpactNormal).Rotator().Quaternion() * Data->ImpactFXRotationOffset.Quaternion()).Rotator();
	const FVector Loc = Hit.ImpactPoint + Hit.ImpactNormal * 1.f; // 1 cm off the wall so sprites don't clip into it

	// AutoRelease = the engine's component pool: the component goes back to the pool when the burst ends, so steady
	// fire reuses the same few components instead of allocating one per shot. BP equivalent: "Spawn System at
	// Location" / "Spawn Emitter at Location" with Pooling Method = Auto Release.
	if (Niagara)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Niagara, Loc, Rot, Data->ImpactFXScale, true, true, ENCPoolMethod::AutoRelease);
	}
	else
	{
		UGameplayStatics::SpawnEmitterAtLocation(World, Cascade, FTransform(Rot, Loc, Data->ImpactFXScale), true, EPSCPoolMethod::AutoRelease);
	}
}

void AHVWeaponBase::ApplyRecoil() const
{
	const APawn* Pawn = Cast<APawn>(Shooter);
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	// Direct control-rotation kick: no input-sign or sensitivity-scale surprises. Pitch + = up.
	FRotator Rot = PC->GetControlRotation();
	Rot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch) + Data->RecoilPitch, -80.f, 80.f);
	Rot.Yaw += FMath::FRandRange(-Data->RecoilYaw, Data->RecoilYaw);
	PC->SetControlRotation(Rot);
	if (Data->FireCameraShake)
	{
		PC->ClientStartCameraShake(Data->FireCameraShake, Data->FireShakeScale);
	}
}

// ---------------------------------------------------------------- reload

void AHVWeaponBase::Reload()
{
	if (!bEquipped || !Data || bReloading || State.AmmoInMag >= Data->MagazineSize || State.AmmoReserve <= 0)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(LoopTimer);
	GetWorldTimerManager().ClearTimer(BurstTimer);
	GetWorldTimerManager().ClearTimer(AutoReloadTimer);
	GetWorldTimerManager().ClearTimer(FireNotifyTimer);
	bShotPending = false;
	BurstRemaining = 0;
	bReloading = true;
	bRefilledThisReload = false;

	if (ACharacter* Char = Cast<ACharacter>(Shooter))
	{
		if (Data->ReloadMontage)
		{
			const float Rate = Data->ReloadMontage->GetPlayLength() / FMath::Max(0.1f, Data->ReloadTime); // montage length = ReloadTime
			Char->PlayAnimMontage(Data->ReloadMontage, Rate);
			ActiveReloadMontage = Data->ReloadMontage;
		}
	}
	PlaySoundSoft(Data->ReloadSound, GetMuzzleTransform().GetLocation());
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &AHVWeaponBase::FinishReload, Data->ReloadTime, false);
	OnReloadStart(Data->ReloadTime);
	OnReloadStartDelegate.Broadcast(Data->ReloadTime);
}

void AHVWeaponBase::RefillMag()
{
	if (bRefilledThisReload || !Data)
	{
		return;
	}
	bRefilledThisReload = true;
	const int32 Take = FMath::Min(Data->MagazineSize - State.AmmoInMag, State.AmmoReserve);
	State.AmmoInMag += Take;
	State.AmmoReserve -= Take;
	BroadcastAmmo();
}

void AHVWeaponBase::FinishReload()
{
	if (!bRefilledThisReload)
	{
		if (Data && Data->ReloadMontage && !bWarnedNoRefillNotify)
		{
			bWarnedNoRefillNotify = true;
			UE_LOG(LogTemp, Warning, TEXT("HVWeapon %s: no '%s' notify in %s - ammo refilled at the end of ReloadTime."),
				*GetName(), *Data->ReloadRefillNotifyName.ToString(), *GetNameSafe(Data->ReloadMontage));
		}
		RefillMag();
	}
	bReloading = false;
	ActiveReloadMontage = nullptr;
	OnReloadEnd();
	OnReloadEndDelegate.Broadcast();
	BroadcastAmmo();
}

void AHVWeaponBase::CancelReload()
{
	if (!bReloading)
	{
		return;
	}
	bReloading = false;
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	if (ActiveReloadMontage)
	{
		if (ACharacter* Char = Cast<ACharacter>(Shooter))
		{
			Char->StopAnimMontage(ActiveReloadMontage);
		}
		ActiveReloadMontage = nullptr;
	}
	OnReloadEndDelegate.Broadcast(); // lets the HUD drop its "reloading" state
}

// ---------------------------------------------------------------- modes / ammo

void AHVWeaponBase::SetFireMode(EHVFireMode NewMode)
{
	if (!Data || !Data->IsModeAllowed(NewMode) || NewMode == State.FireMode)
	{
		return;
	}
	StopFire();
	State.FireMode = NewMode;
	OnFireModeChanged(NewMode);
	OnFireModeChangedDelegate.Broadcast(NewMode);
}

void AHVWeaponBase::ToggleFireMode()
{
	if (!Data)
	{
		return;
	}
	// Cycle Single -> Auto -> Burst, skipping modes this gun does not allow.
	for (int32 Step = 1; Step <= 3; ++Step)
	{
		const EHVFireMode Candidate = static_cast<EHVFireMode>((static_cast<int32>(State.FireMode) + Step) % 3);
		if (Data->IsModeAllowed(Candidate))
		{
			SetFireMode(Candidate);
			return;
		}
	}
}

int32 AHVWeaponBase::AddReserveAmmo(int32 Rounds)
{
	if (!Data || Rounds <= 0)
	{
		return 0;
	}
	const int32 Before = State.AmmoReserve;
	State.AmmoReserve = FMath::Min(Data->MaxReserve, State.AmmoReserve + Rounds);
	BroadcastAmmo();
	if (State.AmmoInMag <= 0 && Data->bAutoReload)
	{
		Reload(); // empty gun just got ammo
	}
	return State.AmmoReserve - Before;
}

void AHVWeaponBase::BroadcastAmmo()
{
	OnAmmoChanged(State.AmmoInMag, State.AmmoReserve);
	OnAmmoChangedDelegate.Broadcast(State.AmmoInMag, State.AmmoReserve);
}

FTransform AHVWeaponBase::GetMuzzleTransform() const
{
	if (Mesh && Data && !Data->MuzzleSocket.IsNone() && Mesh->DoesSocketExist(Data->MuzzleSocket))
	{
		return Mesh->GetSocketTransform(Data->MuzzleSocket);
	}
	if (Mesh && Data)
	{
		// No socket on the mesh (M9): use the data asset's local offset. BP equivalent: "Transform Location/Rotation".
		const FTransform Local(Data->MuzzleLocalRotation, Data->MuzzleLocalOffset);
		return Local * Mesh->GetComponentTransform();
	}
	return GetActorTransform();
}

void AHVWeaponBase::PlaySoundSoft(const TSoftObjectPtr<USoundBase>& Sound, const FVector& Location) const
{
	if (Sound.IsNull())
	{
		return;
	}
	// LoadSynchronous is a one-time hitch on the first shot; the asset is tiny. BP equivalent: "Play Sound at Location".
	if (USoundBase* Loaded = Sound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Loaded, Location);
	}
}
