// Police memory (plan v4 section 6.10, RDR2-style "they know a DESCRIPTION, not you").
// Holds the one suspect profile the police have, routes crimes to witnesses and cops, and works out the HUD's
// wanted state. Same level for Phase 1 and 2, so a world subsystem is enough; the checkpoint save copies it to disk.
// BP equivalent: a manager actor in the level with variables + Event Dispatchers (OnReportFiled, ...).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/HVTypes.h"
#include "HVPoliceMemorySubsystem.generated.h"

class AHVCop;
class AHVCopAIController;
class UHVPoliceTuning;
class UHVWitnessComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnReportFiled, const FHVSuspectProfile&, Profile);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnProfileUpdated, const FHVSuspectProfile&, Profile);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWantedStateChanged, EHVWantedState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHVOnCrimeCommitted, AActor*, Criminal, FVector, Location, EHVCrimeType, Type);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnThreat, AActor*, Threatener, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWitnessSilenced, UHVWitnessComponent*, Witness);
// Police v2: a crime with its victim and its level (1 punch .. 4 shooting an officer, + police-zone bonus).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FHVOnPoliceCrime, AActor*, Criminal, AActor*, Victim, FVector, Location, EHVCrimeType, Type, int32, Level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnCrimeLevelChanged, int32, NewLevel);

UCLASS()
class GTAINDIA_API UHVPoliceMemorySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** DA_PoliceTuning from the game mode; falls back to the C++ defaults so nothing is ever null. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	const UHVPoliceTuning* GetTuning() const;

	void SetTuning(UHVPoliceTuning* InTuning) { Tuning = InTuning; }

	// --- Crimes (the player calls these) ---

	/** A punch landed / a shot was fired. Witnesses decide who saw it; cops may see or hear it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void NotifyCrime(AActor* Criminal, FVector Location, EHVCrimeType Type);

	/** Same, with the victim (Police v2 crime level: punching a cop is worse than punching a civilian). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void NotifyCrimeAgainst(AActor* Criminal, AActor* Victim, FVector Location, EHVCrimeType Type);

	/** The player killed / knocked out someone (AHVNPCCharacter::HandleDeath). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void NotifyKill(AActor* Killer, AActor* Victim);

	/** A cop was hit by the player: level 3 (fists) / 4 (gun) and every cop within AlertRadius joins the fight. */
	void ReportOfficerAttacked(AHVCop* Officer, AActor* Attacker, bool bWithGun);

	/** A punch SWING (hit or miss): scares a running / calling witness close by. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void NotifyThreat(AActor* Threatener, FVector Location);

	// --- Crime level (Police v2 ladder; not saved: a checkpoint restore starts calm, the description stays) ---

	/** 0 = calm .. 4. Drops one step every CrimeLevelDecayTime. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	int32 GetCrimeLevel() const;

	/** Dev menu: set the level as if a crime of that level just happened next to the player (cops nearby react). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void DebugCrimeAtPlayer(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void ResetCrimeLevel();

	// --- Dispatch (Police v2) ---

	/** A call came from Location (the booth): nearest free havaldar goes, else a backup spawns (cop cap permitting). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void DispatchTo(FVector Location);

	/** Spawns one backup havaldar at the AHVPoliceSpawnPoint closest to Near. Null at the cop cap / no spawn point. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	AHVCop* SpawnBackup(FVector Near);

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	int32 GetAliveCopCount() const;

	// --- Melee token (one cop swings at a time) ---

	bool TryTakeMeleeToken(AHVCopAIController* Cop);
	void ReleaseMeleeToken(AHVCopAIController* Cop);

	// --- Witness retry (Police v2) ---

	/** The caller died / was silenced: the next witness who SAW the crime calls instead (if any). */
	void HandleRunnerLost(UHVWitnessComponent* Lost);

	// --- Report ---

	/** A witness finished the call, or a cop saw a crime himself. Merges with an existing report (traits only add up).
	 *  bFromWitnessCall: true only for a witness's phone call. Only that kind can show the "police alerted" toast, and
	 *  only if the police were calm before it (no report, crime level 0, nobody chasing). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void ReportCrime(const FHVSuspectProfile& NewProfile, bool bFromWitnessCall = false);

	/** For the HUD while OnReportFiled broadcasts: should the "police alerted" toast show for THIS report? */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	bool ShouldAnnounceReport() const { return bAnnounceReport; }

	/** A cop has you in sight: he now knows your current look fully + where you are. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void UpdateProfileFromSighting(const FHVAppearance& Seen, FVector Location);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void ClearReport();

	/** Checkpoint load: puts the saved police memory back without barks / toasts. */
	void RestoreState(bool bInHasReport, const FHVSuspectProfile& InProfile, int32 InHeat);

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	bool HasReport() const { return bHasReport; }

	/** True only while RestoreState broadcasts (listeners skip barks / toasts). */
	bool IsRestoring() const { return bRestoring; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	const FHVSuspectProfile& GetProfile() const { return Profile; }

	/** 0 = clean, 1 = a report was filed (Phase 2 reads this for the raid size). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	int32 GetHeat() const { return Heat; }

	/** "Laal shirt, bina helmet" from the tuning asset's text pieces. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	FText GetProfileText() const;

	/** How well the player's CURRENT look matches the report (0..1). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	float GetPlayerMatchRatio() const;

	// --- Wanted state (HUD) ---

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	EHVWantedState GetWantedState() const { return WantedState; }

	/** HUD arrest bar: the highest arrest progress of all living cops (0..1). bArrested = a cop has you (hands up). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	float GetArrestProgress(bool& bArrested) const;

	/** Cops call this when their state changes; picks the hottest state. */
	void RecomputeWantedState();

	// --- Registry (witnesses / cops register in BeginPlay) ---

	void RegisterWitness(UHVWitnessComponent* Witness);
	void UnregisterWitness(UHVWitnessComponent* Witness);
	void RegisterCop(AHVCop* Cop);
	void UnregisterCop(AHVCop* Cop);

	TArray<UHVWitnessComponent*> GetWitnesses() const;
	TArray<AHVCop*> GetCops() const;

	/** True when no witness is mid-incident (cowering, running or calling). The checkpoint waits for this. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	bool IsIncidentSettled() const;

	/** Dev menu: every cop ignores the player (no engage, no arrest). */
	UPROPERTY(BlueprintReadWrite, Category = "Hafta|Police")
	bool bIgnorePlayer = false;

	/**
	 * Phase 2 raid (appended): the Phase 1b crime system is switched off. Crimes, kills, threats, reports and dispatches
	 * are ignored (no crime ladder, no witnesses, no backup havaldars). The raid cops have their own brain.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Hafta|Police")
	bool bCrimesSuspended = false;

	/** Dev menu: draw sight cones / traces (not in Shipping). */
	UPROPERTY(BlueprintReadWrite, Category = "Hafta|Police")
	bool bDebugDraw = false;

	// --- Events (BP: Event Dispatchers) ---

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnReportFiled OnReportFiled;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnProfileUpdated OnProfileUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnWantedStateChanged OnWantedStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnCrimeCommitted OnCrimeCommitted;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnThreat OnThreat;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnWitnessSilenced OnWitnessSilenced;

	/** Cops listen to this (Police v2): crime + victim + level. */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnPoliceCrime OnPoliceCrime;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnCrimeLevelChanged OnCrimeLevelChanged;

	/** Witnesses call this when they are silenced (HUD toast). */
	void BroadcastSilenced(UHVWitnessComponent* Witness);

private:
	void PickRunner(AActor* Criminal, FVector Location, EHVCrimeType Type);
	void SaveIfCheckpoint();
	/** Severity -> level: "again while still fresh" bumps a punch to 2, a police zone adds PoliceZoneBonus. Raises CrimeLevel. */
	int32 RaiseCrimeLevel(int32 Severity, const FVector& Location);
	void AlertCopsNear(const FVector& Location, float Radius, AActor* Target);

	int32 CrimeLevel = 0;
	float CrimeLevelTime = 0.f;

	/** Who saw the current incident + what each could describe (for the retry when the caller is lost). */
	struct FIncidentSeer
	{
		TWeakObjectPtr<UHVWitnessComponent> Witness;
		FHVSuspectProfile Snapshot;
	};
	TArray<FIncidentSeer> IncidentSeers;

	TArray<TWeakObjectPtr<AHVCopAIController>> MeleeHolders;

	UPROPERTY(Transient)
	TObjectPtr<UHVPoliceTuning> Tuning = nullptr;

	UPROPERTY(Transient)
	FHVSuspectProfile Profile;

	bool bHasReport = false;
	bool bAnnounceReport = false; // see ShouldAnnounceReport()
	bool bRestoring = false;
	int32 Heat = 0;
	EHVWantedState WantedState = EHVWantedState::None;

	TArray<TWeakObjectPtr<UHVWitnessComponent>> Witnesses;
	TArray<TWeakObjectPtr<AHVCop>> Cops;
};
