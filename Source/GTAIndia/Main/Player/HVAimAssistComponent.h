// Aim assist for the player (touch first): finds the best enemy near the crosshair, then helps three ways:
//   SNAP     - AIM pressed with an enemy inside the snap cone: the view turns to his chest in ~0.12 s.
//   FRICTION - look input is slowed while the crosshair is over an enemy.
//   MAGNET   - while aiming, a close-to-centre enemy pulls the view toward him a little.
// It also answers "is the crosshair over an enemy?" for the HUD (red aim dot) even when the help itself is off.
// Cost: a 20 Hz timer (no Tick) + one line trace per scan, and only while a gun is in hand. Tick runs only during aim.
// BP equivalent: an Actor Component with a looping timer that picks a target, and a Tick that is only enabled while aiming.
//
// When the help is active (UHVPlayerSettings::AimAssistMode): Auto = the last look input came from touch, On, Off.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HVAimAssistComponent.generated.h"

class AHVCharacterBase;
class AHVPlayerCharacter;
class UHVAimAssistTuning;

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVAimAssistComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVAimAssistComponent();

	/** DA_AimAssist. Empty = the C++ defaults of UHVAimAssistTuning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist")
	TObjectPtr<UHVAimAssistTuning> Tuning = nullptr;

	/** Runtime switches (the dev menu flips them). They only matter while the help is active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist")
	bool bSnapEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist")
	bool bFrictionEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist")
	bool bMagnetEnabled = true;

	/** The best enemy near the crosshair (alive, not downed, in line of sight), or null. */
	UFUNCTION(BlueprintPure, Category = "Hafta|AimAssist")
	AHVCharacterBase* GetCurrentTarget() const;

	/** The crosshair is on / very near the current enemy. Used for the red aim dot; works with the help off. */
	UFUNCTION(BlueprintPure, Category = "Hafta|AimAssist")
	bool IsCrosshairOverEnemy() const;

	/** Angle (degrees) between the crosshair and the current target's chest; -1 with no target. */
	UFUNCTION(BlueprintPure, Category = "Hafta|AimAssist")
	float GetTargetAngleDeg() const;

	/** Is the help (snap / friction / magnet) on right now? Mode + last look source. */
	UFUNCTION(BlueprintPure, Category = "Hafta|AimAssist")
	bool IsAssistActive() const;

	/** Is Other an enemy of Viewer: hostile team, or Other is hunting Viewer. (Shared with the HUD hit marker.) */
	static bool IsEnemyOf(const AHVCharacterBase* Viewer, const AHVCharacterBase* Other);

	// --- Called by the player / touch widget ---

	/** The player's look input goes through here: records where it came from and applies friction. Returns the new value. */
	float ProcessLookInput(float Value);

	/** The touch widget brackets its CameraRight/CameraUp calls with this so the source is known. */
	void SetTouchLookContext(bool bFromTouch) { bInTouchLook = bFromTouch; }

	/** AIM went down / up (aimed state). Down = scan now and snap; also turns the aim-time Tick on / off. */
	void NotifyAimChanged(bool bAiming);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	const UHVAimAssistTuning* GetTuning() const;
	AHVPlayerCharacter* GetPlayer() const;
	FVector GetAimPoint(const AHVCharacterBase* Target) const;
	bool GetView(FVector& OutLocation, FRotator& OutRotation) const;
	float AngleToDeg(const FVector& ViewLocation, const FRotator& ViewRotation, const FVector& Point) const;
	void Scan();
	void SetTarget(AHVCharacterBase* NewTarget, bool bVisible);

	TWeakObjectPtr<AHVCharacterBase> Target;
	bool bTargetVisible = false;
	FTimerHandle ScanTimer;

	bool bAimHeldNow = false;
	bool bInTouchLook = false;
	bool bLastLookWasTouch = false; // set in BeginPlay: true on phones, so Auto works before the first drag

	// Snap state
	bool bSnapping = false;
	float SnapElapsed = 0.f;
	FRotator SnapStart = FRotator::ZeroRotator;
};
