// Phase 2 "Gang War at the Adda": the police raid encounter. ONE actor placed in L_Basti (setup_raid_encounter.py).
// Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md, packages A-F + H.
//
//   A  Raid world switch (on the mission event Raid_Start): the Phase 1b police system is suspended (no crime ladder,
//      no dispatch), every Phase 1 NPC is removed (cops, witnesses, civilians, shopkeeper, the 2nd guard), the
//      phone booth is hidden. Cast cap: player + Bhai + 1 ally + max 4 raid cops = 7 of 8.
//   B  Bhai becomes a fighter: AHVGangAIController with bRaidEscortee (follows the PLAYER, shoots cops, low accuracy).
//      His "death" is the downed state under the hood (ragdoll, no revive timer) so a restart can stand him up again;
//      it fails the mission with BhaiDied. One of his guards becomes the Follower ally.
//   C  Zones: Spawn.Police markers (zone:N, tier:base) -> BP_Cop_Raid, max MaxAliveCops alive, the rest queue and
//      arrive as reinforcements. Zone 1 starts with the raid; AHVZoneTrigger boxes start the others.
//   D  Fail -> end screen -> "Adde se dobara" -> in-place restart (fade, cops reset, player/Bhai/ally back, mission
//      resumes at EscortToVan). No level reload. RestartMode: RaidStart (adda 3F) or ZoneStart (zone checkpoint).
//   E  AHVGetawayVan calls HandleVanReached -> Raid_VanReached -> MISSION PASSED card with {Cops} / {Time}.
//   F  Raid barks for the ally and Bhai, one shared cooldown (DA_GangTuning raid lines).
//   H  Dev menu "Raid" tab.
//
// Runs on timers only (0.5 s watch), no Tick. Numbers + texts: DA_RaidEncounter (UHVRaidEncounterTuning).
// BP equivalent: a manager Actor Blueprint in the level with Event Dispatchers, timers and arrays of spawn points.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gangwar/HVRaidEncounterTuning.h"
#include "HVEncounterManager.generated.h"

class AHVGangAIController;
class AHVGetawayVan;
class AHVNPCCharacter;
class AHVPlayerCharacter;
class UBillboardComponent;
class UHVMissionSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnRaidZone, int32, ZoneIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnEncounterComplete);

UCLASS()
class GTAINDIA_API AHVEncounterManager : public AActor
{
	GENERATED_BODY()

public:
	AHVEncounterManager();

	/** Start the raid on the mission event Raid_Start (talking to Bhai on 3F). Off = only StartRaid / the dev menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid")
	bool bStartOnRaidStartEvent = true;

	// --- Flow ---

	/** Package A + B + zone 1. Safe to call twice (the second call does nothing). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void StartRaid();

	/** A zone trigger box was entered by the player. Starts that zone (and any skipped one before it). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void HandleZoneTriggered(int32 ZoneIndex);

	/** Starts zones up to ZoneIndex (their cops queue / spawn). Lower zones that never started start too. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void ActivateZone(int32 ZoneIndex);

	/** The van was used with Bhai close: stats onto the card, Raid_VanReached, raid over. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void HandleVanReached();

	/**
	 * In-place restart (fade, reset, resume). Bound as the mission's restart override while the raid runs, so the end
	 * screen's Restart lands here. Returns true when it restarts (false = no raid running: the level reloads instead).
	 */
	bool RestartRaid();

	// --- State (HUD / van / dev menu) ---

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	bool IsRaidActive() const { return bRaidActive; }

	/** Highest zone started so far (0 = none). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	int32 GetActiveZone() const { return HighestZone; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	int32 GetAliveCopCount() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	int32 GetQueuedCopCount() const { return Queue.Num(); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	int32 GetCopsDown() const { return CopsDown; }

	/** Seconds since the raid first started (frozen at the van). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	float GetElapsedTime() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	AHVNPCCharacter* GetBhai() const { return Bhai.Get(); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	AHVNPCCharacter* GetAlly() const { return Ally.Get(); }

	/** The last zone is reached (or the dev menu unlocked it) and the raid is still running. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	bool IsVanUnlocked() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	EHVRaidRestartMode GetRestartMode() const { return RestartMode; }

	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void SetRestartMode(EHVRaidRestartMode NewMode) { RestartMode = NewMode; }

	// --- Dev helpers (Raid tab) ---

	/** Teleports the player to that zone's checkpoint and starts it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid|Dev")
	void DevJumpToZone(int32 ZoneIndex);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid|Dev")
	void DevKillAliveCops();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid|Dev")
	void DevHealBhai();

	/** "Kills" Bhai the way a cop would (the mission fails with BhaiDied). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid|Dev")
	void DevKillBhai();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid|Dev")
	void DevUnlockVan() { bVanForceUnlocked = true; }

	// --- Events (BP: Event Dispatchers) ---

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Raid")
	FHVOnRaidZone OnZoneActivated;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Raid")
	FHVOnRaidZone OnZoneCleared;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Raid")
	FHVOnEncounterComplete OnEncounterComplete;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite = nullptr;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Runtime of one zone. Plain C++ (not saved). */
	struct FZoneRuntime
	{
		TArray<FTransform> Spawns;   // Spawn.Police markers of this zone and tier
		FTransform Checkpoint;
		bool bHasCheckpoint = false;
		bool bActivated = false;
		bool bCleared = false;
		int32 Pending = 0;           // queued, not spawned yet
		int32 Alive = 0;
	};
	struct FQueuedCop
	{
		int32 Zone = 0;
		FTransform Spawn;
	};
	struct FSpawnedCop
	{
		TWeakObjectPtr<APawn> Pawn;
		int32 Zone = 0;
		bool bDead = false;
	};

	// Mission subsystem events (BP: Bind Event).
	UFUNCTION()
	void HandleMissionEvent(FName EventName);
	UFUNCTION()
	void HandleMissionFailed();

	// Characters.
	UFUNCTION()
	void HandleCopDied(AActor* Victim, AActor* Killer);
	UFUNCTION()
	void HandleBhaiDowned(AActor* Victim, AActor* Causer);
	UFUNCTION()
	void HandleBhaiHealthChanged(float NewHealth, float Delta, AActor* DamageCauser);

	void CollectMarkers();
	void SetupWorldForRaid();   // package A
	void SetupBhai();           // package B
	void SetupAlly();
	void SpawnCop(int32 Zone, const FTransform& Spawn);
	void PumpQueue(bool bReinforcement);
	void PumpReinforcements() { PumpQueue(true); }
	void CheckZoneCleared(int32 Zone);
	void DeactivateCops();
	void DestroyAllCops();
	void DoRestart();           // runs while the screen is black
	void RestoreCompanion(AHVNPCCharacter* NPC, const FVector& FeetLocation, const FRotator& Rotation);
	void WatchTick();           // 2 Hz: ally reload line, Bhai near the van
	bool Bark(AActor* Speaker, FName Row, bool bIgnoreCooldown = false);
	AActor* GetAllySpeaker() const;
	bool FindMarker(FName Id, FTransform& OutTransform) const;
	FVector BesidePlayer(const AHVPlayerCharacter* Player, float Side) const;
	void RegisterDevMenu();

	AHVPlayerCharacter* GetPlayer() const;
	UHVMissionSubsystem* GetMission() const;
	const UHVRaidEncounterTuning* GetTuning() const { return UHVRaidEncounterTuning::Get(GetWorld()); }

	TArray<FZoneRuntime> Zones;
	TArray<FQueuedCop> Queue;
	TArray<FSpawnedCop> Cops;
	TWeakObjectPtr<AHVNPCCharacter> Bhai;
	TWeakObjectPtr<AHVNPCCharacter> Ally;
	TWeakObjectPtr<AHVGetawayVan> Van;

	bool bRaidActive = false;
	bool bRaidStarted = false;
	bool bRestarting = false;
	bool bCompleted = false;
	bool bVanForceUnlocked = false;
	int32 HighestZone = 0;
	int32 CopsDown = 0;
	float RaidStartTime = 0.f;
	float RaidEndTime = -1.f;
	EHVRaidRestartMode RestartMode = EHVRaidRestartMode::RaidStart;
	FTransform RaidStartPlayerTransform; // fallback restart spot when no Raid.Restart marker exists
	float BhaiBaseSpread = 1.f;

	// Barks
	float LastRaidBark = -1000.f;
	float LastBhaiHitBark = -1000.f;
	bool bBhaiLowBarked = false;
	bool bBhaiNearVanBarked = false;
	bool bAllyWasReloading = false;

	FTimerHandle WatchTimer;
	FTimerHandle ReinforceTimer;
	FTimerHandle RestartTimer;
};
