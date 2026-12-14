#include "Phase1/HVShopkeeper.h"

#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVHealthComponent.h"
#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "NavigationData.h"
#include "Phase1/HVDialogueComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "Phase1/HVDialogueSubsystem.h"

AHVShopkeeper::AHVShopkeeper(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Team = EHVTeam::Civilian;
	HealthComponent->MaxHealth = 60.f; // plan v4 section 7: shopkeeper HP 60
	bSelfDefense = false; // Gupta has his own fight / surrender state machine (AHVNPCAIController leaves him alone)
	bCanBeFinished = false; // he must surrender and pay, never be killed by the finisher
	// NavMesh path following then drives acceleration, so ALS sees "has movement input" and rotates him along the path.
	// BP equivalent: Character Movement > Use Acceleration for Paths.
	GetCharacterMovement()->GetNavMovementProperties()->bUseAccelerationForPaths = true;
}

void AHVShopkeeper::BeginPlay()
{
	Super::BeginPlay();

	TalkComponent = FindComponentByClass<UHVDialogueComponent>();
	RefreshTalkState();

	HomeLocation = GetActorLocation(); // where the designer placed him
	HomeRotation = GetActorRotation();

	// BP equivalent: "Bind Event to ..." nodes in BeginPlay.
	if (UWorld* World = GetWorld())
	{
		if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
		{
			Mission->OnEventPosted.AddDynamic(this, &AHVShopkeeper::HandleMissionEvent);
		}
		if (UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>())
		{
			Dialogue->OnDialogueEnded.AddDynamic(this, &AHVShopkeeper::HandleDialogueEnded);
		}
	}
	HealthComponent->OnHealthChanged.AddDynamic(this, &AHVShopkeeper::HandleHealthChanged);
	FightSavedRotationMode = GetRotationMode();

	// Dev menu, Mission tab: chase A/B switch + live path status.
	if (UHVDevMenuSubsystem* Menu = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr)
	{
		TWeakObjectPtr<AHVShopkeeper> Weak(this);
		const FString Tab = TEXT("Mission");
		const FString Section = TEXT("Gupta chase");
		Menu->AddToggle(this, Tab, Section, TEXT("Chase on NavMesh (off = straight line)"),
			[Weak]() { return Weak.IsValid() && Weak->bUseNavMeshForChase; },
			[Weak]() { if (Weak.IsValid()) { Weak->bUseNavMeshForChase = !Weak->bUseNavMeshForChase; Weak->StopChase(); } });
		Menu->AddInfo(this, Tab, Section, TEXT("Chase mode / path"),
			[Weak]() { return Weak.IsValid() ? Weak->GetChaseDebugText() : FString(); });
	}
}

void AHVShopkeeper::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UHVDevMenuSubsystem* Menu = World->GetSubsystem<UHVDevMenuSubsystem>())
		{
			Menu->RemoveEntriesFor(this);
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

void AHVShopkeeper::SetState(EHVShopkeeperState NewState)
{
	State = NewState;
	RefreshTalkState();
}

void AHVShopkeeper::RefreshTalkState()
{
	if (!TalkComponent.IsValid())
	{
		return;
	}
	// Paid: he chats with the "Shop_Idle" row. Mid-argument or mid-fight: no talking.
	TalkComponent->SetRowOverride(State == EHVShopkeeperState::Paid ? PaidIdleRow : NAME_None);
	TalkComponent->SetTalkBlocked(State == EHVShopkeeperState::Refused || State == EHVShopkeeperState::Fighting || State == EHVShopkeeperState::Surrendered);
}

UDataTable* AHVShopkeeper::GetDialogueTable() const
{
	return TalkComponent.IsValid() ? TalkComponent->GetDialogueTable() : nullptr;
}
float AHVShopkeeper::GetSurrenderFraction() const
{
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	if (Mission && Mission->GetData())
	{
		return Mission->GetData()->SurrenderHealthFraction;
	}
	return SurrenderHealthFraction;
}

void AHVShopkeeper::HandleMissionEvent(FName EventName)
{
	// "Shop_Refused" is posted by the dialogue row he refuses on. The fight starts when that dialogue closes.
	if (EventName == HVMissionEvents::ShopRefused() && State == EHVShopkeeperState::Idle)
	{
		SetState(EHVShopkeeperState::Refused);
	}
}

void AHVShopkeeper::HandleDialogueEnded()
{
	if (State == EHVShopkeeperState::Refused)
	{
		StartFight();
	}
	else if (State == EHVShopkeeperState::Surrendered)
	{
		SetState(EHVShopkeeperState::Paid);
		BeginReturnHome();
	}
}

void AHVShopkeeper::HandleHealthChanged(float NewHealth, float Delta, AActor* DamageCauser)
{
	if (Delta >= 0.f)
	{
		return;
	}
	// Hit before the fight "officially" started (punched during/before the talk): the fight starts now.
	if (State == EHVShopkeeperState::Idle || State == EHVShopkeeperState::Refused)
	{
		StartFight();
	}
	if (State == EHVShopkeeperState::Fighting && HealthComponent->GetHealthFraction() <= GetSurrenderFraction())
	{
		Surrender();
	}
}

void AHVShopkeeper::StartFight()
{
	if (State != EHVShopkeeperState::Fighting)
	{
		FightSavedRotationMode = GetRotationMode();
	}
	SetState(EHVShopkeeperState::Fighting);
	LastAttackTime = GetWorld()->GetTimeSeconds(); // first hit lands after one AttackInterval, not instantly
	SetDesiredGait(EALSGait::Running);
	ChasePath = EChasePath::None;
	LastChaseMoveTime = -1000.f; // first chase request on the next tick
	bWarnedNoPath = false;
}

void AHVShopkeeper::ForceSurrender()
{
	if (State == EHVShopkeeperState::Idle || State == EHVShopkeeperState::Refused || State == EHVShopkeeperState::Fighting)
	{
		SetState(EHVShopkeeperState::Fighting); // Surrender() expects to come from a fight
		Surrender();
	}
}

void AHVShopkeeper::RestorePaid()
{
	SetCanBeDamaged(false);
	CombatComponent->CancelAttack();
	bReturningHome = false;
	bTurningToHome = false;
	SetDesiredGait(EALSGait::Walking);
	SetState(EHVShopkeeperState::Paid);
}

void AHVShopkeeper::Surrender()
{
	SetState(EHVShopkeeperState::Surrendered);
	SetCanBeDamaged(false); // no more punches once he gave up
	CombatComponent->CancelAttack();
	StopChase();
	GetCharacterMovement()->StopMovementImmediately();
	SetDesiredGait(EALSGait::Walking);
	// The chase may have left him in VelocityDirection; put back the pre-fight mode so BeginReturnHome saves that one.
	SetDesiredRotationMode(FightSavedRotationMode);
	SetRotationMode(FightSavedRotationMode);

	UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>();
	if (!Dialogue || !Dialogue->StartDialogue(GetDialogueTable(), SurrenderRow))
	{
		// Couldn't show the line (missing row/table, or another dialogue is open): still pay out.
		SetState(EHVShopkeeperState::Paid);
		BeginReturnHome();
		if (Mission)
		{
			Mission->PostEvent(HVMissionEvents::HaftaCollected());
		}
	}
}

void AHVShopkeeper::BeginReturnHome()
{
	bReturningHome = bReturnHomeAfterPaying;
	bTurningToHome = false;
	bReturnPaused = false;
	ReturnStartTime = GetWorld()->GetTimeSeconds();
	LastMoveRequestTime = -1000.f;
	SetDesiredGait(EALSGait::Walking);
	SetGait(EALSGait::Walking);
	if (bReturningHome)
	{
		// Root cause of "he keeps looking at me": SetDesiredRotationMode only stores the wish; ALS's LIVE RotationMode
		// stayed LookingDirection (= face the control rotation / player). Set the live mode too.
		// BP equivalent: Set Rotation Mode (Velocity Direction) + Clear Focus on the AI Controller.
		SavedRotationMode = GetRotationMode();
		SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		SetRotationMode(EALSRotationMode::VelocityDirection);
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
}

bool AHVShopkeeper::RequestMoveHome()
{
	LastMoveRequestTime = GetWorld()->GetTimeSeconds();
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return false;
	}
	// BP equivalent: "AI MoveTo" (Location) on the AI Controller.
	// Args: bStopOnOverlap true, bUsePathfinding true, bProjectDestinationToNavigation true (home spot snapped onto the
	// NavMesh, so a spot just behind the counter still gets a path), bCanStrafe false, default filter, partial path allowed.
	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(HomeLocation, ReturnAcceptanceRadius,
		/*bStopOnOverlap*/ true, /*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true, /*bCanStrafe*/ false,
		/*FilterClass*/ nullptr, /*bAllowPartialPath*/ true);
	return Result != EPathFollowingRequestResult::Failed;
}

void AHVShopkeeper::FinishReturnHome(bool bTeleport)
{
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	if (bTeleport)
	{
		TeleportTo(HomeLocation, GetActorRotation());
	}
	bReturningHome = false;
	bReturnPaused = false;
	bTurningToHome = true; // Tick now turns him to HomeRotation, then restores the old rotation mode
}

void AHVShopkeeper::TickReturnHome(float DeltaTime)
{
	const UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();

	// Talking to him mid-walk: stand still facing the player (the dialogue component turned him), resume afterwards.
	const UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	const bool bDialogueOpen = Dialogue && Dialogue->IsDialogueActive();
	if (bDialogueOpen)
	{
		if (!bReturnPaused)
		{
			bReturnPaused = true;
			PauseStartTime = Now;
			if (AAIController* AI = Cast<AAIController>(GetController()))
			{
				AI->StopMovement();
			}
		}
		return;
	}
	if (bReturnPaused)
	{
		bReturnPaused = false;
		ReturnStartTime += Now - PauseStartTime; // talking time doesn't count toward the stuck timeout
		LastMoveRequestTime = -1000.f;          // re-issue the move below
	}

	FVector ToHome = HomeLocation - GetActorLocation();
	ToHome.Z = 0.f;
	if (ToHome.Size() <= HomeTolerance)
	{
		FinishReturnHome(false);
		return;
	}
	if (Now - ReturnStartTime > ReturnTimeout)
	{
		UE_LOG(LogTemp, Warning, TEXT("Shopkeeper %s: could not reach home in %.1fs, teleporting."), *GetName(), ReturnTimeout);
		FinishReturnHome(true);
		return;
	}

	if (!bUseNavMeshForReturn)
	{
		AddMovementInput(ToHome.GetSafeNormal(), 1.f); // BP equivalent: "Add Movement Input"
		return;
	}

	// (Re)issue the NavMesh move when idle (first call, after a dialogue, or a partial path ended short).
	const AAIController* AI = Cast<AAIController>(GetController());
	const bool bMoving = AI && AI->GetMoveStatus() == EPathFollowingStatus::Moving;
	if (!bMoving && Now - LastMoveRequestTime >= 0.5f)
	{
		if (!RequestMoveHome())
		{
			UE_LOG(LogTemp, Warning, TEXT("Shopkeeper %s: no NavMesh path home (NavMeshBoundsVolume missing?), teleporting."), *GetName());
			FinishReturnHome(true);
		}
	}
}

void AHVShopkeeper::TickTurnToHome(float DeltaTime)
{
	// Constant-speed turn (deg/s) to the placed facing. BP equivalent: RInterp To Constant on Set Actor Rotation.
	const FRotator Target(0.f, HomeRotation.Yaw, 0.f);
	const FRotator Next = FMath::RInterpConstantTo(GetActorRotation(), Target, DeltaTime, HomeTurnSpeed);
	SetActorRotation(Next);
	if (FMath::Abs(FRotator::NormalizeAxis(Next.Yaw - Target.Yaw)) < 1.f)
	{
		bTurningToHome = false;
		// Back to the idle rotation behaviour; point the control rotation at home so LookingDirection doesn't snap away.
		SetDesiredRotationMode(SavedRotationMode);
		SetRotationMode(SavedRotationMode);
		if (AController* Ctrl = GetController())
		{
			Ctrl->SetControlRotation(HomeRotation);
		}
		SetActorRotation(Target);
	}
}

void AHVShopkeeper::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (State == EHVShopkeeperState::Paid && bReturningHome)
	{
		TickReturnHome(DeltaTime);
		return;
	}
	if (State == EHVShopkeeperState::Paid && bTurningToHome)
	{
		const UHVDialogueSubsystem* Dlg = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
		if (!(Dlg && Dlg->IsDialogueActive())) // let him face the player while talking
		{
			TickTurnToHome(DeltaTime);
		}
		return;
	}
	if (State != EHVShopkeeperState::Fighting)
	{
		return;
	}
	const UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>();
	const UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || (Mission && Mission->IsFailed()) || (Dialogue && Dialogue->IsDialogueActive()))
	{
		StopChase(); // player is dead / a line is open: freeze (path following would otherwise keep walking him)
		return;
	}
	TickFight(DeltaTime, Player);
}

// ---------------------------------------------------------------------------------------------------------------------
// Fight chase. Mirrors AHVNPCAIController::DefenseTick: out of range = "moving style" + AI MoveTo,
// in range = stop + "facing style" + swing. Never AddMovementInput / per-tick SetActorRotation while pathing.
// ---------------------------------------------------------------------------------------------------------------------

void AHVShopkeeper::TickFight(float DeltaTime, APawn* Player)
{
	FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
	ToPlayer.Z = 0.f;
	const float Distance = ToPlayer.Size();
	const bool bBusy = CombatComponent->IsAttacking() || CombatComponent->IsStaggered();
	const float Now = GetWorld()->GetTimeSeconds();

	AAIController* AI = Cast<AAIController>(GetController());
	if (!bUseNavMeshForChase || !AI)
	{
		TickFightStraightLine(DeltaTime, ToPlayer, bBusy);
		return;
	}

	if (bBusy)
	{
		// Swinging or staggered: hold still. The combat component's soft lock-on turns him.
		StopChase();
		return;
	}

	if (Distance <= AttackRange)
	{
		// In range: stop, turn to the player, swing.
		StopChase();
		FacePlayer(DeltaTime, ToPlayer);
		if (Now - LastAttackTime >= AttackInterval)
		{
			LastAttackTime = Now;
			CombatComponent->RequestAttack(); // montage, hit frame, damage and the player's stagger happen in the component
		}
		return;
	}

	// Out of range: chase along the NavMesh.
	const bool bMoving = AI->GetMoveStatus() == EPathFollowingStatus::Moving;
	if (bMoving)
	{
		UseChaseMovingStyle();
		// The path already follows a moving goal actor; only re-path now and then, and only if the player really moved.
		const bool bPlayerMoved = FVector::DistSquared2D(Player->GetActorLocation(), LastChaseTargetLocation) > FMath::Square(ChaseRepathDistance);
		if (bPlayerMoved && Now - LastChaseMoveTime >= ChaseRepathInterval)
		{
			RequestChaseMove(Player);
		}
		return;
	}

	// Standing still out of range: first request, the path ended short (partial path, D5), or there is no path at all.
	// No full path = wait facing the player and retry slowly; otherwise re-request soon.
	const bool bNoFullPath = ChasePath == EChasePath::Partial || ChasePath == EChasePath::Failed || ChasePath == EChasePath::AtPathEnd;
	const float RetryInterval = bNoFullPath ? NoPathRetryInterval : ChaseRepathInterval;
	if (Now - LastChaseMoveTime >= RetryInterval && RequestChaseMove(Player))
	{
		UseChaseMovingStyle();
		return;
	}
	if (ChasePath == EChasePath::Partial)
	{
		ChasePath = EChasePath::AtPathEnd; // he walked the partial path to its end and is now waiting
	}
	FacePlayer(DeltaTime, ToPlayer);
}

void AHVShopkeeper::TickFightStraightLine(float DeltaTime, const FVector& ToPlayer, bool bBusy)
{
	const float Distance = ToPlayer.Size();
	// Walk straight at the player, stop a bit inside attack range, hold still while swinging.
	if (!bBusy && Distance > AttackRange * 0.8f)
	{
		AddMovementInput(ToPlayer.GetSafeNormal(), 1.f); // BP equivalent: "Add Movement Input"
	}
	if (!bBusy) // the combat component's soft lock-on turns him while attacking
	{
		const FRotator Wanted(0.f, ToPlayer.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Wanted, DeltaTime, TurnSpeed));
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bBusy && Distance <= AttackRange && Now - LastAttackTime >= AttackInterval)
	{
		LastAttackTime = Now;
		CombatComponent->RequestAttack();
	}
}

bool AHVShopkeeper::RequestChaseMove(APawn* Player)
{
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI || !Player)
	{
		return false;
	}
	LastChaseMoveTime = GetWorld()->GetTimeSeconds();
	LastChaseTargetLocation = Player->GetActorLocation();

	// BP equivalent: "AI MoveTo" (Target Actor). Args: acceptance, bStopOnOverlap true, bUsePathfinding true,
	// bCanStrafe false, default filter, bAllowPartialPath true (player on a roof -> walk as close as possible).
	const EPathFollowingRequestResult::Type Result = AI->MoveToActor(Player, ChaseAcceptanceRadius,
		/*bStopOnOverlap*/ true, /*bUsePathfinding*/ true, /*bCanStrafe*/ false, /*FilterClass*/ nullptr, /*bAllowPartialPath*/ true);

	if (Result == EPathFollowingRequestResult::Failed)
	{
		ChasePath = EChasePath::Failed;
		if (!bWarnedNoPath)
		{
			bWarnedNoPath = true;
			UE_LOG(LogTemp, Warning, TEXT("Shopkeeper %s: no NavMesh path to the player (is he placed on the green NavMesh?). Waiting and retrying."), *GetName());
		}
		return false;
	}
	if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
	{
		ChasePath = EChasePath::Full;
		return false;
	}

	// Partial path: the end is not at the player. If that end is where he already stands, don't "walk" in place.
	const UPathFollowingComponent* PathComp = AI->GetPathFollowingComponent();
	const FNavPathSharedPtr Path = PathComp ? PathComp->GetPath() : nullptr;
	if (Path.IsValid() && Path->IsPartial())
	{
		ChasePath = EChasePath::Partial;
		if (FVector::DistSquared2D(Path->GetEndLocation(), GetActorLocation()) < FMath::Square(50.f))
		{
			AI->StopMovement();
			ChasePath = EChasePath::AtPathEnd;
			return false;
		}
	}
	else
	{
		ChasePath = EChasePath::Full;
	}
	return AI->GetMoveStatus() == EPathFollowingStatus::Moving;
}

void AHVShopkeeper::StopChase()
{
	AAIController* AI = Cast<AAIController>(GetController());
	if (AI && AI->GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		AI->StopMovement(); // BP equivalent: "Stop Movement" on the AI Controller
	}
}

void AHVShopkeeper::UseChaseMovingStyle()
{
	// ALS: face where he walks. Set the LIVE rotation mode too (SetDesired* only stores a wish).
	// BP equivalent: Set Rotation Mode (Velocity Direction) + Clear Focus.
	if (GetRotationMode() != EALSRotationMode::VelocityDirection)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
		SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		SetRotationMode(EALSRotationMode::VelocityDirection);
	}
}

void AHVShopkeeper::FacePlayer(float DeltaTime, const FVector& ToPlayer)
{
	// LookingDirection: ALS turns the body to the control rotation, which the AI controller copies from the actor
	// rotation (no focus set), so RInterpTo on the actor drives the turn. BP equivalent: RInterp To + Set Actor Rotation.
	if (GetRotationMode() != EALSRotationMode::LookingDirection)
	{
		SetDesiredRotationMode(EALSRotationMode::LookingDirection);
		SetRotationMode(EALSRotationMode::LookingDirection);
	}
	if (!ToPlayer.IsNearlyZero())
	{
		const FRotator Wanted(0.f, ToPlayer.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Wanted, DeltaTime, TurnSpeed));
	}
}

FString AHVShopkeeper::GetChaseDebugText() const
{
	const TCHAR* Mode = bUseNavMeshForChase ? TEXT("NavMesh") : TEXT("Straight line");
	if (State != EHVShopkeeperState::Fighting)
	{
		return FString::Printf(TEXT("%s | not fighting"), Mode);
	}
	if (!bUseNavMeshForChase)
	{
		return Mode;
	}
	const TCHAR* PathText = TEXT("-");
	switch (ChasePath)
	{
	case EChasePath::Full:      PathText = TEXT("full path"); break;
	case EChasePath::Partial:   PathText = TEXT("partial path (walking)"); break;
	case EChasePath::AtPathEnd: PathText = TEXT("partial path (waiting at end)"); break;
	case EChasePath::Failed:    PathText = TEXT("NO PATH (off NavMesh?)"); break;
	default: break;
	}
	return FString::Printf(TEXT("%s | %s"), Mode, PathText);
}

