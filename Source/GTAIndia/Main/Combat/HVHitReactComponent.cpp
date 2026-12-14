#include "Combat/HVHitReactComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "TimerManager.h"

int32 UHVHitReactComponent::MaxActiveFlinches = 2;
bool UHVHitReactComponent::bGlobalEnable = true;

namespace
{
	// Every character flinching right now (weak: a destroyed one just drops out).
	TArray<TWeakObjectPtr<UHVHitReactComponent>> GActiveFlinches;

	void PruneActive()
	{
		GActiveFlinches.RemoveAll([](const TWeakObjectPtr<UHVHitReactComponent>& W) { return !W.IsValid() || !W->IsFlinching(); });
	}

	USkeletalMeshComponent* OwnerMesh(const AActor* Owner)
	{
		const ACharacter* Character = Cast<ACharacter>(Owner);
		return Character ? Character->GetMesh() : nullptr;
	}

	constexpr float HVFlinchStep = 1.f / 30.f; // blend update rate (mobile: no per-frame tick)
}

UHVHitReactComponent::UHVHitReactComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // timers only, and only while flinching
}

int32 UHVHitReactComponent::GetActiveCount()
{
	PruneActive();
	return GActiveFlinches.Num();
}

void UHVHitReactComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopFlinch(false);
	Super::EndPlay(EndPlayReason);
}

bool UHVHitReactComponent::IsWorthIt(USkeletalMeshComponent* Mesh) const
{
	// Off-screen or far away: nobody would see it, so it costs nothing. BP equivalent: "Was Recently Rendered".
	if (!Mesh->WasRecentlyRendered(0.2f))
	{
		return false;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Mesh->GetComponentLocation();
	return FVector::DistSquared(Eye, Mesh->GetComponentLocation()) <= FMath::Square(MaxDistance);
}

FName UHVHitReactComponent::PickBone(USkeletalMeshComponent* Mesh, FName HitBone, const FVector& HitLocation) const
{
	// The hit bone itself, or the first flinch bone above it (a hit on the hand flinches the whole arm).
	FName Bone = HitBone;
	while (!Bone.IsNone())
	{
		if (FlinchBones.Contains(Bone))
		{
			return Bone;
		}
		Bone = Mesh->GetParentBone(Bone);
	}
	// Legs / pelvis / no bone (a capsule hit): the flinch bone closest to where the blow landed.
	FName Best = NAME_None;
	float BestDist = BIG_NUMBER;
	for (const FName& Candidate : FlinchBones)
	{
		if (Mesh->GetBoneIndex(Candidate) == INDEX_NONE)
		{
			continue;
		}
		const float D = FVector::DistSquared(Mesh->GetBoneLocation(Candidate), HitLocation);
		if (D < BestDist)
		{
			BestDist = D;
			Best = Candidate;
		}
	}
	return Best;
}

bool UHVHitReactComponent::Flinch(FName HitBone, FVector HitLocation, FVector Direction, bool bMelee)
{
	UWorld* World = GetWorld();
	USkeletalMeshComponent* Mesh = OwnerMesh(GetOwner());
	if (!bEnableFlinch || !bGlobalEnable || !World || !Mesh || !Mesh->GetPhysicsAsset() || FlinchTime <= 0.f)
	{
		return false;
	}
	// Ragdolling (dead, or ALS ragdoll): the bodies already simulate. BP equivalent: "Is Simulating Physics".
	if (Mesh->IsSimulatingPhysics(TEXT("pelvis")) || !IsWorthIt(Mesh))
	{
		return false;
	}
	PruneActive();
	if (!IsFlinching() && GActiveFlinches.Num() >= MaxActiveFlinches)
	{
		return false; // budget full: hit-stop and the shove still sell the hit
	}
	const FName Bone = PickBone(Mesh, HitBone, HitLocation);
	if (Bone.IsNone())
	{
		return false;
	}
	if (IsFlinching())
	{
		Release(); // a new hit restarts on the new bone
	}

	// Bodies only simulate when the mesh collision includes physics (the character mesh is usually query only).
	bRestoreQueryOnly = Mesh->GetCollisionEnabled() == ECollisionEnabled::QueryOnly;
	if (bRestoreQueryOnly)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	Mesh->SetAllBodiesBelowSimulatePhysics(Bone, true, true);
	Mesh->SetAllBodiesBelowPhysicsBlendWeight(Bone, FlinchMaxWeight, false, true);
	const FVector Push = Direction.GetSafeNormal() * (bMelee ? MeleeImpulse : GunImpulse);
	Mesh->AddImpulse(Push, Bone, true); // velocity change: the same push whatever the body mass

	ActiveBone = Bone;
	StartTime = World->GetTimeSeconds();
	GActiveFlinches.AddUnique(this);
	World->GetTimerManager().SetTimer(BlendTimer, this, &UHVHitReactComponent::StepBlend, HVFlinchStep, true);
	return true;
}

void UHVHitReactComponent::StepBlend()
{
	USkeletalMeshComponent* Mesh = OwnerMesh(GetOwner());
	const float T = (GetWorld()->GetTimeSeconds() - StartTime) / FlinchTime;
	if (!Mesh || T >= 1.f)
	{
		StopFlinch(false);
		return;
	}
	// Ease back to the animation: loose at first, then firmer. BP equivalent: a Timeline driving the blend weight.
	const float Weight = FlinchMaxWeight * FMath::Square(1.f - T);
	Mesh->SetAllBodiesBelowPhysicsBlendWeight(ActiveBone, Weight, false, true);
}

void UHVHitReactComponent::Release()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BlendTimer);
	}
	USkeletalMeshComponent* Mesh = OwnerMesh(GetOwner());
	if (Mesh && !ActiveBone.IsNone())
	{
		Mesh->SetAllBodiesBelowSimulatePhysics(ActiveBone, false, true);
		Mesh->SetAllBodiesBelowPhysicsBlendWeight(ActiveBone, 0.f, false, true);
		if (bRestoreQueryOnly)
		{
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
	}
	ActiveBone = NAME_None;
	bRestoreQueryOnly = false;
}

void UHVHitReactComponent::StopFlinch(bool bForRagdoll)
{
	if (!IsFlinching())
	{
		return;
	}
	if (bForRagdoll)
	{
		// Death: the ragdoll takes these bodies over. Leave them simulating at full weight, only stop the blend.
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(BlendTimer);
		}
		if (USkeletalMeshComponent* Mesh = OwnerMesh(GetOwner()))
		{
			Mesh->SetAllBodiesBelowPhysicsBlendWeight(ActiveBone, 1.f, false, true);
		}
		ActiveBone = NAME_None;
		bRestoreQueryOnly = false;
	}
	else
	{
		Release();
	}
	GActiveFlinches.Remove(this);
}
