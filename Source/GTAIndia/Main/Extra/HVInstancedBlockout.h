// A saved batch of instanced boxes for blockout maps (PlayArea). One actor = one mesh + one material + a list of
// transforms; the instances are rebuilt from the saved list whenever the actor is constructed (editor load, PIE, game).
//
// Why this exists: instances added to a Hierarchical Instanced Static Mesh component from an editor script are NOT
// saved with the level, so the transforms live in a normal saved array (Instances) and the component is rebuilt from it.
// BP equivalent: an Actor Blueprint with a HISM component whose Construction Script loops over an array variable and
// calls "Add Instance". Mobile-friendly: one draw batch per cluster of instances, with an end-cull distance.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVInstancedBlockout.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

UCLASS()
class GTAINDIA_API AHVInstancedBlockout : public AActor
{
	GENERATED_BODY()

public:
	AHVInstancedBlockout();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Rebuilds the component from Instances / Mesh / Material (also callable from the editor script). */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Hafta|Blockout")
	void Rebuild();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Blockout")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Batch;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Blockout")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Blockout")
	TObjectPtr<UMaterialInterface> Material;

	/** Instances further than this from the camera are culled (cm). 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Blockout")
	float CullDistance = 14000.f;

	/** World-space transforms (this actor stays at the origin). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, AdvancedDisplay, Category = "Hafta|Blockout")
	TArray<FTransform> Instances;
};
