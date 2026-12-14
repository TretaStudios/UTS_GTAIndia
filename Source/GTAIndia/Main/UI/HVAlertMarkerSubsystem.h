// Generic on-screen alerts (A4): any system says "draw StyleId over this actor" and gets a handle back. The HUD draws
// the alerts from its marker pool (nearest first, at most DA_ScreenMarkers.MaxVisibleAlerts). Targets are weak
// pointers: a destroyed actor's alerts disappear by themselves.
// BP equivalent: a manager with Add / Remove functions and an array of structs (Get World Subsystem -> Add Alert).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVAlertMarkerSubsystem.generated.h"

/** One alert. Plain struct (read by the HUD). */
USTRUCT(BlueprintType)
struct FHVAlertEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI|Alerts")
	int32 Handle = 0;

	UPROPERTY()
	TWeakObjectPtr<AActor> Target;

	/** Key in DA_ScreenMarkers.Styles ("Alert"). */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI|Alerts")
	FName StyleId;
};

UCLASS()
class GTAINDIA_API UHVAlertMarkerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Draw StyleId over Target. The same target + style again returns the existing handle. 0 = invalid target. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|UI|Alerts")
	int32 AddAlert(AActor* Target, FName StyleId);

	/** Removes one alert (unknown handles are ignored). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|UI|Alerts")
	void RemoveAlert(int32 Handle);

	/** Removes every alert on Target. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|UI|Alerts")
	void RemoveAlertsFor(AActor* Target);

	/** Live alerts (entries whose target was destroyed are dropped here). */
	const TArray<FHVAlertEntry>& GetAlerts();

	UFUNCTION(BlueprintPure, Category = "Hafta|UI|Alerts")
	int32 GetAlertCount() const { return Alerts.Num(); }

private:
	/** Target->OnDestroyed: drop its alerts at once. BP equivalent: Bind Event to On Destroyed. */
	UFUNCTION()
	void HandleTargetDestroyed(AActor* DestroyedActor);

	TArray<FHVAlertEntry> Alerts;
	int32 NextHandle = 1;
};
