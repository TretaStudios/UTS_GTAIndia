// What the checkpoint stores on disk (Docs/Police/Plan_Save.md). One slot: "HV_Checkpoint".
// Bump HV_SAVE_VERSION whenever a field is added/removed: an older file is then ignored (fresh start).
// BP equivalent: a SaveGame Blueprint with these variables.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/HVTypes.h"
#include "HVSaveGame.generated.h"

#define HV_SAVE_VERSION 1

UCLASS()
class GTAINDIA_API UHVSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	int32 SaveVersion = HV_SAVE_VERSION;

	/** Short map name ("L_Lane"). A save from another map is ignored. */
	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FString MapName;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FName CheckpointId;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FDateTime SavedAt;

	// --- Mission ---
	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FName StepId;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	bool bShopkeeperPaid = false;

	// --- Player ---
	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	int32 Money = 0;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FHVAppearance Appearance;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	bool bHasPistol = false;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	TArray<FName> OwnedWeaponIds;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FName EquippedWeaponId;

	/** Respawn point (the AHVCheckpoint actor's transform; the player's own if none is placed). */
	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FTransform PlayerTransform;

	// --- Police memory ---
	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	bool bPoliceHasReport = false;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	FHVSuspectProfile PoliceProfile;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Save")
	int32 PoliceHeat = 0;
};
