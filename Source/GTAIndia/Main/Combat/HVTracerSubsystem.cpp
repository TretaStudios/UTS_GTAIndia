#include "Combat/HVTracerSubsystem.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"

bool UHVTracerSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UHVTracerSubsystem::SpawnTracer(UParticleSystem* Template, const FVector& From, const FVector& To, float Speed,
	const FVector& Scale, const FRotator& RotationOffset, int32 MaxActive)
{
	UWorld* World = GetWorld();
	const FVector Delta = To - From;
	const float Length = Delta.Size();
	if (!World || !Template || Length < 1.f || Active.Num() >= MaxActive)
	{
		return false;
	}
	const FVector Dir = Delta / Length;
	// X axis along the shot, then the designer's offset. BP equivalent: "Make Rot from X" + "Combine Rotators".
	const FRotator Rot = (FRotationMatrix::MakeFromX(Dir).Rotator().Quaternion() * RotationOffset.Quaternion()).Rotator();

	// ManualRelease = borrow a component from the engine's world particle pool and hand it back ourselves when the
	// streak arrives (Finish), so steady fire reuses the same few components.
	UParticleSystemComponent* Comp = UGameplayStatics::SpawnEmitterAtLocation(World, Template, FTransform(Rot, From, Scale),
		false, EPSCPoolMethod::ManualRelease);
	if (!Comp)
	{
		return false;
	}
	FTracer& T = Active.AddDefaulted_GetRef();
	T.Comp = Comp;
	T.Start = From;
	T.Dir = Dir;
	T.Length = Length;
	T.Speed = FMath::Max(1000.f, Speed);
	return true;
}

void UHVTracerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Walk backwards so finished entries can be removed in place. BP equivalent: "Reverse For Each Loop".
	for (int32 i = Active.Num() - 1; i >= 0; --i)
	{
		FTracer& T = Active[i];
		UParticleSystemComponent* Comp = T.Comp.Get();
		T.Travelled += T.Speed * DeltaTime;
		if (!Comp || T.Travelled >= T.Length)
		{
			Finish(T);
			Active.RemoveAtSwap(i);
			continue;
		}
		// Teleport: no sweep, no physics. The emitter is local space, so the streak moves with the component.
		Comp->SetWorldLocation(T.Start + T.Dir * T.Travelled, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UHVTracerSubsystem::Finish(FTracer& T)
{
	if (UParticleSystemComponent* Comp = T.Comp.Get())
	{
		Comp->DeactivateImmediate(); // hide the streak at the hit point now (no fade tail through the wall)
		Comp->ReleaseToPool();
	}
	T.Comp.Reset();
}

void UHVTracerSubsystem::Deinitialize()
{
	// World teardown destroys the pooled components itself; only forget them here.
	Active.Reset();
	Super::Deinitialize();
}
