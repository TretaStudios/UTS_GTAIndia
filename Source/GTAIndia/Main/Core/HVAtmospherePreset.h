// A "look" for the level: sun colour/strength/angle, sky light, fog. DA_Atmos_Night is one of these.
// UHVAtmosphereSubsystem::ApplyPreset blends the level's lights (actors tagged "HVSky") to it - no new lights are spawned,
// so it is mobile-safe (plan section 5: 1 movable directional + skylight).
// BP equivalent: a Data Asset Blueprint of variables + a manager that Lerps the lights' values.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVAtmospherePreset.generated.h"

UCLASS(BlueprintType)
class GTAINDIA_API UHVAtmospherePreset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- Directional light (the sun / moon) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sun")
	bool bApplySun = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sun", meta = (EditCondition = "bApplySun"))
	FLinearColor SunColor = FLinearColor(0.35f, 0.45f, 0.75f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sun", meta = (EditCondition = "bApplySun", ClampMin = "0"))
	float SunIntensity = 0.6f;

	/** Pitch of the light (degrees, negative = shines down). Yaw / roll stay as placed in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sun", meta = (EditCondition = "bApplySun"))
	float SunPitch = -35.f;

	// --- Sky light ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sky")
	bool bApplySky = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sky", meta = (EditCondition = "bApplySky", ClampMin = "0"))
	float SkyIntensity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Sky", meta = (EditCondition = "bApplySky"))
	FLinearColor SkyTint = FLinearColor(0.45f, 0.55f, 0.9f);

	// --- Exponential height fog (optional) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Fog")
	bool bApplyFog = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Fog", meta = (EditCondition = "bApplyFog"))
	FLinearColor FogColor = FLinearColor(0.05f, 0.07f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Atmosphere|Fog", meta = (EditCondition = "bApplyFog", ClampMin = "0"))
	float FogDensity = 0.02f;
};
