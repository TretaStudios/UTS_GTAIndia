#include "ParticleEditTools.h"

#include "Distributions/DistributionFloatConstant.h"
#include "Distributions/DistributionFloatUniform.h"
#include "Materials/MaterialInterface.h"
#include "Particles/Collision/ParticleModuleCollisionBase.h"
#include "Particles/Light/ParticleModuleLightBase.h"
#include "Particles/ParticleEmitter.h"
#include "Particles/ParticleLODLevel.h"
#include "Particles/ParticleModuleRequired.h"
#include "Particles/ParticleSystem.h"
#include "Particles/Spawn/ParticleModuleSpawn.h"
#include "Particles/TypeData/ParticleModuleTypeDataGpu.h"

namespace
{
	UParticleSystem* LoadPS(const FString& Path, FString& Out)
	{
		UParticleSystem* PS = LoadObject<UParticleSystem>(nullptr, *Path);
		if (!PS)
		{
			Out = FString::Printf(TEXT("ERROR: no ParticleSystem at %s\n"), *Path);
		}
		return PS;
	}

	FString DescribeRate(const FRawDistributionFloat& Rate)
	{
		if (const UDistributionFloatConstant* C = Cast<UDistributionFloatConstant>(Rate.Distribution))
		{
			return FString::Printf(TEXT("%.1f/s"), C->Constant);
		}
		if (const UDistributionFloatUniform* U = Cast<UDistributionFloatUniform>(Rate.Distribution))
		{
			return FString::Printf(TEXT("%.1f-%.1f/s"), U->Min, U->Max);
		}
		return Rate.Distribution ? Rate.Distribution->GetClass()->GetName() : TEXT("none");
	}

	/** Clamps the spawn rate distribution; returns true if something changed. */
	bool ClampRate(FRawDistributionFloat& Rate, float MaxRate)
	{
		bool bChanged = false;
		if (UDistributionFloatConstant* C = Cast<UDistributionFloatConstant>(Rate.Distribution))
		{
			if (C->Constant > MaxRate) { C->Constant = MaxRate; bChanged = true; }
		}
		else if (UDistributionFloatUniform* U = Cast<UDistributionFloatUniform>(Rate.Distribution))
		{
			if (U->Max > MaxRate) { U->Max = MaxRate; bChanged = true; }
			if (U->Min > MaxRate) { U->Min = MaxRate; bChanged = true; }
		}
		if (bChanged)
		{
			Rate.Distribution->bIsDirty = true;
			Rate.Initialize(); // re-bakes the lookup table the runtime reads
		}
		return bChanged;
	}

	/** Removes module index I from every LOD (Cascade keeps the module lists aligned across LODs). */
	void RemoveModuleAllLODs(UParticleEmitter* Emitter, int32 I)
	{
		for (UParticleLODLevel* LOD : Emitter->LODLevels)
		{
			if (LOD && LOD->Modules.IsValidIndex(I))
			{
				LOD->Modules.RemoveAt(I);
			}
		}
	}
}

FString UParticleEditTools::ReportParticleSystem(const FString& ParticleSystemPath)
{
	FString Out;
	UParticleSystem* PS = LoadPS(ParticleSystemPath, Out);
	if (!PS)
	{
		return Out;
	}
	Out += FString::Printf(TEXT("%s: %d emitters, LOD distances:"), *PS->GetName(), PS->Emitters.Num());
	for (float D : PS->LODDistances) { Out += FString::Printf(TEXT(" %.0f"), D); }
	Out += FString::Printf(TEXT(", fixed bounds %s %s\n"), PS->bUseFixedRelativeBoundingBox ? TEXT("on") : TEXT("off"), *PS->FixedRelativeBoundingBox.ToString());
	for (int32 E = 0; E < PS->Emitters.Num(); ++E)
	{
		UParticleEmitter* Emitter = PS->Emitters[E];
		if (!Emitter)
		{
			continue;
		}
		const UParticleLODLevel* LOD0 = Emitter->LODLevels.Num() ? Emitter->LODLevels[0].Get() : nullptr;
		const bool bGPU = LOD0 && LOD0->TypeDataModule && LOD0->TypeDataModule->IsA<UParticleModuleTypeDataGpu>();
		Out += FString::Printf(TEXT("[%d] \"%s\" %s %s peak=%d material=%s\n"), E, *Emitter->EmitterName.ToString(),
			bGPU ? TEXT("GPU") : TEXT("CPU"), (LOD0 && LOD0->bEnabled) ? TEXT("enabled") : TEXT("DISABLED"),
			Emitter->PeakActiveParticles,
			(LOD0 && LOD0->RequiredModule && LOD0->RequiredModule->Material) ? *LOD0->RequiredModule->Material->GetPathName() : TEXT("none"));
		for (int32 L = 0; L < Emitter->LODLevels.Num(); ++L)
		{
			const UParticleLODLevel* LOD = Emitter->LODLevels[L];
			if (!LOD || !LOD->SpawnModule)
			{
				continue;
			}
			Out += FString::Printf(TEXT("    LOD%d rate %s bursts:"), L, *DescribeRate(LOD->SpawnModule->Rate));
			for (const FParticleBurst& B : LOD->SpawnModule->BurstList) { Out += FString::Printf(TEXT(" %d(low %d)@%.2f"), B.Count, B.CountLow, B.Time); }
			Out += TEXT("\n");
		}
		if (LOD0)
		{
			Out += TEXT("    modules:");
			for (const UParticleModule* M : LOD0->Modules)
			{
				if (M) { Out += TEXT(" ") + M->GetClass()->GetName().Replace(TEXT("ParticleModule"), TEXT("")) + (M->bEnabled ? TEXT("") : TEXT("(off)")); }
			}
			Out += TEXT("\n");
		}
	}
	return Out;
}

FString UParticleEditTools::TrimParticleSystemForMobile(const FString& ParticleSystemPath, const TArray<FString>& KeepEmitters,
	int32 MaxBurst, float MaxSpawnRate, bool bStripGPU, bool bStripLights, bool bStripCollision, float FixedBoundsExtent)
{
	FString Out;
	UParticleSystem* PS = LoadPS(ParticleSystemPath, Out);
	if (!PS)
	{
		return Out;
	}
	if (ParticleSystemPath.Contains(TEXT("/Marketplace/")))
	{
		return TEXT("ERROR: refusing to edit a Marketplace original - duplicate it into /Game/Main first\n");
	}
	if (KeepEmitters.Num())
	{
		int32 Found = 0;
		for (const UParticleEmitter* Emitter : PS->Emitters)
		{
			if (Emitter && KeepEmitters.Contains(Emitter->EmitterName.ToString())) { ++Found; }
		}
		if (Found == 0)
		{
			return TEXT("ERROR: none of KeepEmitters exist in this system (see ReportParticleSystem)\n");
		}
	}

	PS->PreEditChange(nullptr);
	for (int32 E = PS->Emitters.Num() - 1; E >= 0; --E)
	{
		UParticleEmitter* Emitter = PS->Emitters[E];
		if (!Emitter)
		{
			PS->Emitters.RemoveAt(E);
			continue;
		}
		const FString Name = Emitter->EmitterName.ToString();
		if (KeepEmitters.Num() && !KeepEmitters.Contains(Name))
		{
			PS->Emitters.RemoveAt(E);
			Out += FString::Printf(TEXT("removed emitter \"%s\"\n"), *Name);
			continue;
		}

		// Modules to strip: decide from LOD0, remove the same index from every LOD (highest index first).
		if (const UParticleLODLevel* LOD0 = Emitter->LODLevels.Num() ? Emitter->LODLevels[0].Get() : nullptr)
		{
			for (int32 I = LOD0->Modules.Num() - 1; I >= 0; --I)
			{
				const UParticleModule* M = LOD0->Modules[I];
				const bool bLight = bStripLights && M && M->IsA<UParticleModuleLightBase>();
				const bool bCollision = bStripCollision && M && M->IsA<UParticleModuleCollisionBase>();
				if (bLight || bCollision)
				{
					Out += FString::Printf(TEXT("\"%s\": removed %s\n"), *Name, *M->GetClass()->GetName());
					RemoveModuleAllLODs(Emitter, I);
				}
			}
		}

		for (UParticleLODLevel* LOD : Emitter->LODLevels)
		{
			if (!LOD)
			{
				continue;
			}
			if (bStripGPU && LOD->TypeDataModule && LOD->TypeDataModule->IsA<UParticleModuleTypeDataGpu>())
			{
				LOD->TypeDataModule = nullptr; // GPU sprites -> CPU sprites
				if (LOD->Level == 0) { Out += FString::Printf(TEXT("\"%s\": GPU -> CPU sprites\n"), *Name); }
			}
			if (UParticleModuleSpawn* Spawn = LOD->SpawnModule)
			{
				for (FParticleBurst& B : Spawn->BurstList)
				{
					if (B.Count > MaxBurst)
					{
						Out += FString::Printf(TEXT("\"%s\" LOD%d: burst %d -> %d\n"), *Name, LOD->Level, B.Count, MaxBurst);
						B.Count = MaxBurst;
					}
					B.CountLow = FMath::Min(B.CountLow, MaxBurst);
				}
				const FString Before = DescribeRate(Spawn->Rate);
				if (ClampRate(Spawn->Rate, MaxSpawnRate))
				{
					Out += FString::Printf(TEXT("\"%s\" LOD%d: rate %s -> %s\n"), *Name, LOD->Level, *Before, *DescribeRate(Spawn->Rate));
				}
			}
		}
		Emitter->UpdateModuleLists(); // rebuilds the spawn/update lists + Build()
		Emitter->CalculateMaxActiveParticleCount();
	}

	if (FixedBoundsExtent > 0.f)
	{
		PS->bUseFixedRelativeBoundingBox = true;
		PS->FixedRelativeBoundingBox = FBox(FVector(-FixedBoundsExtent), FVector(FixedBoundsExtent));
		Out += FString::Printf(TEXT("fixed bounds -> +-%.0f\n"), FixedBoundsExtent);
	}
	PS->UpdateAllModuleLists();
	PS->SetupSoloing();
	PS->PostEditChange();
	PS->MarkPackageDirty();
	Out += FString::Printf(TEXT("OK: %d emitters left\n"), PS->Emitters.Num());
	return Out;
}
