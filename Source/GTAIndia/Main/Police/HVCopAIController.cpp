#include "Police/HVCopAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVWeaponBase.h"
#include "CollisionQueryParams.h"
#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Cover/HVShooterBrainComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVCop.h"
#include "Police/HVCopBehaviorTree.h"
#include "Police/HVPoliceActors.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "Police/HVPoliceTuning.h"
#include "TimerManager.h"

namespace HVCopBarks
{
	inline FName LeaveChowki() { return TEXT("Cop_LeaveChowki"); }
	inline FName Suspicious() { return TEXT("Cop_Suspicious"); }
	inline FName SeenCrime() { return TEXT("Cop_SeenCrime"); }
	inline FName Bribed() { return TEXT("Cop_Bribed"); }
	inline FName NoMoney() { return TEXT("Cop_NoMoney"); }
	inline FName Warn1() { return TEXT("Cop_Warn1"); }
	inline FName Warn2() { return TEXT("Cop_Warn2"); }
	inline FName IgnoredCall() { return TEXT("Cop_IgnoredCall"); }
	inline FName Takedown() { return TEXT("Cop_Takedown"); }
	inline FName Chase() { return TEXT("Cop_Chase"); }
	inline FName Search() { return TEXT("Cop_Search"); }
	inline FName GiveUp() { return TEXT("Cop_GiveUp"); }
	inline FName Arrest() { return TEXT("Cop_Arrest"); }
	// Police v2
	inline FName Shout() { return TEXT("Cop_Shout"); }
	inline FName Dispatch() { return TEXT("Cop_Dispatch"); }
	inline FName Combat() { return TEXT("Cop_Combat"); }
	inline FName DrawGun() { return TEXT("Cop_DrawGun"); }
	inline FName OfficerHit() { return TEXT("Cop_OfficerHit"); }
}

AHVCopAIController::AHVCopAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) // passes the crowd path-following component up (AHVNPCAIController)
{
	PrimaryActorTick.bCanEverTick = true; // AAIController ticks path following + the BT component (smart tick scheduling)
}

// ------------------------------------------------------------------ setup

void AHVCopAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	UWorld* World = GetWorld();
	if (UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		// BP equivalent: "Bind Event to On Report Filed / On Police Crime".
		Police->OnReportFiled.AddUniqueDynamic(this, &AHVCopAIController::HandleReportFiled);
		Police->OnPoliceCrime.AddUniqueDynamic(this, &AHVCopAIController::HandlePoliceCrime);
	}
	if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
	{
		Mission->OnEventPosted.AddUniqueDynamic(this, &AHVCopAIController::HandleMissionEvent);
	}
	if (UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>())
	{
		Dialogue->OnDialogueEnded.AddUniqueDynamic(this, &AHVCopAIController::HandleDialogueEnded);
	}
	// Start the tree a moment later: a placed pawn is possessed BEFORE its BeginPlay (post / personality not set yet),
	// and a random delay spreads several cops over different frames.
	World->GetTimerManager().SetTimer(StartTimer, this, &AHVCopAIController::StartBrain, FMath::FRandRange(0.05f, 0.3f), false);
}

void AHVCopAIController::StartBrain()
{
	AHVCop* Cop = GetCop();
	if (!Cop || Cop->IsDead())
	{
		return;
	}
	UBehaviorTree* Tree = Cop->BehaviorTree;
	if (Tree && !UHVCopBehaviorTreeLibrary::IsCopTreeValid(Tree))
	{
		// BT_Cop lost its nodes (opened + saved in the BT editor). Run the built-in tree instead of a frozen cop.
		// Fix the asset: run Content/Main/Python/rebuild_cop_tree.py.
		UE_LOG(LogTemp, Warning, TEXT("HVCop %s: %s has no action tasks (re-saved in the BT editor?) - using the built-in tree. Run rebuild_cop_tree.py."),
			*Cop->GetName(), *Tree->GetName());
		Tree = nullptr;
	}
	if (!Tree)
	{
		Tree = UHVCopBehaviorTreeLibrary::CreateTransientCopTree(this); // same branches as BT_Cop
	}
	// BP equivalent: "Run Behavior Tree" (also sets up the Blackboard from the tree's asset).
	RunBehaviorTree(Tree);

	// A spawned backup was already dispatched before the tree ran: keep that. Otherwise the home state (a checkpoint
	// load may already have a report -> Patrol).
	const bool bKeepRouteLeg = State == EHVCopState::Responding && bRouteLeg; // SetState clears it
	SetState(State == EHVCopState::Responding ? EHVCopState::Responding : GetHomeState());
	bRouteLeg = bKeepRouteLeg;
}

void AHVCopAIController::OnUnPossess()
{
	// The world can already be going away (level restart): every pointer is checked.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StartTimer);
		if (UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
		{
			Police->ReleaseMeleeToken(this);
		}
		ShooterBrain->StopFight(); // free his cover point + peek token
	}
	Super::OnUnPossess();
}

void AHVCopAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StartTimer);
		World->GetTimerManager().ClearTimer(ArrestTimer);
		if (UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
		{
			Police->OnReportFiled.RemoveAll(this);
			Police->OnPoliceCrime.RemoveAll(this);
			Police->ReleaseMeleeToken(this);
		}
		if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
		{
			Mission->OnEventPosted.RemoveAll(this);
		}
		if (UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>())
		{
			Dialogue->OnDialogueEnded.RemoveAll(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

AHVCop* AHVCopAIController::GetCop() const
{
	return Cast<AHVCop>(GetPawn());
}

AHVPlayerCharacter* AHVCopAIController::GetPlayer() const
{
	return Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

const UHVPoliceTuning* AHVCopAIController::GetTuning() const
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	return Police ? Police->GetTuning() : GetDefault<UHVPoliceTuning>();
}

float AHVCopAIController::StateTime() const
{
	return GetWorld()->GetTimeSeconds() - StateStartTime;
}

float AHVCopAIController::PlayerDistance() const
{
	const AHVPlayerCharacter* Player = GetPlayer();
	const APawn* Me = GetPawn();
	return (Player && Me) ? FVector::Dist2D(Player->GetActorLocation(), Me->GetActorLocation()) : BIG_NUMBER;
}

float AHVCopAIController::PlayerSpeed() const
{
	const AHVPlayerCharacter* Player = GetPlayer();
	return Player ? Player->GetVelocity().Size2D() : 0.f;
}

bool AHVCopAIController::IsPlayerBusyElsewhere() const
{
	// Another dialogue (Bhai, Gupta) is open and it isn't ours: don't count anything against the player.
	const UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	return Dialogue && Dialogue->IsDialogueActive() && State != EHVCopState::Questioning;
}

// ------------------------------------------------------------------ state

void AHVCopAIController::SetState(EHVCopState NewState)
{
	const EHVCopState Old = State;
	State = NewState;
	bInvestigating = false; // only the booth -> last-seen search sets it (TickSearch)
	bRouteLeg = false;      // only Dispatch starts it (after its SetState)
	StateStartTime = GetWorld()->GetTimeSeconds();
	LastMoveRequestTime = -1000.f;
	ArrestHold = 0.f;
	if ((Old == EHVCopState::Combat || Old == EHVCopState::Chase) && NewState != EHVCopState::Combat && NewState != EHVCopState::Chase
		&& NewState != EHVCopState::Arresting)
	{
		LeaveFight();
	}
	// The Behavior Tree reacts to this key (observer aborts). BP equivalent: "Set Blackboard Value as Enum".
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValue<UBlackboardKeyType_Enum>(HVCopKeys::CopMode(), static_cast<uint8>(NewState));
	}
	UE_LOG(LogTemp, Log, TEXT("HVCop %s: state %s, strikes %d"), *GetNameSafe(GetPawn()), *UEnum::GetValueAsString(NewState), Strikes);
	OnCopStateChanged.Broadcast(State, Strikes);
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->RecomputeWantedState();
	}
}

EHVCopState AHVCopAIController::GetHomeState() const
{
	const AHVCop* Cop = GetCop();
	if (Cop && Cop->CopRole == EHVCopRole::Guard)
	{
		return EHVCopState::Guarding;
	}
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	// Patrol once there is a report, always for a backup, and from the start when "Patrol Before Report" is on.
	const bool bPatrol = (Police && Police->HasReport()) || (Cop && (Cop->bIsBackup || Cop->bPatrolBeforeReport));
	return bPatrol ? EHVCopState::Patrol : EHVCopState::AtChowki;
}

EHVWantedState AHVCopAIController::GetWantedContribution() const
{
	switch (State)
	{
	case EHVCopState::Suspicious:
	case EHVCopState::Questioning:
	case EHVCopState::Watching:
		return EHVWantedState::Suspicious;
	case EHVCopState::Chase:
	case EHVCopState::Combat:
	case EHVCopState::Arresting:
		return EHVWantedState::Chase;
	case EHVCopState::Search:
		return EHVWantedState::Searching;
	default:
		return EHVWantedState::None;
	}
}

void AHVCopAIController::DebugForceState(EHVCopState NewState)
{
	switch (NewState)
	{
	case EHVCopState::Chase:
		BeginTakedown();
		break;
	case EHVCopState::Combat:
		EnterCombat(GetPlayer());
		break;
	case EHVCopState::Suspicious:
		Bark(HVCopBarks::Suspicious());
		CallDistance = PlayerDistance();
		SetState(EHVCopState::Suspicious);
		break;
	case EHVCopState::Search:
		if (const AHVPlayerCharacter* Player = GetPlayer())
		{
			SearchSpot = Player->GetActorLocation();
		}
		bReachedSearchSpot = false;
		SetState(EHVCopState::Search);
		break;
	default:
		SetState(NewState);
		break;
	}
}

bool AHVCopAIController::IsFreeForDispatch() const
{
	const AHVCop* Cop = GetCop();
	return Cop && !Cop->IsDead() && (State == EHVCopState::AtChowki || State == EHVCopState::Patrol
		|| State == EHVCopState::Guarding || State == EHVCopState::Bribed);
}

void AHVCopAIController::Dispatch(const FVector& Location)
{
	SearchSpot = Location;
	bReachedSearchSpot = false;
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (!Police || !Police->IsRestoring())
	{
		Bark(HVCopBarks::Dispatch());
	}
	SetState(EHVCopState::Responding);
	TryStartRouteLeg(Location); // after SetState: run along his route if it leads to the call
}

int32 AHVCopAIController::ClosestWaypoint(const FVector& Location, float& OutDist) const
{
	int32 Best = INDEX_NONE;
	float BestSq = BIG_NUMBER;
	for (int32 i = 0; i < RouteWaypoints.Num(); ++i)
	{
		const float D = FVector::DistSquared2D(RouteWaypoints[i], Location);
		if (D < BestSq)
		{
			BestSq = D;
			Best = i;
		}
	}
	OutDist = Best == INDEX_NONE ? BIG_NUMBER : FMath::Sqrt(BestSq);
	return Best;
}

void AHVCopAIController::TryStartRouteLeg(const FVector& Destination)
{
	bRouteLeg = false;
	const AHVCop* Cop = GetCop();
	const float MaxGap = Cop && Cop->PatrolRoute ? Cop->PatrolRoute->UseForCallsWithin : 0.f;
	if (MaxGap <= 0.f)
	{
		return; // no route, or the route says "calls go straight"
	}
	BuildRouteWaypoints();
	float FromCop = 0.f;
	float FromCall = 0.f;
	const int32 Start = ClosestWaypoint(Cop->GetActorLocation(), FromCop);
	const int32 End = ClosestWaypoint(Destination, FromCall);
	// Only when the route really connects him to the call: it starts near him and passes near the call.
	if (Start == INDEX_NONE || End == INDEX_NONE || Start == End || FromCop > MaxGap || FromCall > MaxGap)
	{
		return;
	}
	bRouteLeg = true;
	RouteLegIndex = Start;
	RouteLegEnd = End;
	LastMoveRequestTime = -1000.f;
}

// ------------------------------------------------------------------ strikes + crime ladder

bool AHVCopAIController::ShouldTakedown() const
{
	const UHVPoliceTuning* T = GetTuning();
	if (Strikes >= T->TakedownStrikes)
	{
		return true;
	}
	if (Strikes == T->TakedownStrikes - 1)
	{
		const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
		const bool bFullMatch = Police && Police->GetPlayerMatchRatio() >= T->ChaseRatio;
		return FMath::FRand() < (bFullMatch ? T->EarlyTakedownChanceFullMatch : T->EarlyTakedownChance);
	}
	return false;
}

void AHVCopAIController::Violation(EHVCopViolation Reason)
{
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if ((Police && Police->bIgnorePlayer) || State == EHVCopState::Chase || State == EHVCopState::Combat || State == EHVCopState::Arresting)
	{
		return;
	}
	++Strikes;
	UE_LOG(LogTemp, Log, TEXT("HVCop: violation %s -> strike %d"), *UEnum::GetValueAsString(Reason), Strikes);
	if (ShouldTakedown())
	{
		BeginTakedown();
		return;
	}
	switch (Reason)
	{
	case EHVCopViolation::Sighting:
	case EHVCopViolation::Crime:
		// Walk up and question you (again).
		Bark(Reason == EHVCopViolation::Crime ? HVCopBarks::SeenCrime() : HVCopBarks::Suspicious());
		CallDistance = PlayerDistance();
		bDialogueStarted = false;
		SetState(EHVCopState::Suspicious);
		break;
	case EHVCopViolation::IgnoredCall:
		Bark(HVCopBarks::IgnoredCall());
		CooldownUntil = GetWorld()->GetTimeSeconds() + GetTuning()->ReengageCooldown;
		SetState(GetHomeState());
		break;
	case EHVCopViolation::RanAway:
		EndEngagementWithWarning();
		break;
	}
}

void AHVCopAIController::EndEngagementWithWarning()
{
	Bark(Strikes <= 1 ? HVCopBarks::Warn1() : HVCopBarks::Warn2());
	CooldownUntil = GetWorld()->GetTimeSeconds() + GetTuning()->ReengageCooldown;
	ClearFocus(EAIFocusPriority::Gameplay);
	SetState(GetHomeState());
}

FHVCopResponseWeights AHVCopAIController::GetPersonalityMultiplier() const
{
	const UHVPoliceTuning* T = GetTuning();
	const AHVCop* Cop = GetCop();
	switch (Cop ? Cop->GetPersonality() : EHVCopPersonality::Strict)
	{
	case EHVCopPersonality::Strict: return T->StrictMultiplier;
	case EHVCopPersonality::Lazy: return T->LazyMultiplier;
	case EHVCopPersonality::Greedy: return T->GreedyMultiplier;
	default: return FHVCopResponseWeights(1.f, 1.f, 1.f);
	}
}

void AHVCopAIController::ChooseResponse(int32 Level)
{
	// Weighted roll (user decision 2026-11-27: the ladder, "in the smart way, with randomness").
	// BP equivalent: "Random Float in Range" compared against running sums of the weights.
	const UHVPoliceTuning* T = GetTuning();
	const FHVCopResponseWeights Base = Level >= 2 ? T->Level2Weights : T->Level1Weights;
	const FHVCopResponseWeights Mul = GetPersonalityMultiplier();
	const float Shout = Base.Shout * Mul.Shout;
	const float Warn = Base.Warn * Mul.Warn;
	const float Take = Base.Takedown * Mul.Takedown;
	const float Total = Shout + Warn + Take;
	const float Roll = FMath::FRandRange(0.f, FMath::Max(Total, KINDA_SMALL_NUMBER));
	UE_LOG(LogTemp, Log, TEXT("HVCop %s: crime level %d -> roll %.2f of (shout %.2f, warn %.2f, takedown %.2f)"),
		*GetNameSafe(GetPawn()), Level, Roll, Shout, Warn, Take);
	if (Total <= KINDA_SMALL_NUMBER || Roll < Warn)
	{
		Violation(EHVCopViolation::Crime); // walk up + question + strike (may still become a takedown by strikes)
	}
	else if (Roll < Warn + Take)
	{
		++Strikes;
		BeginTakedown();
	}
	else
	{
		Bark(HVCopBarks::Shout()); // lazy: only shouts from where he is
		UseFacingStyle(GetPlayer());
	}
}

// ------------------------------------------------------------------ events

void AHVCopAIController::HandleReportFiled(const FHVSuspectProfile& Profile)
{
	if (State == EHVCopState::AtChowki)
	{
		const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
		if (!Police || !Police->IsRestoring())
		{
			Bark(HVCopBarks::LeaveChowki());
		}
		SetState(EHVCopState::Patrol);
	}
}

void AHVCopAIController::HandlePoliceCrime(AActor* Criminal, AActor* Victim, FVector Location, EHVCrimeType Type, int32 Level)
{
	AHVCop* Cop = GetCop();
	AHVPlayerCharacter* Player = GetPlayer();
	const UHVPoliceMemorySubsystem* PoliceConst = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (!Cop || Cop->IsDead() || !Player || Criminal != Player || State == EHVCopState::Arresting || State == EHVCopState::Combat
		|| (PoliceConst && PoliceConst->bIgnorePlayer))
	{
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	const float ToCrime = FVector::Dist(Cop->GetActorLocation(), Location);
	// Saw it: in his view, or so close he notices it behind his back, or it was done to HIM.
	const bool bSaw = Victim == Cop || CanSeePlayer(false)
		|| (PlayerDistance() <= T->NoticeAnyDirectionDistance && CanSeePlayer(true));
	const bool bHeard = Type == EHVCrimeType::Gunshot && ToCrime <= T->GunshotHearRadius && FMath::FRand() < T->GunshotNoticeChance;
	if (!bSaw && !bHeard)
	{
		return;
	}
	UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (bSaw && Police)
	{
		Police->UpdateProfileFromSighting(Player->GetAppearance(), Player->GetActorLocation()); // he files it himself
	}
	else if (Police && !Police->HasReport())
	{
		// Heard only: no description, but he knows where.
		FHVSuspectProfile HeardOnly;
		HeardOnly.LastSeenLocation = Location;
		HeardOnly.ReportTime = GetWorld()->GetTimeSeconds();
		Police->ReportCrime(HeardOnly);
	}
	if (bSaw && Level >= 3)
	{
		EnterCombat(Player); // attack on an officer / gunfire in front of him
		return;
	}
	if (!bSaw)
	{
		// Heard a shot he didn't see: go and look (in combat mood if the level is high - TickSearch checks it).
		if (State == EHVCopState::AtChowki || State == EHVCopState::Patrol || State == EHVCopState::Guarding
			|| State == EHVCopState::Bribed || State == EHVCopState::Responding)
		{
			SearchSpot = Location;
			bReachedSearchSpot = false;
			Bark(HVCopBarks::Search());
			SetState(EHVCopState::Search);
		}
		return;
	}
	if (State == EHVCopState::Chase)
	{
		return; // already taking you down
	}
	ChooseResponse(Level);
}

void AHVCopAIController::HandlePawnDamaged(AActor* InAttacker, float Damage)
{
	AHVCop* Cop = GetCop();
	AHVPlayerCharacter* Player = GetPlayer();
	if (!Cop || Cop->IsDead() || !InAttacker || InAttacker != Player)
	{
		return; // friendly fire is blocked by the health component; other attackers are ignored for now
	}
	// Officer attacked: the subsystem raises the crime level and pulls every cop around (him included) into Combat.
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		if (State != EHVCopState::Combat)
		{
			Bark(HVCopBarks::OfficerHit());
		}
		Police->ReportOfficerAttacked(Cop, InAttacker, Player->HasGunEquipped());
	}
}

void AHVCopAIController::HandleMissionEvent(FName EventName)
{
	if (State != EHVCopState::Questioning)
	{
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	if (EventName == T->BribeEvent)
	{
		AHVPlayerCharacter* Player = GetPlayer();
		bBribePaid = Player && Player->TrySpendMoney(T->BribeCost);
		bBribeFailed = !bBribePaid;
	}
}

void AHVCopAIController::HandleDialogueEnded()
{
	if (State != EHVCopState::Questioning || !bDialogueStarted)
	{
		return;
	}
	bDialogueStarted = false;
	if (bBribePaid)
	{
		bBribePaid = false;
		Bark(HVCopBarks::Bribed());
		BribedUntil = GetWorld()->GetTimeSeconds() + GetTuning()->BribeIgnoreTime;
		ClearFocus(EAIFocusPriority::Gameplay);
		SetState(GetCop() && GetCop()->CopRole == EHVCopRole::Guard ? EHVCopState::Guarding : EHVCopState::Bribed);
		return;
	}
	if (bBribeFailed)
	{
		bBribeFailed = false;
		Bark(HVCopBarks::NoMoney());
	}
	SetState(EHVCopState::Watching);
}

// ------------------------------------------------------------------ BT hooks

float AHVCopAIController::SenseTick()
{
	AHVCop* Cop = GetCop();
	UWorld* World = GetWorld();
	const UHVPoliceTuning* T = GetTuning();
	if (!Cop || Cop->IsDead())
	{
		return T->FarSenseInterval;
	}
	const float Now = World->GetTimeSeconds();
	const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>();
	const AHVPlayerCharacter* Player = GetPlayer();
	if ((Mission && Mission->IsFailed()) || !Player || Player->IsDead())
	{
		if (State != EHVCopState::Arresting)
		{
			StopMovement(); // freeze while the end screen is up
		}
		if (AHVWeaponBase* Gun = Cop->GetGun())
		{
			Gun->StopFire();
		}
		return T->SenseInterval;
	}

	UpdateSighting();
	UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>();

	if (State == EHVCopState::Bribed && Now >= BribedUntil)
	{
		SetState(EHVCopState::Patrol);
	}
	const bool bIdle = State == EHVCopState::Patrol || State == EHVCopState::Guarding || State == EHVCopState::AtChowki;
	if (bIdle && bSeesPlayer && Police && !Police->bIgnorePlayer && Police->GetCrimeLevel() >= 3
		&& Police->GetPlayerMatchRatio() >= T->SuspiciousRatio)
	{
		EnterCombat(GetPlayer()); // the violent suspect from a minute ago: no questions this time
	}
	else if (bIdle && Police && Police->HasReport())
	{
		TrySightingEngage();
	}

	// Backup cop: gone once his time is up, nobody looks and you are far (frees a mobile character slot).
	if (Cop->bIsBackup && State == EHVCopState::Patrol && T->BackupStayTime > 0.f && Now - Cop->GetSpawnTime() > T->BackupStayTime
		&& !Cop->GetMesh()->WasRecentlyRendered(2.f) && PlayerDistance() > 2000.f)
	{
		UE_LOG(LogTemp, Log, TEXT("HVCop %s: backup leaves"), *Cop->GetName());
		Cop->Destroy();
		return T->FarSenseInterval;
	}

#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS // not on phones, see HVWeaponBase.cpp
	if (Police && Police->bDebugDraw)
	{
		const float Radius = T->CopSightRadius * (Strikes >= 2 ? T->AlertSightMultiplier : 1.f);
		const FColor Color = bSeesPlayer ? FColor::Red : (Cop->CopRole == EHVCopRole::Guard ? FColor::Cyan : FColor::Green);
		DrawDebugCone(World, Cop->GetActorLocation() + FVector(0.f, 0.f, 60.f), Cop->GetActorForwardVector(), Radius,
			FMath::DegreesToRadians(T->CopFOV * 0.5f), FMath::DegreesToRadians(10.f), 12, Color, false, T->SenseInterval * 1.5f);
	}
#endif

	// Far and off-screen: think less often (mobile).
	const bool bFar = PlayerDistance() > T->FarSenseDistance && !Cop->GetMesh()->WasRecentlyRendered(0.5f);
	return bFar ? T->FarSenseInterval : T->SenseInterval;
}

float AHVCopAIController::GetActionInterval() const
{
	return GetTuning()->AITickInterval;
}

void AHVCopAIController::BeginAction(EHVCopAction Action)
{
	CurrentAction = Action;
	LastActionTime = GetWorld()->GetTimeSeconds();
	LastMoveRequestTime = -1000.f;
	if (Action == EHVCopAction::Patrol)
	{
		// Build the walk list once, then join it at the closest step instead of walking back to the first point.
		BuildRouteWaypoints();
		if (const AHVCop* Cop = GetCop())
		{
			float Best = BIG_NUMBER;
			for (int32 i = 0; i < RouteWaypoints.Num(); ++i)
			{
				const float D = FVector::DistSquared2D(RouteWaypoints[i], Cop->GetActorLocation());
				if (D < Best)
				{
					Best = D;
					PatrolIndex = i;
				}
			}
		}
		WaitUntil = -1000.f;
		bHasRoamGoal = false;
	}
	else if (Action == EHVCopAction::Guard)
	{
		NextLookTime = 0.f;
	}
}

void AHVCopAIController::EndAction(EHVCopAction Action)
{
	if (Action == EHVCopAction::Fight)
	{
		if (const AHVCop* Cop = GetCop())
		{
			if (AHVWeaponBase* Gun = Cop->GetGun())
			{
				Gun->StopFire();
			}
		}
	}
}

void AHVCopAIController::TickAction(EHVCopAction Action)
{
	AHVCop* Cop = GetCop();
	const UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>();
	const AHVPlayerCharacter* Player = GetPlayer();
	const double Now = GetWorld()->GetTimeSeconds();
	const float Dt = static_cast<float>(Now - LastActionTime);
	LastActionTime = Now;
	if (!Cop || Cop->IsDead() || (Mission && Mission->IsFailed()) || !Player || Player->IsDead())
	{
		return;
	}
	// The branch was chosen by CopMode; the state's own code runs here.
	switch (State)
	{
	case EHVCopState::AtChowki:
	case EHVCopState::Guarding: TickGuard(); break;
	case EHVCopState::Patrol:
	case EHVCopState::Bribed: TickPatrol(); break;
	case EHVCopState::Suspicious: TickSuspicious(); break;
	case EHVCopState::Questioning: TickQuestioning(); break;
	case EHVCopState::Watching: TickWatching(); break;
	case EHVCopState::Chase: TickChase(Dt); break;
	case EHVCopState::Combat: TickCombat(Dt); break;
	case EHVCopState::Search:
	case EHVCopState::Responding: TickSearch(Dt); break;
	case EHVCopState::Arresting: break;
	}
}

// ------------------------------------------------------------------ sight

void AHVCopAIController::UpdateSighting()
{
	const bool bChasing = State == EHVCopState::Chase || State == EHVCopState::Combat || State == EHVCopState::Search;
	bSeesPlayer = CanSeePlayer(bChasing);
	if (!bSeesPlayer)
	{
		return;
	}
	LastSeenTime = GetWorld()->GetTimeSeconds();
	// While he is onto you (engaged or chasing) he learns your current look and position.
	if (State == EHVCopState::Chase || State == EHVCopState::Combat || State == EHVCopState::Suspicious
		|| State == EHVCopState::Watching || State == EHVCopState::Search)
	{
		if (AHVPlayerCharacter* Player = GetPlayer())
		{
			if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
			{
				Police->UpdateProfileFromSighting(Player->GetAppearance(), Player->GetActorLocation());
			}
		}
	}
}

bool AHVCopAIController::CanSeePlayer(bool bAnyDirection) const
{
	const APawn* Me = GetPawn();
	const AHVPlayerCharacter* Player = GetPlayer();
	if (!Me || !Player || Player->IsDead())
	{
		return false;
	}
	const UHVPoliceTuning* T = GetTuning();
	const float Alert = Strikes >= 2 ? T->AlertSightMultiplier : 1.f;
	const float Radius = (bSeesPlayer ? T->CopLoseSightRadius : T->CopSightRadius) * Alert;
	const FVector Eyes = Me->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	const FVector Target = Player->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	if (FVector::DistSquared(Eyes, Target) > Radius * Radius)
	{
		return false;
	}
	if (!bAnyDirection)
	{
		const float CosHalf = FMath::Cos(FMath::DegreesToRadians(T->CopFOV * 0.5f));
		if (FVector::DotProduct(Me->GetActorForwardVector(), (Target - Eyes).GetSafeNormal()) < CosHalf)
		{
			return false;
		}
	}
	// One line trace. BP equivalent: "Line Trace By Channel" (Visibility).
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVCopSight), false, Me);
	Params.AddIgnoredActor(Player);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Target, ECC_Visibility, Params);
}

bool AHVCopAIController::TrySightingEngage()
{
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bSeesPlayer || !Police || !Police->HasReport() || Police->bIgnorePlayer || Now < CooldownUntil || Now < BribedUntil
		|| IsPlayerBusyElsewhere())
	{
		return false;
	}
	if (Police->GetPlayerMatchRatio() < GetTuning()->SuspiciousRatio)
	{
		return false; // disguise works: not his man
	}
	Violation(EHVCopViolation::Sighting);
	return true;
}

// ------------------------------------------------------------------ calm states

void AHVCopAIController::TickGuard()
{
	AHVCop* Cop = GetCop();
	const UHVPoliceTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	if (FVector::Dist2D(Cop->GetActorLocation(), Cop->GetChowkiLocation()) > 80.f)
	{
		UseMovingStyle(EALSGait::Walking);
		MoveToPoint(Cop->GetChowkiLocation(), 40.f);
		NextLookTime = 0.f;
		return;
	}
	// At the post: look around now and then. BP equivalent: "Set Focal Point" on a random timer.
	if (Now >= NextLookTime)
	{
		NextLookTime = Now + FMath::FRandRange(T->GuardLookInterval.X, FMath::Max(T->GuardLookInterval.X, T->GuardLookInterval.Y));
		const float Yaw = Cop->GetChowkiRotation().Yaw + FMath::FRandRange(-70.f, 70.f);
		SetFocalPoint(Cop->GetActorLocation() + FRotator(0.f, Yaw, 0.f).Vector() * 500.f);
		UseFacingStyle(nullptr);
	}
}

void AHVCopAIController::TickPatrol()
{
	AHVCop* Cop = GetCop();
	const UHVPoliceTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	UseMovingStyle(EALSGait::Walking);

	// Route: spline (Police v2, with curve steps) > old Target Points > random roam around the post.
	// The list was built when Patrol started (BuildRouteWaypoints), so nothing is allocated here at 10 Hz.
	const TArray<FVector>& Points = RouteWaypoints;
	const bool bRoute = Cop->PatrolRoute && Cop->PatrolRoute->GetNumPoints() > 0;
	const bool bPingPong = bRoute ? Cop->PatrolRoute->bPingPong : !Cop->bLoopPatrol;
	const float Wait = bRoute ? Cop->PatrolRoute->WaitTime : T->PatrolWaitTime;

	if (Points.Num() == 0)
	{
		// Roam: random reachable points around the post. BP equivalent: "Get Random Reachable Point in Radius".
		if (!bHasRoamGoal || (FVector::Dist2D(Cop->GetActorLocation(), RoamGoal) <= 90.f && Now >= WaitUntil && WaitUntil > 0.f))
		{
			FNavLocation Found;
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			const float Radius = Cop->RoamRadiusOverride > 0.f ? Cop->RoamRadiusOverride : T->RoamRadius; // spawner's value wins
			bHasRoamGoal = Nav && Nav->GetRandomReachablePointInRadius(Cop->GetChowkiLocation(), Radius, Found);
			RoamGoal = bHasRoamGoal ? Found.Location : Cop->GetChowkiLocation();
			WaitUntil = -1000.f;
			LastMoveRequestTime = -1000.f;
		}
		if (FVector::Dist2D(Cop->GetActorLocation(), RoamGoal) <= 90.f)
		{
			if (WaitUntil < 0.f)
			{
				WaitUntil = Now + Wait;
				StopMovement();
			}
			return;
		}
		MoveToPoint(RoamGoal, 50.f);
		return;
	}

	PatrolIndex = FMath::Clamp(PatrolIndex, 0, Points.Num() - 1);
	const FVector Goal = Points[PatrolIndex];
	const bool bWaitHere = RouteWait.IsValidIndex(PatrolIndex) && RouteWait[PatrolIndex] && Wait > 0.f;
	// A curve step is "reached" a bit earlier, so he flows through the bend instead of stopping at each step.
	const float Reach = bWaitHere ? 90.f : 160.f;
	if (FVector::Dist2D(Cop->GetActorLocation(), Goal) <= Reach)
	{
		if (bWaitHere && WaitUntil < 0.f)
		{
			WaitUntil = Now + Wait;
			StopMovement();
			return;
		}
		if (bWaitHere && Now < WaitUntil)
		{
			return; // waiting at one of your points
		}
		// Next step. BP equivalent: the reference's "Increment Patrol Route" (ping-pong flips the direction at the ends).
		WaitUntil = -1000.f;
		LastMoveRequestTime = -1000.f; // move to the new step right away, no repath delay
		if (!bPingPong)
		{
			PatrolIndex = (PatrolIndex + 1) % Points.Num();
		}
		else
		{
			if (PatrolIndex + PatrolDir < 0 || PatrolIndex + PatrolDir >= Points.Num())
			{
				PatrolDir = -PatrolDir;
			}
			PatrolIndex = FMath::Clamp(PatrolIndex + PatrolDir, 0, Points.Num() - 1);
		}
		MoveToPoint(Points[PatrolIndex], 50.f);
		return;
	}
	MoveToPoint(Goal, 50.f);
}

void AHVCopAIController::BuildRouteWaypoints()
{
	RouteWaypoints.Reset();
	RouteWait.Reset();
	const AHVCop* Cop = GetCop();
	if (!Cop)
	{
		return;
	}
	if (Cop->PatrolRoute && Cop->PatrolRoute->GetNumPoints() > 0)
	{
		Cop->PatrolRoute->BuildWaypoints(RouteWaypoints, RouteWait); // your points + steps along the curve
		return;
	}
	for (const AActor* P : Cop->PatrolPoints) // old Target Point list: wait at each
	{
		if (P)
		{
			RouteWaypoints.Add(P->GetActorLocation());
			RouteWait.Add(true);
		}
	}
}

// ------------------------------------------------------------------ questioning

void AHVCopAIController::TickSuspicious()
{
	const UHVPoliceTuning* T = GetTuning();
	AHVPlayerCharacter* Player = GetPlayer();
	if (IsPlayerBusyElsewhere())
	{
		StopMovement();
		return;
	}
	const float Dist = PlayerDistance();
	// Ignoring the call: running off, or walking clearly further away than when he called, or gone from view.
	const bool bLost = !bSeesPlayer && GetWorld()->GetTimeSeconds() - LastSeenTime > 2.f;
	if (StateTime() > 0.8f && (PlayerSpeed() > T->RunSpeedThreshold || Dist > CallDistance + T->IgnoreCallMargin || bLost))
	{
		Violation(EHVCopViolation::IgnoredCall);
		return;
	}
	if (Dist <= T->QuestionStopDistance)
	{
		StopMovement();
		UseFacingStyle(Player);
		bBribePaid = bBribeFailed = false;
		SetState(EHVCopState::Questioning);
		return;
	}
	UseMovingStyle(EALSGait::Walking);
	MoveToPlayer(T->QuestionStopDistance * 0.8f);
}

void AHVCopAIController::TickQuestioning()
{
	if (bDialogueStarted)
	{
		return; // the dialogue (input locked) decides; HandleDialogueEnded moves on
	}
	UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	const UHVPoliceTuning* T = GetTuning();
	if (!Dialogue || !T->BarkTable)
	{
		SetState(EHVCopState::Watching); // no lines set up: skip straight to the watch + warning
		return;
	}
	if (!Dialogue->IsDialogueActive())
	{
		bDialogueStarted = Dialogue->StartDialogue(T->BarkTable, T->QuestionRow);
		if (!bDialogueStarted && StateTime() > 3.f)
		{
			SetState(EHVCopState::Watching); // row missing: don't hang
		}
	}
}

void AHVCopAIController::TickWatching()
{
	const UHVPoliceTuning* T = GetTuning();
	UseFacingStyle(GetPlayer());
	if (PlayerSpeed() > T->RunSpeedThreshold)
	{
		Violation(EHVCopViolation::RanAway);
		return;
	}
	if (StateTime() >= T->QuestionTime || PlayerDistance() >= T->CalmWalkAwayDistance)
	{
		EndEngagementWithWarning(); // walked away calmly / stood still: warning only
	}
}

// ------------------------------------------------------------------ takedown / combat

void AHVCopAIController::BeginTakedown()
{
	Bark(Strikes > 0 ? HVCopBarks::Takedown() : HVCopBarks::Chase());
	SetState(EHVCopState::Chase);
	LastSeenTime = GetWorld()->GetTimeSeconds();
	LastAttackTime = GetWorld()->GetTimeSeconds(); // first swing after one interval
}

void AHVCopAIController::EnterCombat(AActor* Target)
{
	AHVCop* Cop = GetCop();
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (!Cop || Cop->IsDead() || !Target || State == EHVCopState::Arresting || State == EHVCopState::Combat
		|| (Police && Police->bIgnorePlayer))
	{
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	Bark(Cop->HasGunData() ? HVCopBarks::DrawGun() : HVCopBarks::Combat());
	LastSeenTime = Now;
	LastAttackTime = Now - T->AttackInterval * 0.5f;
	NextShotTime = Now + T->GunFirstShotDelay;
	BurstLeft = FMath::RandRange(T->GunBurstShots.X, FMath::Max(T->GunBurstShots.X, T->GunBurstShots.Y));
	SetState(EHVCopState::Combat);
}

void AHVCopAIController::LeaveFight()
{
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->ReleaseMeleeToken(this);
	}
	ShooterBrain->StopFight(); // out of cover before he holsters
	if (AHVCop* Cop = GetCop())
	{
		Cop->HolsterGun();
	}
}

void AHVCopAIController::MoveToPlayer(float Acceptance)
{
	MoveToActorThrottled(GetPlayer(), Acceptance, 0.5f);
}

bool AHVCopAIController::MeleeApproachAndSwing(float Dist, float Now)
{
	// One attacker at a time (Arkham-style melee token); the others wait in a ring. Returns true while swinging range.
	const UHVPoliceTuning* T = GetTuning();
	AHVCop* Cop = GetCop();
	AHVPlayerCharacter* Player = GetPlayer();
	UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	const bool bToken = !Police || Police->TryTakeMeleeToken(this);
	const bool bBusy = Cop->CombatComponent->IsAttacking() || Cop->CombatComponent->IsStaggered();
	if (!bToken)
	{
		if (Dist > T->MeleeWaitDistance + 100.f)
		{
			UseMovingStyle(EALSGait::Running);
			MoveToPlayer(T->MeleeWaitDistance);
		}
		else
		{
			StopMovement();
			UseFacingStyle(Player);
		}
		return false;
	}
	if (Dist <= T->AttackRange)
	{
		StopMovement();
		UseFacingStyle(Player);
		if (!bBusy && Now - LastAttackTime >= T->AttackInterval)
		{
			LastAttackTime = Now;
			Cop->CombatComponent->RequestAttack(); // lathi swing = his melee data asset (DA_Melee_Cop)
		}
		return true;
	}
	if (!bBusy)
	{
		UseMovingStyle(EALSGait::Running);
		MoveToPlayer(T->ArrestRadius * 0.5f);
	}
	return false;
}

void AHVCopAIController::TickChase(float Dt)
{
	const UHVPoliceTuning* T = GetTuning();
	AHVPlayerCharacter* Player = GetPlayer();
	const float Now = GetWorld()->GetTimeSeconds();

	if (!bSeesPlayer && Now - LastSeenTime >= T->LoseSightTime)
	{
		const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
		SearchSpot = Police ? Police->GetProfile().LastSeenLocation : Player->GetActorLocation();
		bReachedSearchSpot = false;
		Bark(HVCopBarks::Search());
		SetState(EHVCopState::Search);
		return;
	}

	const float Dist = PlayerDistance();
	// Arrest: close enough for long enough (the HUD arrest bar shows ArrestHold).
	if (UpdateArrestHold(Dt, Dist, true))
	{
		BeginArrest();
		return;
	}
	MeleeApproachAndSwing(Dist, Now);
}

void AHVCopAIController::TickCombat(float Dt)
{
	const UHVPoliceTuning* T = GetTuning();
	AHVCop* Cop = GetCop();
	AHVPlayerCharacter* Player = GetPlayer();
	const float Now = GetWorld()->GetTimeSeconds();
	const UHVCoverTuning* CoverT = GetWorld()->GetSubsystem<UHVCoverSubsystem>()->GetTuning();

	// Ducked behind cover he can't see you, but he still knows where you are: he loses you more slowly.
	const float LoseTime = ShooterBrain->IsUsingCover() ? FMath::Max(T->LoseSightTime, CoverT->CoverLoseSightTime) : T->LoseSightTime;
	if (!bSeesPlayer && Now - LastSeenTime >= LoseTime)
	{
		ShooterBrain->StopFight();
		const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
		SearchSpot = Police ? Police->GetProfile().LastSeenLocation : Player->GetActorLocation();
		bReachedSearchSpot = false;
		Bark(HVCopBarks::Search());
		SetState(EHVCopState::Search);
		return;
	}
	const float Dist = PlayerDistance();

	if (Cop->HasGunData())
	{
		// Cover fight (Docs/Combat/Plan_Cover.md): run to cover, duck, peek with a team token, burst, reposition.
		// Returns false when no cover is usable right now: then the old "stand and shoot" below runs.
		if (CoverT->bCopsUseCover && Cop->GetGun() && ShooterBrain->TickFight(Dt, Player, bSeesPlayer))
		{
			return;
		}
		// Pistol cop: draw, keep a shooting distance, short bursts. BP equivalent: Spawn gun -> AI MoveTo -> Fire on a timer.
		if (!Cop->GetGun() && Cop->DrawGun())
		{
			NextShotTime = FMath::Max(NextShotTime, Now + T->GunFirstShotDelay);
		}
		if (Dist > T->GunHoldMaxDistance || !bSeesPlayer)
		{
			if (AHVWeaponBase* Gun = Cop->GetGun())
			{
				Gun->StopFire();
			}
			UseMovingStyle(EALSGait::Running);
			MoveToPlayer(T->GunHoldMinDistance);
			return;
		}
		StopMovement();
		UseAimingStyle(Player); // gun raised at you (ALS Aiming, like the player holding AIM); focus = aim target
		TryShoot(Now);
		return;
	}

	// Lathi cop: beat you down; arrest only once you are hurt enough.
	if (UpdateArrestHold(Dt, Dist, Player->HealthComponent->GetHealthFraction() <= T->ArrestHealthFraction))
	{
		BeginArrest();
		return;
	}
	MeleeApproachAndSwing(Dist, Now);
}

void AHVCopAIController::TryShoot(float Now, bool bIgnoreSight)
{
	const AHVCop* Cop = GetCop();
	AHVWeaponBase* Gun = Cop ? Cop->GetGun() : nullptr;
	const UHVPoliceTuning* T = GetTuning();
	if (!Gun || Now < NextShotTime || Gun->IsReloading())
	{
		return;
	}
	const FHVWeaponState& Ammo = Gun->GetState();
	if (Ammo.AmmoInMag <= 0)
	{
		if (Ammo.AmmoReserve <= 0)
		{
			Gun->AddReserveAmmo(999); // cops never run dry; they still have to reload
		}
		Gun->Reload();
		return;
	}
	if ((!bSeesPlayer && !bIgnoreSight) || !HasClearLineOfFire())
	{
		return;
	}
	// One trigger pull (the gun's own fire rate / montage / damage apply). BP equivalent: Start Fire -> Stop Fire.
	Gun->StartFire();
	Gun->StopFire();
	const float FireInterval = Gun->GetGunData() ? Gun->GetGunData()->FireInterval : 0.3f;
	if (--BurstLeft <= 0)
	{
		BurstLeft = FMath::RandRange(T->GunBurstShots.X, FMath::Max(T->GunBurstShots.X, T->GunBurstShots.Y));
		NextShotTime = Now + FMath::FRandRange(T->GunBurstPause.X, FMath::Max(T->GunBurstPause.X, T->GunBurstPause.Y));
	}
	else
	{
		NextShotTime = Now + FMath::Max(FireInterval, 0.25f) * FMath::FRandRange(1.f, 1.3f);
	}
}

void AHVCopAIController::ShooterFire(float Now)
{
	if (AHVCop* Cop = GetCop())
	{
		Cop->ExtraSpreadScale = 1.f; // back to aimed shots after covering fire
	}
	TryShoot(Now);
}

void AHVCopAIController::ShooterSuppress(float Now, AActor* Target)
{
	// Covering fire: same bursts, aimed at where you hide, wider spread. BP equivalent: set a spread multiplier, fire, reset.
	AHVCop* Cop = GetCop();
	if (!Cop)
	{
		return;
	}
	const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	// Stays set until a normal shot or "hold fire" (the bullet may leave later, on the fire montage's notify).
	Cop->ExtraSpreadScale = Cover ? Cover->GetTuning()->CoverFireSpreadScale : 2.f;
	TryShoot(Now, true);
}

void AHVCopAIController::ShooterHoldFire()
{
	const AHVCop* Cop = GetCop();
	if (AHVWeaponBase* Gun = Cop ? Cop->GetGun() : nullptr)
	{
		Gun->StopFire();
	}
}

void AHVCopAIController::ShooterReload(float BelowFraction)
{
	const AHVCop* Cop = GetCop();
	AHVWeaponBase* Gun = Cop ? Cop->GetGun() : nullptr;
	if (!Gun || Gun->IsReloading() || !Gun->GetGunData())
	{
		return;
	}
	const FHVWeaponState& Ammo = Gun->GetState();
	if (Ammo.AmmoInMag < FMath::CeilToInt(Gun->GetGunData()->MagazineSize * BelowFraction))
	{
		if (Ammo.AmmoReserve <= 0)
		{
			Gun->AddReserveAmmo(999); // cops never run dry (same as TryShoot)
		}
		Gun->Reload();
	}
}

bool AHVCopAIController::HasClearLineOfFire() const
{
	// No friendly fire risk: is another cop close to the line from me to the player? Pure math, no trace.
	const AHVCop* Me = GetCop();
	const AHVPlayerCharacter* Player = GetPlayer();
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (!Me || !Player || !Police)
	{
		return true;
	}
	const FVector A = Me->GetActorLocation();
	const FVector B = Player->GetActorLocation();
	const float Radius = GetTuning()->GunLineOfFireRadius;
	for (const AHVCop* Other : Police->GetCops())
	{
		if (!Other || Other == Me || Other->IsDead())
		{
			continue;
		}
		const FVector P = Other->GetActorLocation();
		const FVector Closest = FMath::ClosestPointOnSegment(P, A, B);
		if (FVector::Dist2D(Closest, P) < Radius && FVector::Dist2D(Closest, B) > 50.f)
		{
			return false;
		}
	}
	return true;
}

void AHVCopAIController::TickSearch(float Dt)
{
	const UHVPoliceTuning* T = GetTuning();
	UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	// Spotted while searching / answering a call.
	if (bSeesPlayer && Police && !Police->bIgnorePlayer && Police->GetPlayerMatchRatio() >= T->SuspiciousRatio)
	{
		const bool bOnCall = State == EHVCopState::Responding || bInvestigating;
		if (Police->GetCrimeLevel() >= 3)
		{
			EnterCombat(GetPlayer());
		}
		else if (Strikes >= T->TakedownStrikes || (bOnCall && T->bChaseWhenSpottedOnCall))
		{
			BeginTakedown(); // sent after you by the call: no questions, he runs at you
		}
		else
		{
			SetState(GetHomeState());
			TrySightingEngage();
		}
		return;
	}
	AHVCop* Cop = GetCop();
	if (!bReachedSearchSpot && bRouteLeg && State == EHVCopState::Responding && RouteWaypoints.IsValidIndex(RouteLegIndex))
	{
		// Answering the call along his route: step by step toward the route point nearest the call, no waiting.
		// BP equivalent: the reference's MoveAlongSpline task, ending at the booth instead of looping.
		UseMovingStyle(EALSGait::Running);
		if (FVector::Dist2D(Cop->GetActorLocation(), RouteWaypoints[RouteLegIndex]) <= 160.f)
		{
			if (RouteLegIndex == RouteLegEnd)
			{
				bRouteLeg = false; // off the route: the last bit goes straight to the call
				LastMoveRequestTime = -1000.f;
				StateStartTime = GetWorld()->GetTimeSeconds(); // the 20 s give-up timer counts from here
				return;
			}
			RouteLegIndex += RouteLegEnd > RouteLegIndex ? 1 : -1;
			LastMoveRequestTime = -1000.f;
		}
		MoveToPoint(RouteWaypoints[RouteLegIndex], 50.f);
		if (StateTime() > 60.f)
		{
			bRouteLeg = false; // something blocks the route: go straight instead
		}
		return;
	}
	if (!bReachedSearchSpot)
	{
		UseMovingStyle(EALSGait::Running);
		const bool bArrived = FVector::Dist2D(Cop->GetActorLocation(), SearchSpot) <= 120.f;
		const bool bStuck = GetMoveStatus() != EPathFollowingStatus::Moving && StateTime() > 1.f;
		if (bArrived || bStuck || StateTime() > 20.f)
		{
			bReachedSearchSpot = true;
			StopMovement();
			StateStartTime = GetWorld()->GetTimeSeconds(); // the look-around timer starts now
			ClearFocus(EAIFocusPriority::Gameplay);
		}
		else
		{
			MoveToPoint(SearchSpot, 60.f);
		}
		return;
	}
	// Look around: turn slowly. BP equivalent: "Add Actor World Rotation" on a timer.
	Cop->AddActorWorldRotation(FRotator(0.f, 70.f * Dt, 0.f));
	const float LookTime = State == EHVCopState::Responding ? T->RespondLookTime : T->SearchTime;
	if (StateTime() >= LookTime)
	{
		// At the booth: go and investigate where the witness last saw you (user decision 2026-11-27).
		if (State == EHVCopState::Responding && T->bInvestigateAfterCall && Police && Police->HasReport())
		{
			SearchSpot = Police->GetProfile().LastSeenLocation;
			bReachedSearchSpot = false;
			Bark(HVCopBarks::Search());
			SetState(EHVCopState::Search);
			bInvestigating = true; // after SetState (it clears the flag)
			return;
		}
		if (State == EHVCopState::Search)
		{
			Bark(HVCopBarks::GiveUp());
		}
		SetState(GetHomeState());
	}
}

bool AHVCopAIController::UpdateArrestHold(float Dt, float Dist, bool bAllowed)
{
	// GTA "Busted" struggle: the bar fills while he is on you, and drains (faster) once you get away.
	// BP equivalent: a float variable + Branch (in range?) -> add Delta / subtract Delta * DrainRate, Clamp.
	const UHVPoliceTuning* T = GetTuning();
	const bool bFilling = bAllowed && Dist <= T->ArrestRadius;
	if (bFilling && ArrestHold <= 0.f)
	{
		Bark(HVCopBarks::Chase()); // he grabs for you: the existing chase line ("stop!")
	}
	ArrestHold = bFilling ? ArrestHold + Dt : FMath::Max(0.f, ArrestHold - Dt * T->ArrestDrainRate);
	return ArrestHold >= T->ArrestHoldTime;
}

float AHVCopAIController::GetArrestProgress() const
{
	if (State == EHVCopState::Arresting)
	{
		return 1.f;
	}
	if (State != EHVCopState::Chase && State != EHVCopState::Combat)
	{
		return 0.f;
	}
	const UHVPoliceTuning* T = GetTuning();
	return T ? FMath::Clamp(ArrestHold / FMath::Max(T->ArrestHoldTime, 0.1f), 0.f, 1.f) : 0.f;
}

void AHVCopAIController::BeginArrest()
{
	StopMovement();
	ShooterBrain->StopFight();
	Bark(HVCopBarks::Arrest());
	SetState(EHVCopState::Arresting);
	if (AHVCop* Cop = GetCop())
	{
		if (AHVWeaponBase* Gun = Cop->GetGun())
		{
			Gun->StopFire();
		}
	}
	if (AHVPlayerCharacter* Player = GetPlayer())
	{
		if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
		{
			PC->SetIgnoreMoveInput(true); // hands up: the player can't run any more
		}
	}
	const float HandsUp = FMath::Max(GetTuning()->ArrestHandsUpTime, 0.01f); // timers need > 0
	GetWorldTimerManager().SetTimer(ArrestTimer, this, &AHVCopAIController::FinishArrest, HandsUp, false);
}

void AHVCopAIController::FinishArrest()
{
	if (UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>())
	{
		Mission->FailMissionWithReason(HVMissionFail::Arrested());
	}
}

void AHVCopAIController::Bark(FName Key) const
{
	const UHVPoliceTuning* T = GetTuning();
	UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	if (Dialogue && T->BarkTable)
	{
		Dialogue->PlayBark(T->BarkTable, T->GetBarkRow(Key), GetPawn());
	}
}
