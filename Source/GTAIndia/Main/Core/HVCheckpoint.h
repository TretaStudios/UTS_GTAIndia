// A respawn point for a checkpoint id ("AfterHafta", "AfterPistol"). The player respawns at its transform.
// BP equivalent: a Player Start-like actor with an Id variable and an arrow.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVCheckpoint.generated.h"

class UArrowComponent;

UCLASS()
class GTAINDIA_API AHVCheckpoint : public AActor
{
	GENERATED_BODY()

public:
	AHVCheckpoint();

	/** Must match the id the save system writes (see AHVGameMode::CheckpointEvents). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Checkpoint")
	FName CheckpointId = TEXT("AfterHafta");

	/** Finds the placed checkpoint with this id (nullptr if none). */
	static AHVCheckpoint* Find(const UWorld* World, FName Id);

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow = nullptr;
#endif
};
