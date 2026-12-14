#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ParticleEditTools.generated.h"

/**
 * Editor-only Cascade (UParticleSystem) tools, called from Python as unreal.ParticleEditTools.*.
 * Python cannot reach a particle system's emitters/modules (they are not editor-visible properties), so this does it.
 *
 * Conventions (same as UBlueprintEditTools):
 * - Every function returns a report; a line starting with "ERROR" means nothing was changed.
 * - Edits mark the asset dirty but do not save. Save with unreal.EditorAssetLibrary.save_asset.
 * - Never run the trim on a Marketplace original: duplicate it first (unreal.EditorAssetLibrary.duplicate_asset).
 */
UCLASS()
class BLUEPRINTTOOLS_API UParticleEditTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** One block per emitter: index, name, GPU/CPU, material, per-LOD bursts + spawn rate, module list. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Particles")
	static FString ReportParticleSystem(const FString& ParticleSystemPath);

	/**
	 * Mobile trim, in place:
	 * - removes every emitter whose name is NOT in KeepEmitters (empty = keep all)
	 * - bStripGPU: GPU sprite emitters become CPU sprites (TypeDataGpu removed)
	 * - bStripLights: removes particle Light modules; bStripCollision: removes Collision / CollisionGPU modules
	 * - clamps every burst Count/CountLow to MaxBurst and every constant/uniform spawn rate to MaxSpawnRate (per LOD)
	 * - FixedBoundsExtent > 0: fixed bounds become a +-extent box (tighter culling)
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Particles")
	static FString TrimParticleSystemForMobile(const FString& ParticleSystemPath, const TArray<FString>& KeepEmitters,
		int32 MaxBurst, float MaxSpawnRate, bool bStripGPU, bool bStripLights, bool bStripCollision, float FixedBoundsExtent);
};
