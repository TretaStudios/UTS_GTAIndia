#include "AI/HVNPCCharacter.h"

#include "AI/HVNPCAIController.h"
#include "Animation/AnimInstance.h"
#include "AIController.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Combat/HVWeaponTypes.h" // HVCollision::Weapon
#include "Combat/HVCombatComponent.h"
#include "Combat/HVHitReactComponent.h"
#include "Cover/HVCoverUserComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Gangwar/HVGangAIController.h"
#include "Gangwar/HVGangTuning.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

AHVNPCCharacter::AHVNPCCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// AI: our NPC controller (self-defense on timers), possessed whether placed in the level or spawned. ALS's own
	// ALSAIController is not used. BP equivalent: Class Defaults > Pawn > AI Controller Class.
	AIControllerClass = AHVNPCAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	Team = EHVTeam::Police;

	// Death (AHVCharacterBase): bodies ragdoll, then disappear so dead NPCs don't eat the 8-character mobile budget.
	bRagdollOnDeath = true;
	CorpseLifeSeconds = 12.f;

	ApplyMobileOptimizations(); // C++ defaults; re-applied in BeginPlay because BP_NPC stores ALS's own values
}

void AHVNPCCharacter::ApplyMobileOptimizations()
{
	// BP equivalent: Mesh component > Optimization section of the Details panel.
	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->bEnableUpdateRateOptimizations = true;        // URO: distant NPCs update animation less often
	MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
	MeshComp->bComponentUseFixedSkelBounds = true;          // skip per-frame bounds recalculation
	MeshComp->SetGenerateOverlapEvents(false);
	GetCapsuleComponent()->SetGenerateOverlapEvents(false); // melee uses overlap *queries*, not events
	MeshComp->SetCastShadow(bCastShadow);
}

void AHVNPCCharacter::Tick(float DeltaTime)
{
	// Skip AALSCharacter::Tick on purpose: it only adds a per-frame Blueprint call (UpdateHeldObjectAnimations)
	// that NPCs don't need. Call the ALS base character logic directly. BP equivalent: not calling "Parent: Tick".
	AALSBaseCharacter::Tick(DeltaTime);
}

void AHVNPCCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(SignificanceTimer);
	GetWorldTimerManager().ClearTimer(DownHideTimer);
	if (Gun)
	{
		Gun->Destroy(); // an attached actor is not destroyed with its parent
		Gun = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AHVNPCCharacter::HandleDamaged(AActor* Attacker, float Damage)
{
	// "Who hit me" -> the AI decides (civilian: fight or run; cop: officer attacked). BP equivalent: Event Any Damage.
	if (AHVNPCAIController* AI = Cast<AHVNPCAIController>(GetController()))
	{
		AI->HandlePawnDamaged(Attacker, Damage);
	}
}

void AHVNPCCharacter::HandlePlayerTeamHit(AActor* Player, float Damage)
{
	// A5: complain / count / (maybe) grudge or Bhai war. The health component broadcasts BEFORE it checks
	// bPlayerFriendlyFire, so refreshing it here decides whether THIS hit does damage.
	AHVGangAIController::HandleFriendlyFire(this, Player);
	RefreshPlayerFriendlyFire(Player);
}

void AHVNPCCharacter::ResetFriendlyFireState()
{
	LastFriendlyFireBarkTime = -1000.f;
	FriendlyFireHitTimes.Reset();
	RefreshPlayerFriendlyFire(nullptr);
}

void AHVNPCCharacter::RefreshPlayerFriendlyFire(const AActor* Player)
{
	if (GangRole == EHVGangRole::None || !HealthComponent)
	{
		return;
	}
	const UHVGangTuning* T = UHVGangTuning::Get(GetWorld());
	const bool bBase = T->bFriendlyFireDamage && (GangRole != EHVGangRole::Boss || !T->bBossInvulnerable);
	HealthComponent->bPlayerFriendlyFire = bBase || (Player && IsHuntingActor(Player));
}

bool AHVNPCCharacter::IsHuntingActor(const AActor* Victim) const
{
	const AHVGangAIController* Gang = Cast<AHVGangAIController>(GetController());
	return Gang && Victim && Gang->IsHuntingActor(Victim);
}

// ---------------------------------------------------------------- downed

void AHVNPCCharacter::HandleDownedEvent(AActor* Victim, AActor* Causer)
{
	EnterDowned();
}

void AHVNPCCharacter::HandleRevivedEvent(AActor* Victim)
{
	ExitDowned();
}

void AHVNPCCharacter::EnterDowned()
{
	if (bInDownedPose || IsDead())
	{
		return;
	}
	bInDownedPose = true;

	const bool bRagdollStyle = UHVGangTuning::Get(GetWorld())->DownStyle == EHVGangDownStyle::Respawn;

	HolsterGun(); // sets the melee (Default) pose; the Injured overlay below replaces it
	CombatComponent->CancelAttack();
	HitReactComponent->StopFlinch(bRagdollStyle); // ragdoll: the flinch hands its bodies to the ragdoll
	CoverComponent->LeaveCover(); // free the cover point and the peek token for someone else
	if (AController* Ctrl = GetController())
	{
		Ctrl->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();

	// Bullets and sight traces pass through (like a corpse), so cops stop shooting at him. Remember the old responses.
	USkeletalMeshComponent* MeshComp = GetMesh();
	SavedMeshWeapon = MeshComp->GetCollisionResponseToChannel(HVCollision::Weapon);
	SavedMeshVisibility = MeshComp->GetCollisionResponseToChannel(ECC_Visibility);
	SavedCapsuleVisibility = GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Visibility);

	if (bRagdollStyle)
	{
		// Falls like a kill but is NOT dead: no OnDied, no police NotifyKill, no lifespan, the controller stays.
		// Remember where the mesh sits on the capsule: RespawnAt puts it back exactly there (no get-up montage).
		SavedMeshRelLoc = MeshComp->GetRelativeLocation();
		SavedMeshRelRot = MeshComp->GetRelativeRotation();
		bDownedRagdoll = true;
		GetWorldTimerManager().ClearTimer(SignificanceTimer);
		bThrottleByDistance = false;
		ApplyTickInterval(0.f); // ragdolls update every frame (same reason as HandleDeath)
		MeshComp->bComponentUseFixedSkelBounds = false;
		MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		RagdollStart(); // ALS ragdoll: capsule off, bodies below the pelvis simulate. BP equivalent: Ragdoll Start.
		const float HideDelay = UHVGangTuning::Get(GetWorld())->DownHideDelay;
		GetWorldTimerManager().SetTimer(DownHideTimer, this, &AHVNPCCharacter::HideDownedBody, FMath::Max(0.05f, HideDelay), false);
	}
	else
	{
		// Crouch (same as the civilian cower). BP equivalent: Set Desired Stance + Crouch.
		GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
		SetDesiredStance(EALSStance::Crouching);
		Crouch();
		if (bDownedUseInjuredOverlay)
		{
			SetOverlayState(EALSOverlayState::Injured, true);
			ClearHeldObject();
		}
	}
	MeshComp->SetCollisionResponseToChannel(HVCollision::Weapon, ECR_Ignore);
	MeshComp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	if (StimuliSource)
	{
		StimuliSource->UnregisterFromPerceptionSystem(); // nobody "sees" him while he is down
	}
}

void AHVNPCCharacter::ExitDowned()
{
	if (!bInDownedPose)
	{
		return;
	}
	bInDownedPose = false;

	// Revived without a respawn point (checkpoint ResetHealth): put the body back where it lies.
	if (bDownedRagdoll)
	{
		RespawnAt(GetActorLocation(), GetActorRotation());
	}

	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->SetCollisionResponseToChannel(HVCollision::Weapon, SavedMeshWeapon);
	MeshComp->SetCollisionResponseToChannel(ECC_Visibility, SavedMeshVisibility);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, SavedCapsuleVisibility);
	if (StimuliSource)
	{
		StimuliSource->RegisterWithPerceptionSystem();
	}

	SetDesiredStance(EALSStance::Standing);
	UnCrouch();
	ApplyCombatStyle(); // back to the Default / pistol overlay
	DrawGun();          // gun back in hand (no-op without GunData)
}

void AHVNPCCharacter::HideDownedBody()
{
	// The corpse-like body disappears: hidden, no collision, physics asleep, no ticking. It returns in RespawnAt.
	if (!bDownedRagdoll)
	{
		return;
	}
	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->PutAllRigidBodiesToSleep();
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetComponentTickEnabled(false);
	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);
}

void AHVNPCCharacter::StartSignificanceTimer()
{
	GetWorldTimerManager().SetTimer(SignificanceTimer, this, &AHVNPCCharacter::UpdateSignificance,
		SignificanceCheckInterval, true, FMath::FRandRange(0.f, SignificanceCheckInterval));
}

void AHVNPCCharacter::RespawnAt(const FVector& Location, const FRotator& Rotation)
{
	if (!bDownedRagdoll)
	{
		TeleportTo(Location, Rotation, false, true);
		return;
	}
	bDownedRagdoll = false;
	GetWorldTimerManager().ClearTimer(DownHideTimer);

	// Wake the actor up (HideDownedBody switched everything off).
	USkeletalMeshComponent* MeshComp = GetMesh();
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
	MeshComp->SetComponentTickEnabled(true);

	// ALS ragdoll end: capsule collision back, mesh physics off, movement mode back. It may start the get-up montage
	// (only when the ragdoll lay on the ground): stop that at once - he just reappears standing.
	MeshComp->SetAllBodiesSimulatePhysics(false);
	RagdollEnd();
	if (UAnimInstance* Anim = MeshComp->GetAnimInstance())
	{
		Anim->Montage_Stop(0.f);
	}

	// The simulated bodies moved the mesh away from the capsule: attach it again at the stored relative transform.
	MeshComp->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	MeshComp->SetRelativeLocationAndRotation(SavedMeshRelLoc, SavedMeshRelRot);

	GetCharacterMovement()->StopMovementImmediately();
	TeleportTo(Location, Rotation, false, true); // BP equivalent: Teleport (no sweep)
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetMovementState(EALSMovementState::Grounded, true);
	SetDesiredStance(EALSStance::Standing);
	if (AController* Ctrl = GetController())
	{
		Ctrl->SetControlRotation(Rotation);
	}

	// Back to the cheap NPC settings (URO, fixed bounds, throttling) the ragdoll switched off.
	ApplyMobileOptimizations();
	bThrottleByDistance = true;
	StartSignificanceTimer();
}

// ---------------------------------------------------------------- gun

bool AHVNPCCharacter::DrawGun()
{
	if (Gun)
	{
		return true;
	}
	UWorld* World = GetWorld();
	if (!GunData || !GunData->WeaponClass || !World || IsDead())
	{
		return false;
	}
	// Same steps as the player's inventory (UHVInventoryComponent::SpawnWeaponActor), without the wheel/HUD parts.
	// BP equivalent: "Spawn Actor from Class" -> "Attach Actor To Component" (hand socket) -> Initialize.
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Gun = World->SpawnActor<AHVWeaponBase>(GunData->WeaponClass, GetActorTransform(), Params);
	if (!Gun)
	{
		return false;
	}
	Gun->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunData->AttachSocket);
	Gun->SetActorRelativeTransform(GunData->AttachOffset);
	Gun->Initialize(GunData, GunData->MakeStartState(), this);
	Gun->LockFireFor(GunData->EquipLockTime);
	SetOverlayState(GunData->OverlayState, true); // the gun asset decides the pose (two-hand pistol, like the player)
	ClearHeldObject(); // ALS's demo prop for that overlay would be a second pistol in the hand
	CombatStyle = EHVNPCCombatStyle::Pistol;
	return true;
}

void AHVNPCCharacter::HolsterGun()
{
	if (!Gun)
	{
		return;
	}
	Gun->Unequip(false);
	Gun->Destroy();
	Gun = nullptr;
	SetCombatStyle(EHVNPCCombatStyle::Melee);
	ClearHeldObject();
	if (GetRotationMode() == EALSRotationMode::Aiming)
	{
		SetDesiredRotationMode(EALSRotationMode::LookingDirection);
		SetRotationMode(EALSRotationMode::LookingDirection); // gun away: no aim pose
	}
}

bool AHVNPCCharacter::GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const
{
	const AAIController* AI = Cast<AAIController>(GetController());
	const AActor* Target = AI ? AI->GetFocusActor() : nullptr;
	if (!Target)
	{
		return Super::GetAimView(OutOrigin, OutDirection, bOutOriginIsCamera);
	}
	// From the eyes to the target's chest. Spread is added by the gun (GetSpreadScale). BP equivalent: Get Unit Direction.
	OutOrigin = GetPawnViewLocation();
	OutDirection = (Target->GetActorLocation() + FVector(0.f, 0.f, AimTargetHeight) - OutOrigin).GetSafeNormal();
	bOutOriginIsCamera = false;
	return !OutDirection.IsNearlyZero();
}

float AHVNPCCharacter::GetSpreadScale() const
{
	const AAIController* AI = Cast<AAIController>(GetController());
	const AActor* Target = AI ? AI->GetFocusActor() : nullptr;
	const float Meters = Target ? FVector::Dist(Target->GetActorLocation(), GetActorLocation()) / 100.f : 0.f;
	return (AimSpreadScale + Meters / 10.f * AimSpreadPer10m) * ExtraSpreadScale;
}

void AHVNPCCharacter::HandleDeath(AActor* Killer)
{
	if (Gun)
	{
		Gun->Unequip(false); // stops firing / reloading at once; the gun stays in the dead hand
	}
	// A kill by the player is a crime of its own (higher level than the punch). BP equivalent: a call on the police manager.
	APawn* KillerPawn = Cast<APawn>(Killer);
	if (KillerPawn && KillerPawn->IsPlayerControlled())
	{
		if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
		{
			Police->NotifyKill(KillerPawn, this);
		}
	}

	// Ragdolls must update EVERY frame: throttled ticks (5-15 Hz) made the fall look choppy/abrupt, and the
	// off-screen / fixed-bounds savings could hide or freeze a body mid-fall. Restored cheapness: FreezeRagdoll.
	// BP equivalent: "Clear Timer" + "Set Actor Tick Interval" (0) + mesh Optimization settings.
	GetWorldTimerManager().ClearTimer(SignificanceTimer);
	bThrottleByDistance = false;
	ApplyTickInterval(0.f);
	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->bComponentUseFixedSkelBounds = false; // bounds follow the flying bodies
	MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Super::HandleDeath(Killer); // ragdoll + impulse window + freeze timer
}

void AHVNPCCharacter::FreezeRagdoll()
{
	Super::FreezeRagdoll();
	// The body is at rest: now let go of the AI controller (destroys it). BP equivalent: "Detach From Controller Pending Destroy".
	DetachFromControllerPendingDestroy();
}

void AHVNPCCharacter::SetThrottleByDistance(bool bEnable)
{
	if (IsDead())
	{
		return; // the dev menu toggles every NPC: a falling corpse keeps its full-rate ticking
	}
	bThrottleByDistance = bEnable;
	if (bEnable)
	{
		UpdateSignificance();
	}
	else
	{
		ApplyTickInterval(0.f); // back to every frame
	}
}

void AHVNPCCharacter::SetCastShadow(bool bEnable)
{
	bCastShadow = bEnable;
	GetMesh()->SetCastShadow(bEnable);
}

void AHVNPCCharacter::ApplyTickInterval(float Interval)
{
	if (FMath::IsNearlyEqual(Interval, CurrentTickInterval))
	{
		return;
	}
	CurrentTickInterval = Interval;
	SetActorTickInterval(Interval);              // ALS character logic (rotation, essential values)
	GetMesh()->SetComponentTickInterval(Interval); // animation update + evaluation
	// CharacterMovement is deliberately NOT throttled: physics/collision stay every frame.
}

void AHVNPCCharacter::UpdateSignificance()
{
	if (!bThrottleByDistance)
	{
		return;
	}
	// BP equivalent: "Get Player Camera Manager" -> "Get Camera Location", "Was Recently Rendered".
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const float Distance = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation());
	float Interval = 0.f;
	if (!GetMesh()->WasRecentlyRendered(0.3f))
	{
		Interval = OffscreenTickInterval;
	}
	else if (Distance > FarDistance)
	{
		Interval = FarTickInterval;
	}
	else if (Distance > NearDistance)
	{
		Interval = MidTickInterval;
	}
	ApplyTickInterval(Interval);
}

void AHVNPCCharacter::BeginPlay()
{
	if (bApplyMobileOptimizations)
	{
		ApplyMobileOptimizations();
	}
	Super::BeginPlay(); // AHVCharacterBase: AI sight registration + death hook

	if (bApplyTeamColor)
	{
		CreateShirtMaterials();
		SetShirtTint(TeamColor);
	}
	ApplyCombatStyle();
	RolledBravery = FMath::Clamp(Bravery + FMath::FRandRange(-BraveryJitter, BraveryJitter), 0.f, 1.f);

	// M5 gaps: downed / revived (only fires when HealthComponent->bCanBeDowned, which the gang controller sets for followers).
	HealthComponent->OnDowned.AddDynamic(this, &AHVNPCCharacter::HandleDownedEvent);
	HealthComponent->OnRevived.AddDynamic(this, &AHVNPCCharacter::HandleRevivedEvent);

	// Step F + A5: the player hitting a gang member is never ignored (he complains / counts). Damage only with
	// DA_GangTuning.bFriendlyFireDamage (Bhai: and not bBossInvulnerable), or while he hunts the player.
	if (GangRole != EHVGangRole::None)
	{
		RefreshPlayerFriendlyFire(nullptr);
		HealthComponent->OnPlayerTeamHit.AddDynamic(this, &AHVNPCCharacter::HandlePlayerTeamHit); // BP: Bind Event
	}

	// Re-check distance/visibility a few times a second (random start so NPCs don't all update on the same frame).
	StartSignificanceTimer();
}

void AHVNPCCharacter::SetCombatStyle(EHVNPCCombatStyle NewStyle)
{
	CombatStyle = NewStyle;
	ApplyCombatStyle();
}

void AHVNPCCharacter::ApplyCombatStyle()
{
	// ALS overlay = upper-body pose set. ALS_CharacterBP's UpdateHeldObject graph (kept in BP_NPC) attaches the
	// matching demo prop; M3's HVWeapon replaces that for real guns.
	switch (CombatStyle)
	{
	case EHVNPCCombatStyle::Pistol:
		SetOverlayState(EALSOverlayState::PistolOneHanded);
		break;
	case EHVNPCCombatStyle::Melee:
	case EHVNPCCombatStyle::Unarmed:
	default:
		SetOverlayState(EALSOverlayState::Default);
		break;
	}
}

void AHVNPCCharacter::SetTeamColor(const FLinearColor& NewColor)
{
	TeamColor = NewColor;
	SetShirtTint(TeamColor);
}
