#include "Police/HVPoliceMemorySubsystem.h"

#include "Core/HVGameMode.h"
#include "Core/HVSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVCop.h"
#include "Police/HVCopAIController.h"
#include "Police/HVPoliceActors.h"
#include "Police/HVPoliceTuning.h"
#include "Police/HVWitnessComponent.h"

const UHVPoliceTuning* UHVPoliceMemorySubsystem::GetTuning() const
{
	if (Tuning)
	{
		return Tuning;
	}
	// The game mode hands its asset over in StartPlay; before that (or with none set) use the C++ defaults.
	if (const AHVGameMode* GM = GetWorld() ? Cast<AHVGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
	{
		if (GM->PoliceTuning)
		{
			return GM->PoliceTuning;
		}
	}
	return GetDefault<UHVPoliceTuning>();
}

// ------------------------------------------------------------------ crimes

void UHVPoliceMemorySubsystem::NotifyCrime(AActor* Criminal, FVector Location, EHVCrimeType Type)
{
	NotifyCrimeAgainst(Criminal, nullptr, Location, Type);
}

void UHVPoliceMemorySubsystem::NotifyCrimeAgainst(AActor* Criminal, AActor* Victim, FVector Location, EHVCrimeType Type)
{
	if (!Criminal || bCrimesSuspended) // Phase 2 raid: the 1b crime ladder is off
	{
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	int32 Severity = Type == EHVCrimeType::Gunshot ? T->SeverityGunshot : T->SeverityPunchCivilian;
	if (Cast<AHVCop>(Victim))
	{
		Severity = FMath::Max(Severity, Type == EHVCrimeType::Gunshot ? T->SeverityShootOfficer : T->SeverityHitOfficer);
	}
	const int32 Level = RaiseCrimeLevel(Severity, Location);
	PickRunner(Criminal, Location, Type);
	OnCrimeCommitted.Broadcast(Criminal, Location, Type);
	OnPoliceCrime.Broadcast(Criminal, Victim, Location, Type, Level); // cops listen (they may see or hear it)
}

void UHVPoliceMemorySubsystem::NotifyKill(AActor* Killer, AActor* Victim)
{
	if (!Killer || !Victim || bCrimesSuspended) // Phase 2 raid: killing raid cops is not a 1b crime
	{
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	const bool bCop = Cast<AHVCop>(Victim) != nullptr;
	const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(Killer);
	const EHVCrimeType Type = (Player && Player->HasGunEquipped()) ? EHVCrimeType::Gunshot : EHVCrimeType::Melee;
	const int32 Level = RaiseCrimeLevel(bCop ? T->SeverityShootOfficer : T->SeverityKillCivilian, Victim->GetActorLocation());
	OnPoliceCrime.Broadcast(Killer, Victim, Victim->GetActorLocation(), Type, Level);
	if (bCop)
	{
		AlertCopsNear(Victim->GetActorLocation(), T->AlertRadius, Killer);
	}
}

void UHVPoliceMemorySubsystem::ReportOfficerAttacked(AHVCop* Officer, AActor* Attacker, bool bWithGun)
{
	if (!Officer || !Attacker || bIgnorePlayer || bCrimesSuspended)
	{
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	RaiseCrimeLevel(bWithGun ? T->SeverityShootOfficer : T->SeverityHitOfficer, Officer->GetActorLocation());
	if (const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(Attacker))
	{
		UpdateProfileFromSighting(Player->GetAppearance(), Player->GetActorLocation()); // he saw who hit him
	}
	// "Backup!": the officer and every cop around him fight (user point 2B).
	AlertCopsNear(Officer->GetActorLocation(), T->AlertRadius, Attacker);
}

void UHVPoliceMemorySubsystem::AlertCopsNear(const FVector& Location, float Radius, AActor* Target)
{
	for (AHVCop* Cop : GetCops())
	{
		if (Cop->IsDead() || FVector::Dist(Cop->GetActorLocation(), Location) > Radius)
		{
			continue;
		}
		if (AHVCopAIController* AI = Cop->GetCopController())
		{
			AI->EnterCombat(Target);
		}
	}
}

// ------------------------------------------------------------------ crime level

int32 UHVPoliceMemorySubsystem::GetCrimeLevel() const
{
	if (CrimeLevel <= 0 || !GetWorld())
	{
		return 0;
	}
	const float Decay = FMath::Max(1.f, GetTuning()->CrimeLevelDecayTime);
	const int32 Steps = FMath::FloorToInt((GetWorld()->GetTimeSeconds() - CrimeLevelTime) / Decay);
	return FMath::Max(0, CrimeLevel - Steps);
}

int32 UHVPoliceMemorySubsystem::RaiseCrimeLevel(int32 Severity, const FVector& Location)
{
	const UHVPoliceTuning* T = GetTuning();
	const int32 Current = GetCrimeLevel();
	int32 Level = Severity;
	if (Severity <= T->SeverityPunchCivilian && Current >= 1)
	{
		Level = FMath::Max(Level, T->SeverityKillCivilian); // again while the last one is still fresh
	}
	if (AHVPoliceZone::IsInAnyZone(GetWorld(), Location))
	{
		Level += T->PoliceZoneBonus; // right in front of the chowki
	}
	Level = FMath::Clamp(Level, 1, 4);
	if (Level >= Current)
	{
		const bool bChanged = Level != CrimeLevel || Current != CrimeLevel;
		CrimeLevel = Level;
		CrimeLevelTime = GetWorld()->GetTimeSeconds();
		if (bChanged)
		{
			OnCrimeLevelChanged.Broadcast(Level);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("HVPolice: crime severity %d -> level %d (now %d)"), Severity, Level, GetCrimeLevel());
	return Level;
}

void UHVPoliceMemorySubsystem::ResetCrimeLevel()
{
	CrimeLevel = 0;
	OnCrimeLevelChanged.Broadcast(0);
}

void UHVPoliceMemorySubsystem::DebugCrimeAtPlayer(int32 Level)
{
	AActor* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	Level = FMath::Clamp(Level, 1, 4);
	CrimeLevel = Level;
	CrimeLevelTime = GetWorld()->GetTimeSeconds();
	OnCrimeLevelChanged.Broadcast(Level);
	OnPoliceCrime.Broadcast(Player, nullptr, Player->GetActorLocation(), EHVCrimeType::Melee, Level);
}

// ------------------------------------------------------------------ dispatch

int32 UHVPoliceMemorySubsystem::GetAliveCopCount() const
{
	int32 Count = 0;
	for (const AHVCop* Cop : GetCops())
	{
		Count += Cop->IsDead() ? 0 : 1;
	}
	return Count;
}

void UHVPoliceMemorySubsystem::DispatchTo(FVector Location)
{
	if (bCrimesSuspended)
	{
		return; // Phase 2 raid: no 1b dispatch
	}
	const UHVPoliceTuning* T = GetTuning();
	auto FindNearest = [&](bool bHavaldarOnly, float MaxDistance) -> AHVCopAIController*
	{
		AHVCopAIController* Best = nullptr;
		float BestDist = MaxDistance;
		for (AHVCop* Cop : GetCops())
		{
			AHVCopAIController* AI = Cop->GetCopController();
			if (!AI || !AI->IsFreeForDispatch() || (bHavaldarOnly && Cop->CopRole != EHVCopRole::Havaldar))
			{
				continue;
			}
			const float D = FVector::Dist(Cop->GetActorLocation(), Location);
			if (D <= BestDist)
			{
				BestDist = D;
				Best = AI;
			}
		}
		return Best;
	};

	// 1) A free havaldar near the booth (user point 1).
	AHVCopAIController* Chosen = FindNearest(true, T->DispatchRadius);
	// 2) Nobody near: a backup havaldar from the chowki spawn point (cop cap permitting).
	if (!Chosen)
	{
		if (AHVCop* Backup = SpawnBackup(Location))
		{
			if (AHVCopAIController* AI = Backup->GetCopController())
			{
				AI->Dispatch(Location);
			}
			UE_LOG(LogTemp, Log, TEXT("HVPolice: dispatch -> backup %s"), *Backup->GetName());
			return;
		}
		// 3) At the cap (or no spawn point): the nearest free cop of any role, any distance.
		Chosen = FindNearest(false, BIG_NUMBER);
	}
	if (Chosen)
	{
		UE_LOG(LogTemp, Log, TEXT("HVPolice: dispatch -> %s"), *GetNameSafe(Chosen->GetPawn()));
		Chosen->Dispatch(Location);
	}
}

AHVCop* UHVPoliceMemorySubsystem::SpawnBackup(FVector Near)
{
	UWorld* World = GetWorld();
	const UHVPoliceTuning* T = GetTuning();
	if (!World || bCrimesSuspended || GetAliveCopCount() >= T->MaxCops) // raid: no 1b backup havaldars
	{
		return nullptr;
	}
	const AHVPoliceSpawnPoint* Spawn = AHVPoliceSpawnPoint::FindClosest(World, Near);
	if (!Spawn)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVPolice: no AHVPoliceSpawnPoint in the level - no backup"));
		return nullptr;
	}
	// A spawner actor decides the class + route itself (its backup values, else the havaldar's). BP equivalent: Cast to
	// the spawner, then "Spawn Backup Cop".
	if (AHVPoliceSpawner* Spawner = const_cast<AHVPoliceSpawner*>(Cast<AHVPoliceSpawner>(Spawn)))
	{
		if (AHVCop* FromSpawner = Spawner->SpawnBackupCop())
		{
			UE_LOG(LogTemp, Log, TEXT("HVPolice: backup %s spawned by %s (%d cops alive)"), *FromSpawner->GetName(), *Spawner->GetName(), GetAliveCopCount());
			return FromSpawner;
		}
		// No class on the spawner: fall through to the old rule below.
	}
	// Class + route: from the tuning, else copied from a placed havaldar (levels without a spawner).
	const AHVCop* Template = nullptr;
	for (const AHVCop* Cop : GetCops())
	{
		if (Cop->CopRole == EHVCopRole::Havaldar && !Cop->bIsBackup)
		{
			Template = Cop;
			break;
		}
	}
	UClass* Class = T->BackupClass ? T->BackupClass.Get() : (Template ? Template->GetClass() : nullptr);
	if (!Class)
	{
		return nullptr;
	}
	// BP equivalent: "Spawn Actor from Class" (deferred, so variables are set before BeginPlay).
	AHVCop* Cop = World->SpawnActorDeferred<AHVCop>(Class, Spawn->GetActorTransform(), nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Cop)
	{
		return nullptr;
	}
	Cop->bIsBackup = true;
	Cop->CopRole = EHVCopRole::Havaldar;
	if (Template)
	{
		Cop->PatrolRoute = Template->PatrolRoute;
	}
	Cop->FinishSpawning(Spawn->GetActorTransform());
	UE_LOG(LogTemp, Log, TEXT("HVPolice: backup %s spawned (%d cops alive)"), *Cop->GetName(), GetAliveCopCount());
	return Cop;
}

// ------------------------------------------------------------------ melee token

bool UHVPoliceMemorySubsystem::TryTakeMeleeToken(AHVCopAIController* Cop)
{
	MeleeHolders.RemoveAll([](const TWeakObjectPtr<AHVCopAIController>& Weak)
	{
		const AHVCop* Pawn = Weak.IsValid() ? Cast<AHVCop>(Weak->GetPawn()) : nullptr;
		return !Pawn || Pawn->IsDead();
	});
	if (MeleeHolders.Contains(Cop))
	{
		return true;
	}
	if (MeleeHolders.Num() < GetTuning()->MaxMeleeAttackers)
	{
		MeleeHolders.Add(Cop);
		return true;
	}
	return false;
}

void UHVPoliceMemorySubsystem::ReleaseMeleeToken(AHVCopAIController* Cop)
{
	MeleeHolders.Remove(Cop);
}

// ------------------------------------------------------------------ witness retry

void UHVPoliceMemorySubsystem::HandleRunnerLost(UHVWitnessComponent* Lost)
{
	IncidentSeers.RemoveAll([Lost](const FIncidentSeer& S) { return !S.Witness.IsValid() || S.Witness.Get() == Lost; });
	if (!GetTuning()->bRetryCallWhenRunnerLost)
	{
		return;
	}
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Witnesses)
	{
		if (Weak.IsValid() && Weak.Get() != Lost && Weak->IsRunner())
		{
			return; // someone is already calling
		}
	}
	// The best describer first (most known traits = was the closest).
	IncidentSeers.Sort([](const FIncidentSeer& A, const FIncidentSeer& B)
	{
		auto Traits = [](const FHVSuspectProfile& P) { return int32(P.bShirtKnown) + int32(P.bHeadgearKnown) + int32(P.bFaceKnown); };
		return Traits(A.Snapshot) > Traits(B.Snapshot);
	});
	for (int32 i = 0; i < IncidentSeers.Num(); ++i)
	{
		UHVWitnessComponent* W = IncidentSeers[i].Witness.Get();
		if (W && W->CanRetryCall())
		{
			const FHVSuspectProfile Snapshot = IncidentSeers[i].Snapshot;
			IncidentSeers.RemoveAt(i);
			UE_LOG(LogTemp, Log, TEXT("HVPolice: caller lost - %s calls instead"), *GetNameSafe(W->GetOwner()));
			W->StartAsRetryRunner(Snapshot);
			return;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("HVPolice: caller lost - nobody else saw it, no report"));
}

void UHVPoliceMemorySubsystem::PickRunner(AActor* Criminal, FVector Location, EHVCrimeType Type)
{
	// Only ONE witness runs to the phone, and only his snapshot is reported (plan 6.10): the closest one who SAW it
	// (a witness who only heard a shot reports with no description). Everyone else who noticed cowers and flees.
	bool bRunnerActive = false;
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Witnesses)
	{
		if (Weak.IsValid() && Weak->IsRunner())
		{
			bRunnerActive = true;
		}
	}

	struct FNoticed { UHVWitnessComponent* Witness; float Distance; bool bSaw; };
	TArray<FNoticed> Noticed;
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Witnesses)
	{
		UHVWitnessComponent* W = Weak.Get();
		if (!W || !W->CanTakeIncident())
		{
			continue;
		}
		float Distance = 0.f;
		bool bSaw = false;
		if (W->PerceiveCrime(Criminal, Location, Type, Distance, bSaw))
		{
			Noticed.Add({ W, Distance, bSaw });
		}
	}
	if (Noticed.Num() == 0)
	{
		return;
	}
	// Remember everyone who SAW it with what they could describe (a retry caller if the runner is lost).
	if (!bRunnerActive)
	{
		IncidentSeers.Reset();
	}
	for (const FNoticed& N : Noticed)
	{
		if (N.bSaw)
		{
			IncidentSeers.RemoveAll([&N](const FIncidentSeer& S) { return S.Witness.Get() == N.Witness; });
			IncidentSeers.Add({ N.Witness, N.Witness->BuildSnapshot(Criminal, Location, N.Distance, true) });
		}
	}
	// Seers first, then by distance. BP equivalent: "Sort" with a custom predicate.
	Noticed.Sort([](const FNoticed& A, const FNoticed& B)
	{
		if (A.bSaw != B.bSaw)
		{
			return A.bSaw;
		}
		return A.Distance < B.Distance;
	});

	for (int32 Index = 0; Index < Noticed.Num(); ++Index)
	{
		const FNoticed& N = Noticed[Index];
		if (Index == 0 && !bRunnerActive)
		{
			N.Witness->StartAsRunner(N.Witness->BuildSnapshot(Criminal, Location, N.Distance, N.bSaw), Index == 0);
		}
		else
		{
			N.Witness->StartAsBystander(Index == 0 && bRunnerActive);
		}
	}
}

void UHVPoliceMemorySubsystem::NotifyThreat(AActor* Threatener, FVector Location)
{
	if (bCrimesSuspended)
	{
		return; // Phase 2 raid
	}
	OnThreat.Broadcast(Threatener, Location);
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Witnesses)
	{
		if (Weak.IsValid())
		{
			Weak->HandleThreat(Location);
		}
	}
}

void UHVPoliceMemorySubsystem::BroadcastSilenced(UHVWitnessComponent* Witness)
{
	OnWitnessSilenced.Broadcast(Witness);
}

// ------------------------------------------------------------------ report

void UHVPoliceMemorySubsystem::ReportCrime(const FHVSuspectProfile& NewProfile, bool bFromWitnessCall)
{
	if (bCrimesSuspended)
	{
		return; // Phase 2 raid: the report from Phase 1 is kept, nothing new is added
	}
	const bool bFirst = !bHasReport;
	// The toast only tells you news: a witness phoned, and the police were calm (no report, crime level 0, no cop chasing
	// or searching). If they already know, or a cop heard / saw it himself, there is nothing to announce.
	bAnnounceReport = bFirst && bFromWitnessCall && GetCrimeLevel() == 0 && WantedState == EHVWantedState::None;
	if (bFirst)
	{
		Profile = NewProfile;
	}
	else
	{
		// A second report only ADDS knowledge; a newly known trait takes the new value.
		if (NewProfile.bShirtKnown) { Profile.bShirtKnown = true; Profile.Seen.ShirtColor = NewProfile.Seen.ShirtColor; }
		if (NewProfile.bHeadgearKnown) { Profile.bHeadgearKnown = true; Profile.Seen.Headgear = NewProfile.Seen.Headgear; }
		if (NewProfile.bFaceKnown) { Profile.bFaceKnown = true; Profile.Seen.bFaceCovered = NewProfile.Seen.bFaceCovered; }
		Profile.LastSeenLocation = NewProfile.LastSeenLocation;
		Profile.ReportTime = NewProfile.ReportTime;
	}
	bHasReport = true;
	Heat = 1;
	UE_LOG(LogTemp, Log, TEXT("HVPolice: report %s -> %s"), bFirst ? TEXT("filed") : TEXT("updated"), *GetProfileText().ToString());
	if (bFirst)
	{
		OnReportFiled.Broadcast(Profile);
	}
	OnProfileUpdated.Broadcast(Profile);
	RecomputeWantedState();
	SaveIfCheckpoint();
}

void UHVPoliceMemorySubsystem::UpdateProfileFromSighting(const FHVAppearance& Seen, FVector Location)
{
	const bool bChanged = !bHasReport || !Profile.bShirtKnown || !Profile.bHeadgearKnown || !Profile.bFaceKnown
		|| Profile.Seen.ShirtColor != Seen.ShirtColor || Profile.Seen.Headgear != Seen.Headgear || Profile.Seen.bFaceCovered != Seen.bFaceCovered;
	Profile.LastSeenLocation = Location;
	if (!bChanged)
	{
		return; // only the location moved: no broadcast spam at 10 Hz
	}
	FHVSuspectProfile Full;
	Full.Seen = Seen;
	Full.bShirtKnown = Full.bHeadgearKnown = Full.bFaceKnown = true;
	Full.LastSeenLocation = Location;
	Full.ReportTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	// A cop who has you in sight knows exactly what you wear now (overwrites, not merges).
	const bool bFirst = !bHasReport;
	bAnnounceReport = false; // a cop saw you himself: he is the news, not a phone call
	Profile = Full;
	bHasReport = true;
	Heat = 1;
	if (bFirst)
	{
		OnReportFiled.Broadcast(Profile);
	}
	OnProfileUpdated.Broadcast(Profile);
	RecomputeWantedState();
	SaveIfCheckpoint();
}

void UHVPoliceMemorySubsystem::ClearReport()
{
	bHasReport = false;
	Heat = 0;
	Profile = FHVSuspectProfile();
	OnProfileUpdated.Broadcast(Profile);
	RecomputeWantedState();
	SaveIfCheckpoint();
}

void UHVPoliceMemorySubsystem::RestoreState(bool bInHasReport, const FHVSuspectProfile& InProfile, int32 InHeat)
{
	bHasReport = bInHasReport;
	bAnnounceReport = false;
	Profile = InProfile;
	Heat = InHeat;
	bRestoring = true;
	if (bHasReport)
	{
		OnReportFiled.Broadcast(Profile); // cops leave the chowki (silently: IsRestoring)
	}
	OnProfileUpdated.Broadcast(Profile);
	bRestoring = false;
	RecomputeWantedState();
}

void UHVPoliceMemorySubsystem::SaveIfCheckpoint()
{
	// The checkpoint keeps what the police know, so an arrest never erases a report (RDR2 logic).
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UHVSaveSubsystem* Save = GI->GetSubsystem<UHVSaveSubsystem>())
		{
			Save->RefreshPoliceState(GetWorld());
		}
	}
}

FText UHVPoliceMemorySubsystem::GetProfileText() const
{
	return bHasReport ? GetTuning()->DescribeProfile(Profile) : FText::GetEmpty();
}

float UHVPoliceMemorySubsystem::GetPlayerMatchRatio() const
{
	const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	return (bHasReport && Player) ? UHVTypesLibrary::MatchRatio(Profile, Player->GetAppearance()) : 0.f;
}

// ------------------------------------------------------------------ wanted state

void UHVPoliceMemorySubsystem::RecomputeWantedState()
{
	EHVWantedState NewState = bHasReport ? EHVWantedState::Reported : EHVWantedState::None;
	auto Rank = [](EHVWantedState S)
	{
		switch (S)
		{
		case EHVWantedState::Chase: return 4;
		case EHVWantedState::Searching: return 3;
		case EHVWantedState::Suspicious: return 2;
		case EHVWantedState::Reported: return 1;
		default: return 0;
		}
	};
	for (const TWeakObjectPtr<AHVCop>& Weak : Cops)
	{
		const AHVCopAIController* AI = Weak.IsValid() ? Weak->GetCopController() : nullptr;
		if (!AI)
		{
			continue;
		}
		const EHVWantedState CopState = AI->GetWantedContribution();
		if (Rank(CopState) > Rank(NewState))
		{
			NewState = CopState;
		}
	}
	if (NewState != WantedState)
	{
		WantedState = NewState;
		OnWantedStateChanged.Broadcast(WantedState);
	}
}

// ------------------------------------------------------------------ registry

void UHVPoliceMemorySubsystem::RegisterWitness(UHVWitnessComponent* Witness)
{
	Witnesses.AddUnique(Witness);
}

void UHVPoliceMemorySubsystem::UnregisterWitness(UHVWitnessComponent* Witness)
{
	Witnesses.Remove(Witness);
}

void UHVPoliceMemorySubsystem::RegisterCop(AHVCop* Cop)
{
	Cops.AddUnique(Cop);
}

void UHVPoliceMemorySubsystem::UnregisterCop(AHVCop* Cop)
{
	Cops.Remove(Cop);
	RecomputeWantedState();
}

TArray<UHVWitnessComponent*> UHVPoliceMemorySubsystem::GetWitnesses() const
{
	TArray<UHVWitnessComponent*> Out;
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Witnesses)
	{
		if (Weak.IsValid())
		{
			Out.Add(Weak.Get());
		}
	}
	return Out;
}

TArray<AHVCop*> UHVPoliceMemorySubsystem::GetCops() const
{
	TArray<AHVCop*> Out;
	for (const TWeakObjectPtr<AHVCop>& Weak : Cops)
	{
		if (Weak.IsValid())
		{
			Out.Add(Weak.Get());
		}
	}
	return Out;
}

float UHVPoliceMemorySubsystem::GetArrestProgress(bool& bArrested) const
{
	// Several cops: show the one closest to cuffing you. BP equivalent: ForEach cop -> Max.
	bArrested = false;
	float Best = 0.f;
	for (const TWeakObjectPtr<AHVCop>& Weak : Cops)
	{
		const AHVCop* Cop = Weak.Get();
		const AHVCopAIController* AI = Cop && !Cop->IsDead() ? Cast<AHVCopAIController>(Cop->GetController()) : nullptr;
		if (!AI)
		{
			continue;
		}
		bArrested |= AI->GetCopState() == EHVCopState::Arresting;
		Best = FMath::Max(Best, AI->GetArrestProgress());
	}
	return Best;
}

bool UHVPoliceMemorySubsystem::IsIncidentSettled() const
{
	for (const TWeakObjectPtr<UHVWitnessComponent>& Weak : Witnesses)
	{
		if (Weak.IsValid() && Weak->IsBusy())
		{
			return false;
		}
	}
	return true;
}
