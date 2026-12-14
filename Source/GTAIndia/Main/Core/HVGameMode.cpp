#include "Core/HVGameMode.h"

#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Core/HVSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Police/HVPoliceMemorySubsystem.h"

AHVGameMode::AHVGameMode()
{
	// Default checkpoints (editable on BP_HVGameMode): after the hafta, and after Bhai gave the pistol.
	CheckpointEvents.Add(HVMissionEvents::HaftaCollected(), TEXT("AfterHafta"));
	CheckpointEvents.Add(HVMissionEvents::HaftaComplete(), TEXT("AfterPistol"));
}

void AHVGameMode::StartPlay()
{
	Super::StartPlay(); // every actor's BeginPlay has run (player, NPCs, widgets) before the mission starts

	UWorld* World = GetWorld();
	if (UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->SetTuning(PoliceTuning);
	}

	// BP equivalent: Game Mode "Event BeginPlay" -> Get Mission Subsystem -> Start Mission.
	if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
	{
		Mission->StartMission(MissionData);
	}

	// Checkpoint: restore on top of the fresh start (step, money, look, police memory, respawn spot).
	if (UHVSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHVSaveSubsystem>() : nullptr)
	{
		bRestoredFromCheckpoint = Save->HandleLevelStarted(this);
	}
}
