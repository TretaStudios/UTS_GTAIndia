#include "Extra/HVInstancedBlockout.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

AHVInstancedBlockout::AHVInstancedBlockout()
{
	PrimaryActorTick.bCanEverTick = false;

	Batch = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Batch"));
	SetRootComponent(Batch);
	Batch->SetMobility(EComponentMobility::Static);
	Batch->SetCastShadow(false); // mobile budget: no dynamic shadows from blockout
	Batch->bUseAsOccluder = false;
}

void AHVInstancedBlockout::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AHVInstancedBlockout::Rebuild()
{
	if (!Batch)
	{
		return;
	}
	Batch->ClearInstances();
	if (Mesh)
	{
		Batch->SetStaticMesh(Mesh);
	}
	if (Material)
	{
		Batch->SetMaterial(0, Material);
	}
	Batch->SetCullDistances(0, FMath::RoundToInt(CullDistance));
	if (Instances.Num() > 0)
	{
		// bWorldSpace = false: the actor sits at the origin with no rotation, so local == world.
		Batch->AddInstances(Instances, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
	}
}
