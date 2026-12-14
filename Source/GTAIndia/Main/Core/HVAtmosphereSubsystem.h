// Applies a UHVAtmospherePreset to the level: finds the directional light, sky light and (optional) height fog whose
// ACTOR TAG is "HVSky" and blends their values over BlendTime. The Python script setup_mission_chain.py tags the lights
// of L_Basti and makes them Movable (a Static light can't change at runtime).
// BP equivalent: a manager that does Get All Actors With Tag + a Timeline Lerp on the light components.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVAtmosphereSubsystem.generated.h"

class UHVAtmospherePreset;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;

UCLASS()
class GTAINDIA_API UHVAtmosphereSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Blends the tagged lights to the preset. BlendTime 0 = at once. A new call replaces a blend in progress. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Atmosphere")
	void ApplyPreset(const UHVAtmospherePreset* Preset, float BlendTime = 0.f);

	/** Actor tag the lights must carry. */
	static FName SkyTag() { return FName(TEXT("HVSky")); }

	virtual void Deinitialize() override;

private:
	void FindLights();
	void StepBlend();
	void ApplyAlpha(float Alpha);

	UPROPERTY(Transient) TObjectPtr<const UHVAtmospherePreset> Target = nullptr;
	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	TWeakObjectPtr<USkyLightComponent> Sky;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;

	// Values when the blend started.
	FLinearColor StartSunColor, StartSkyTint, StartFogColor;
	float StartSunIntensity = 0.f, StartSunPitch = 0.f, StartSkyIntensity = 0.f, StartFogDensity = 0.f;

	FTimerHandle BlendTimer;
	double BlendStart = 0.0;
	float BlendDuration = 0.f;
};
