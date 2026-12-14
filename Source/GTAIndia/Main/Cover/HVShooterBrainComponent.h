// The "fight from cover" brain shared by every NPC gunman (pistol cops now, gang allies/goons in step 5).
// It lives on the AI controller and is driven by the controller's own 10 Hz tick (no tick of its own):
//
//   MoveToCover  -> best cover point (UHVCoverSubsystem), reserve it, run there
//   Hidden       -> ducked (low cover: crouched), reloads, waits HideTime
//   Peeking      -> needs a PEEK TOKEN (max N per team, UHVSquadSubsystem): stands up / steps out, shoots bursts
//   back to Hidden; after PeeksBeforeMove peeks, or when flanked / the target got too close -> find new cover
//   NoCover      -> nothing usable: TickFight returns false and the controller does its old behaviour
//
// Shooting itself is the controller's (AHVNPCAIController::ShooterFire, the cop's bursts), so every NPC type keeps
// its own aim and fire rhythm. BP equivalent: an Actor Component with a state enum and a "Tick Fight" function
// called from the AI controller's timer.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HVShooterBrainComponent.generated.h"

class AHVCoverPoint;
class AHVCharacterBase;
class AHVNPCAIController;

UENUM(BlueprintType)
enum class EHVShooterState : uint8
{
	None,
	MoveToCover,
	Hidden,
	Peeking,
	NoCover,
	CoverFire   // step D: out of cover, firing at the enemy so a teammate (or the player) can move
};

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVShooterBrainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVShooterBrainComponent();

	/**
	 * One step of the cover fight against Target. Call it every AI tick while in a gunfight.
	 * Returns false when there is no cover to use right now: the caller fights its old way this tick.
	 */
	bool TickFight(float DeltaTime, AActor* Target, bool bSeesTarget);

	/** Fight over (or he died / switched to melee): duck out of cover, free the point and the peek token. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void StopFight();

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	EHVShooterState GetShooterState() const { return State; }

	/** Fighting from a cover point (moving to it, ducked or peeking). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsUsingCover() const { return State == EHVShooterState::MoveToCover || State == EHVShooterState::Hidden || State == EHVShooterState::Peeking || State == EHVShooterState::CoverFire; }

	/**
	 * Step D: hide near this actor instead of near the target (gang allies: near the player they protect).
	 * Null = the normal search. Radius in cm.
	 */
	void SetSearchAnchor(AActor* Anchor, float Radius) { SearchAnchor = Anchor; bAnchorAtPoint = false; SearchAnchorRadius = Radius; }

	/** Step F: hide near a fixed spot (a guard's post). */
	void SetSearchAnchorPoint(const FVector& Point, float Radius) { SearchAnchor.Reset(); bAnchorAtPoint = true; AnchorPoint = Point; SearchAnchorRadius = Radius; }

	/** Back to the normal search (cover around the target). */
	void ClearSearchAnchor() { SearchAnchor.Reset(); bAnchorAtPoint = false; }

	/** He has just started giving covering fire (for barks). Reset by reading it. */
	bool ConsumeStartedCoverFire() { const bool b = bStartedCoverFire; bStartedCoverFire = false; return b; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	AHVCoverPoint* GetTargetCover() const { return TargetCover.Get(); }

private:
	AHVNPCAIController* GetAI() const;
	AHVCharacterBase* GetBody() const;
	void SetShooterState(EHVShooterState NewState);
	bool SearchCover(AActor* Target, bool& bDeferred);
	void Duck();
	void DropCover();
	bool IsFlanked(const AActor* Target) const;

	EHVShooterState State = EHVShooterState::None;
	TWeakObjectPtr<AHVCoverPoint> TargetCover;
	float StateStartTime = 0.f;
	float StateUntil = 0.f;
	float NextSearchTime = 0.f;
	int32 PeeksHere = 0;

	// Step D
	TWeakObjectPtr<AActor> SearchAnchor;
	float SearchAnchorRadius = 800.f;
	bool bAnchorAtPoint = false;
	FVector AnchorPoint = FVector::ZeroVector;
	TWeakObjectPtr<AActor> CoverFireTarget;
	bool bStartedCoverFire = false;

	// Step C: slide into cover
	bool TryStartSlide(const AHVCoverPoint* Point, float Now);
	bool bSlideRolled = false;  // the slide chance is rolled once per run to cover
	bool bSlidIn = false;       // this run ended in a slide (shoot at once)
	float LastSlideTime = -1000.f;
};
