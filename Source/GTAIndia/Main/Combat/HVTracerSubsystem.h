// Flies bullet tracer streaks from the muzzle to the hit point (Docs/Combat/Plan_Cover_v2.md, step A).
// Any gun calls SpawnTracer(); the subsystem moves each streak every frame and returns it to the engine's particle
// pool when it arrives. It lives in the world (not on the gun), so a tracer keeps flying if the gun is dropped.
// Cost: at most UHVGunDataAsset::MaxActiveTracers (4) components moved per frame, no allocation per shot.
// BP equivalent: a manager Blueprint with an array of "Spawn Emitter at Location" components moved in Event Tick.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVTracerSubsystem.generated.h"

class UParticleSystem;
class UParticleSystemComponent;

UCLASS()
class GTAINDIA_API UHVTracerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * Start a streak at From flying to To at Speed (cm/s). Returns false (no tracer) when MaxActive are already flying.
	 * RotationOffset is added after turning the emitter's X axis along the shot.
	 */
	bool SpawnTracer(UParticleSystem* Template, const FVector& From, const FVector& To, float Speed, const FVector& Scale,
		const FRotator& RotationOffset, int32 MaxActive);

	int32 GetActiveCount() const { return Active.Num(); }

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHVTracerSubsystem, STATGROUP_Tickables); }
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FTracer
	{
		TWeakObjectPtr<UParticleSystemComponent> Comp;
		FVector Start = FVector::ZeroVector;
		FVector Dir = FVector::ForwardVector;
		float Length = 0.f;
		float Travelled = 0.f;
		float Speed = 0.f;
	};
	TArray<FTracer> Active;

	static void Finish(FTracer& T);
};
