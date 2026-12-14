// PCO phone booth: where the runner witness calls the police. The runner walks to CallPoint (nearest booth wins).
// Blockout only: the mesh and the sign text are set in BP_HVPhoneBooth (setup_police_assets.py), no art here.
// BP equivalent: an Actor Blueprint with a Static Mesh, a Text Render and an Arrow/Scene component for the call spot.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVPhoneBooth.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class GTAINDIA_API AHVPhoneBooth : public AActor
{
	GENERATED_BODY()

public:
	AHVPhoneBooth();

	/** World spot the caller stands on (in front of the booth). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	FVector GetCallLocation() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USceneComponent> Root = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UStaticMeshComponent> Mesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UTextRenderComponent> Sign = nullptr;

	/** Move it in the Blueprint/level to where the caller should stand. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USceneComponent> CallPoint = nullptr;
};
