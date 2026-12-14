// One spot to take cover at. Place it by hand, or let an AHVCoverVolume bake them ("Generate Cover" button).
// The ARROW points AT the cover (toward the danger): an NPC standing here is safe from threats in front of the arrow.
//   Low  (yellow arrow): crouch behind, stand up to shoot over.
//   High (orange arrow): stand behind, step out left/right (Peek Left / Peek Right) to shoot.
// Nothing ticks; it registers itself with UHVCoverSubsystem (a lookup grid) on BeginPlay.
// BP equivalent: a Blueprint Actor with an Arrow component and a few variables, found by "Get All Actors Of Class".

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cover/HVCoverTypes.h"
#include "HVCoverPoint.generated.h"

class UArrowComponent;
class UHVCoverTuning;

UCLASS()
class GTAINDIA_API AHVCoverPoint : public AActor
{
	GENERATED_BODY()

public:
	AHVCoverPoint();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	EHVCoverHeight Height = EHVCoverHeight::Low;

	/** High cover: he can step out to the LEFT of the arrow to shoot (the wall ends there). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover", meta = (EditCondition = "Height == EHVCoverHeight::High"))
	bool bPeekLeft = false;

	/** High cover: he can step out to the RIGHT of the arrow to shoot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover", meta = (EditCondition = "Height == EHVCoverHeight::High"))
	bool bPeekRight = true;

	/** Who may use it (Any / Gang / Police). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	EHVCoverSide Side = EHVCoverSide::Any;

	/** Gang-war zone this point belongs to. -1 = any zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	int32 ZoneIndex = -1;

	/** Off = ignored by every search (a door that opens, a car that drives away...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	bool bEnabled = true;

	/** Set by the AHVCoverVolume that baked this point (its Clear button removes only its own points). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Cover")
	FName GeneratedBy = NAME_None;

	// --- Queries (pure math, no traces) ---

	/** Flat direction of the arrow (toward the cover / danger). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	FVector GetCoverDirection() const;

	/** True if a threat at this location is in front of the cover (within ProtectionAngle of the arrow). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool ProtectsFrom(const FVector& ThreatLocation, float ProtectionAngleDeg = 60.f) const;

	/** Where he stands to shoot: Low = here (he stands up); High = stepped out to the open side. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	FVector GetPeekLocation(bool bRightSide, float HighPeekOffset = 70.f) const;

	/** High cover: the side to step out to (right if both are open). False = no side open. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool GetDefaultPeekSide(bool& bOutRight) const;

	/** May this team use it? */
	bool AllowsTeam(EHVTeam Team) const;

	// --- Reservation (one user at a time; managed by UHVCoverSubsystem) ---

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	AActor* GetHolder() const { return Holder.Get(); }

	bool IsFreeFor(const AActor* Asker) const { return !Holder.IsValid() || Holder.Get() == Asker; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	friend class UHVCoverSubsystem;

	TWeakObjectPtr<AActor> Holder;
	FIntPoint Cell = FIntPoint::ZeroValue; // grid cell it was registered in

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow = nullptr;
	UPROPERTY()
	TObjectPtr<UArrowComponent> PeekLeftArrow = nullptr;
	UPROPERTY()
	TObjectPtr<UArrowComponent> PeekRightArrow = nullptr;
#endif
};
