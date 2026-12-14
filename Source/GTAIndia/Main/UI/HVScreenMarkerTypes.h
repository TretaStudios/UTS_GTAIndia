// Screen markers (improvements A3/A4): the look of every on-screen marker - the destination hexagon ("19 M" above it)
// and the alert icons over witnesses - lives in ONE data asset, DA_ScreenMarkers (UHVScreenMarkerStyleSet), set on
// BP_HVGameMode -> Marker Styles. The HUD (UHVHUDWidget) draws them from a small pool of UHVScreenMarkerWidget.
// BP equivalent: a Primary Data Asset with a Map of Name -> Struct.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Police/HVWitnessComponent.h" // EHVWitnessState (read only: no Police/ edits)
#include "HVScreenMarkerTypes.generated.h"

class UTexture2D;

/** One marker look. Missing icons draw as a plain tinted shape (placeholder, no art needed). */
USTRUCT(BlueprintType)
struct FHVScreenMarkerStyle
{
	GENERATED_BODY()

	/** Main icon (the hexagon). Empty = a tinted round shape. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	FLinearColor Tint = FLinearColor(0.2f, 0.9f, 0.3f);

	/** Icon size on screen (px, constant at any distance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	FVector2D Size = FVector2D(28.f, 28.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	bool bShowDistance = true;

	/** Distance text. {Meters} = whole metres. The words/units live here, not in C++. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	FText DistanceFormat = NSLOCTEXT("Hafta", "MarkerDistance", "{Meters} M");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "6"))
	int32 DistanceFontSize = 16;

	/** true = distance text above the icon (reference look); false = below. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	bool bDistanceAboveIcon = true;

	/** Off screen or behind the camera: stick to the screen edge with an arrow. false = just hide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	bool bClampToEdge = true;

	/** Edge arrow (points right at angle 0). Empty = a small tinted diamond. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	TObjectPtr<UTexture2D> ArrowIcon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	FVector2D ArrowSize = FVector2D(14.f, 14.f);

	/** Fades out as the player gets closer than this (cm); gone at half of it. 0 = never fade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "0"))
	float FadeNear = 300.f;

	/** Hidden beyond this distance (cm). 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "0"))
	float MaxDistance = 0.f;

	/** Added to the target's world location (e.g. Z 170 = over a head). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	FVector WorldOffset = FVector(0.f, 0.f, 0.f);

	/** Pulses per second (icon scale). 0 = steady. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "0"))
	float Pulse = 0.f;

	/** How much the pulse grows the icon (0.15 = +15%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "0"))
	float PulseScale = 0.15f;
};

/** DA_ScreenMarkers: every marker look + the witness-state -> alert mapping + update numbers. */
UCLASS(BlueprintType)
class GTAINDIA_API UHVScreenMarkerStyleSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** StyleId -> look. "Destination" = the mission destination; "Alert" = witnesses calling the police. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	TMap<FName, FHVScreenMarkerStyle> Styles;

	/** The style the mission destination uses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker")
	FName DestinationStyleId = TEXT("Destination");

	/** Witness state -> alert style. States not listed remove the witness's alert. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Alerts")
	TMap<EHVWitnessState, FName> WitnessStateStyles;

	/** Most alerts drawn at once (nearest first). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Alerts", meta = (ClampMin = "0"))
	int32 MaxVisibleAlerts = 6;

	/** Seconds between marker projections (0.04 = 25 Hz). Lower = smoother, more CPU. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "0"))
	float UpdateInterval = 0.04f;

	/** Gap kept from the screen edge when a marker is clamped (px). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Marker", meta = (ClampMin = "0"))
	float EdgeMargin = 48.f;

	const FHVScreenMarkerStyle* FindStyle(FName StyleId) const { return Styles.Find(StyleId); }
};
