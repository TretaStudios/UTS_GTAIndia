#include "Core/HVAtmosphereSubsystem.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/HVAtmospherePreset.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

void UHVAtmosphereSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BlendTimer);
	}
	Super::Deinitialize();
}

void UHVAtmosphereSubsystem::FindLights()
{
	Sun = nullptr;
	Sky = nullptr;
	Fog = nullptr;
	// BP equivalent: Get All Actors With Tag ("HVSky"), then Get Component by Class.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(SkyTag()))
		{
			continue;
		}
		if (const ADirectionalLight* D = Cast<ADirectionalLight>(*It))
		{
			Sun = Cast<UDirectionalLightComponent>(D->GetLightComponent());
		}
		else if (const ASkyLight* S = Cast<ASkyLight>(*It))
		{
			Sky = S->GetLightComponent();
		}
		else if (const AExponentialHeightFog* F = Cast<AExponentialHeightFog>(*It))
		{
			Fog = F->GetComponent();
		}
	}
}

void UHVAtmosphereSubsystem::ApplyPreset(const UHVAtmospherePreset* Preset, float BlendTime)
{
	UWorld* World = GetWorld();
	if (!Preset || !World)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(BlendTimer);
	Target = Preset;
	FindLights();
	if (!Sun.IsValid() && !Sky.IsValid() && !Fog.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("HVAtmosphere: no actor tagged '%s' (directional / sky light) in the level - nothing to change."), *SkyTag().ToString());
		return;
	}
	if (const UDirectionalLightComponent* S = Sun.Get())
	{
		StartSunColor = S->GetLightColor();
		StartSunIntensity = S->Intensity;
		StartSunPitch = S->GetComponentRotation().Pitch;
	}
	if (const USkyLightComponent* K = Sky.Get())
	{
		StartSkyIntensity = K->Intensity;
		StartSkyTint = K->GetLightColor();
	}
	if (const UExponentialHeightFogComponent* F = Fog.Get())
	{
		StartFogColor = F->FogInscatteringLuminance; // 5.6 name (SetFogInscatteringColor writes this)
		StartFogDensity = F->FogDensity;
	}
	if (BlendTime <= 0.f)
	{
		ApplyAlpha(1.f);
		if (USkyLightComponent* K = Sky.Get())
		{
			K->RecaptureSky();
		}
		return;
	}
	BlendStart = World->GetTimeSeconds();
	BlendDuration = BlendTime;
	// BP equivalent: Timeline / "Set Timer by Event" looping. 20 Hz is plenty for a slow dusk.
	World->GetTimerManager().SetTimer(BlendTimer, this, &UHVAtmosphereSubsystem::StepBlend, 0.05f, true);
}

void UHVAtmosphereSubsystem::StepBlend()
{
	const float Alpha = FMath::Clamp(float((GetWorld()->GetTimeSeconds() - BlendStart) / FMath::Max(BlendDuration, 0.01f)), 0.f, 1.f);
	ApplyAlpha(Alpha);
	if (Alpha >= 1.f)
	{
		GetWorld()->GetTimerManager().ClearTimer(BlendTimer);
		if (USkyLightComponent* K = Sky.Get())
		{
			K->RecaptureSky(); // once at the end: a movable sky light re-captures the new look
		}
	}
}

void UHVAtmosphereSubsystem::ApplyAlpha(float Alpha)
{
	const UHVAtmospherePreset* P = Target.Get();
	if (!P)
	{
		return;
	}
	if (UDirectionalLightComponent* S = Sun.Get(); S && P->bApplySun)
	{
		S->SetLightColor(FMath::Lerp(StartSunColor, P->SunColor, Alpha));
		S->SetIntensity(FMath::Lerp(StartSunIntensity, P->SunIntensity, Alpha));
		FRotator R = S->GetComponentRotation();
		R.Pitch = FMath::Lerp(StartSunPitch, P->SunPitch, Alpha);
		S->SetWorldRotation(R);
	}
	if (USkyLightComponent* K = Sky.Get(); K && P->bApplySky)
	{
		K->SetIntensity(FMath::Lerp(StartSkyIntensity, P->SkyIntensity, Alpha));
		K->SetLightColor(FMath::Lerp(StartSkyTint, P->SkyTint, Alpha));
	}
	if (UExponentialHeightFogComponent* F = Fog.Get(); F && P->bApplyFog)
	{
		F->SetFogInscatteringColor(FMath::Lerp(StartFogColor, P->FogColor, Alpha));
		F->SetFogDensity(FMath::Lerp(StartFogDensity, P->FogDensity, Alpha));
	}
}
