#include "Core/HVCharacterBase.h"

#include "Combat/HVCombatComponent.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVHitReactComponent.h"
#include "Combat/HVWeaponTypes.h" // HVCollision::Weapon
#include "Cover/HVCoverUserComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"

namespace
{
	// ALS mannequin pelvis bone (ALS's own NAME_Pelvis is private to ALSBaseCharacter.cpp).
	const FName HVPelvisBone(TEXT("pelvis"));
}

AHVCharacterBase::AHVCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// BP equivalent: "Add Component" in the Components panel. Names kept from the pre-refactor classes.
	HealthComponent = CreateDefaultSubobject<UHVHealthComponent>(TEXT("HealthComponent"));
	CombatComponent = CreateDefaultSubobject<UHVCombatComponent>(TEXT("CombatComponent"));
	HitReactComponent = CreateDefaultSubobject<UHVHitReactComponent>(TEXT("HitReactComponent"));
	CoverComponent = CreateDefaultSubobject<UHVCoverUserComponent>(TEXT("CoverComponent"));
	StimuliSource = CreateDefaultSubobject<UAIPerceptionStimuliSourceComponent>(TEXT("StimuliSource"));

	// Default shirt slots on the ALS mannequin (verified from AnimMan's material slot names).
	ShirtMaterialSlots = { TEXT("Torso_MAT"), TEXT("Shoulder_L_MAT"), TEXT("Shoulder_R_MAT"), TEXT("UpperArm_L_MAT"), TEXT("UpperArm_R_MAT") };
}

void AHVCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	// Register for AI sight. BP equivalent: Stimuli Source "Register for Sense".
	StimuliSource->RegisterForSense(UAISense_Sight::StaticClass());
	StimuliSource->RegisterWithPerceptionSystem();

	// BP equivalent: "Bind Event to On Died".
	HealthComponent->OnDied.AddDynamic(this, &AHVCharacterBase::HandleDied);
	HealthComponent->OnHealthChanged.AddDynamic(this, &AHVCharacterBase::HandleDamageTaken);

	ApplyWeaponCollision();
}

void AHVCharacterBase::HandleDamageTaken(float NewHealth, float Delta, AActor* DamageCauser)
{
	// Only real damage to a living character (heals / regen have Delta >= 0; the killing blow goes to HandleDeath).
	if (Delta < 0.f && !IsDead())
	{
		HandleDamaged(DamageCauser, -Delta);
	}
}

bool AHVCharacterBase::GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const
{
	// BP equivalent: "Get Pawn View Location" + "Get Base Aim Rotation" -> Get Forward Vector.
	OutOrigin = GetPawnViewLocation();
	OutDirection = GetBaseAimRotation().Vector();
	bOutOriginIsCamera = false;
	return true;
}

void AHVCharacterBase::ApplyWeaponCollision()
{
	// Runtime, not only in the constructor: BP_NPC / BP_HVPlayer are copies of ALS Blueprints that store their own
	// collision settings. BP equivalent: "Set Collision Response to Channel" on the Capsule and the Mesh.
	GetCapsuleComponent()->SetCollisionResponseToChannel(HVCollision::Weapon, ECR_Ignore); // the capsule is a fat cylinder: no bone info
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // traces need the physics-asset bodies
	}
	MeshComp->SetCollisionResponseToChannel(HVCollision::Weapon, ECR_Block); // Hit.BoneName -> headshots
}

void AHVCharacterBase::AddRagdollImpulse(FVector Impulse, FName BoneName, bool bVelChange)
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp || !MeshComp->IsSimulatingPhysics(BoneName.IsNone() ? HVPelvisBone : BoneName))
	{
		return; // not ragdolling (yet): an impulse on a kinematic body does nothing
	}
	MeshComp->AddImpulse(Impulse, BoneName.IsNone() ? HVPelvisBone : BoneName, bVelChange);
}

void AHVCharacterBase::CheckRagdollRest()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp || IsPlayerControlled())
	{
		return;
	}
	// Settled = the pelvis barely moves. BP equivalent: "Get Physics Linear Velocity" (Bone pelvis) -> Vector Length.
	const float PelvisSpeed = MeshComp->GetPhysicsLinearVelocity(HVPelvisBone).Size();
	const bool bTimeUp = RagdollMaxSimSeconds > 0.f && GetWorld()->GetTimeSeconds() - DeathTime >= RagdollMaxSimSeconds;
	if (PelvisSpeed <= RagdollRestSpeed || bTimeUp)
	{
		FreezeRagdoll();
		return;
	}
	GetWorldTimerManager().SetTimer(RagdollRestTimer, this, &AHVCharacterBase::CheckRagdollRest, 1.f, false);
}

void AHVCharacterBase::FreezeRagdoll()
{
	// The body keeps its last pose: physics asleep, no animation update, no ALS ragdoll tick (RagdollUpdate).
	// BP equivalent: "Put All Rigid Bodies to Sleep" + "Set Component Tick Enabled" (false) + "Set Actor Tick Enabled" (false).
	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->PutAllRigidBodiesToSleep();
	MeshComp->SetComponentTickEnabled(false);
	SetActorTickEnabled(false);
}

void AHVCharacterBase::CreateShirtMaterials()
{
	ShirtMaterials.Reset();
	for (const FName& Slot : ShirtMaterialSlots)
	{
		const int32 Index = GetMesh()->GetMaterialIndex(Slot);
		if (Index != INDEX_NONE)
		{
			ShirtMaterials.Add(GetMesh()->CreateAndSetMaterialInstanceDynamic(Index)); // BP: "Create Dynamic Material Instance"
		}
	}
}

void AHVCharacterBase::SetShirtTint(const FLinearColor& Color)
{
	for (UMaterialInstanceDynamic* Material : ShirtMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(ShirtColorParameter, Color);
		}
	}
}

ETeamAttitude::Type AHVCharacterBase::GetTeamAttitudeTowards(const AActor& Other) const
{
	const IGenericTeamAgentInterface* OtherAgent = Cast<const IGenericTeamAgentInterface>(&Other);
	if (!OtherAgent)
	{
		return ETeamAttitude::Neutral;
	}
	const uint8 Theirs = OtherAgent->GetGenericTeamId().GetId();
	const uint8 Mine = static_cast<uint8>(Team);
	const uint8 Gang = static_cast<uint8>(EHVTeam::Gang);
	const uint8 Police = static_cast<uint8>(EHVTeam::Police);
	if ((Mine == Gang && Theirs == Police) || (Mine == Police && Theirs == Gang))
	{
		return ETeamAttitude::Hostile;
	}
	return Mine == Theirs ? ETeamAttitude::Friendly : ETeamAttitude::Neutral;
}

void AHVCharacterBase::HandleDied(AActor* Victim, AActor* Killer)
{
	HandleDeath(Killer);
}

bool AHVCharacterBase::IsDead() const
{
	return HealthComponent && HealthComponent->IsDead();
}

bool AHVCharacterBase::IsDowned() const
{
	return HealthComponent && HealthComponent->IsDowned();
}

void AHVCharacterBase::HandleDeath(AActor* Killer)
{
	// BP equivalent: Event "On Died" -> Cancel Attack -> Unregister Stimuli -> (Ragdoll) -> Set Life Span.
	CombatComponent->CancelAttack();
	// A flinch in progress hands its bodies to the ragdoll instead of switching them back to animation.
	HitReactComponent->StopFlinch(true);
	CoverComponent->LeaveCover(); // free the cover point for someone else

	// Dead bodies are not targets: leave the AI sight system so nobody keeps "seeing" a corpse.
	if (StimuliSource)
	{
		StimuliSource->UnregisterFromPerceptionSystem();
	}

	// NPCs: stop whatever the AI was doing. The AI controller is KEPT until the ragdoll freezes (FreezeRagdoll in
	// AHVNPCCharacter drops it): ALS's RagdollUpdate only moves the actor along with the body while the pawn is
	// "locally controlled", i.e. has a controller. Detaching here left the capsule behind, so bounds/culling were wrong.
	if (AController* Ctrl = GetController())
	{
		if (!Ctrl->IsPlayerController())
		{
			Ctrl->StopMovement();
		}
	}

	DeathTime = GetWorld()->GetTimeSeconds();
	if (bRagdollOnDeath)
	{
		RagdollStart(); // ALS ragdoll (verified in ALSBaseCharacter.h): capsule off, bodies below pelvis simulate
		if (RagdollFreezeCheckDelay > 0.f && !IsPlayerControlled())
		{
			GetWorldTimerManager().SetTimer(RagdollRestTimer, this, &AHVCharacterBase::CheckRagdollRest, RagdollFreezeCheckDelay, false);
		}
	}

	if (bCorpseIgnoresBullets)
	{
		// Bullets fly through the corpse to the next enemy (Weapon channel), and sight traces too (Visibility).
		GetMesh()->SetCollisionResponseToChannel(HVCollision::Weapon, ECR_Ignore);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}

	if (CorpseLifeSeconds > 0.f && !IsPlayerControlled())
	{
		SetLifeSpan(CorpseLifeSeconds);
	}

	OnCharacterDied(Killer);
}
