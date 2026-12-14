#include "Combat/HVFinisherComponent.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BrainComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVFinisherSubsystem.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVHitReactComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/HVCharacterBase.h"
#include "Core/HVPlayerController.h"
#include "Cover/HVCoverUserComponent.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "AI/HVNPCCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "Player/HVPlayerCharacter.h"
#include "TimerManager.h"
#include "UI/HVFinisherPromptWidget.h"
#include "UI/HVTouchControlsWidget.h"

bool UHVFinisherComponent::bDebugDraw = false;

namespace
{
	const TCHAR* DefaultDataPath = TEXT("/Game/Main/Blueprint/Data/Gameplay/Combat/DA_Finishers.DA_Finishers");

	/** Feet point of a character (capsule bottom). */
	FVector FeetOf(const AActor* Actor)
	{
		const ACharacter* Char = Cast<ACharacter>(Actor);
		const float Half = Char ? Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
		return Actor->GetActorLocation() - FVector(0.f, 0.f, Half);
	}

	/** Pelvis world location (falls back to the actor). The finisher camera frames these two points. */
	FVector PelvisOf(const AActor* Actor)
	{
		const ACharacter* Char = Cast<ACharacter>(Actor);
		USkeletalMeshComponent* Mesh = Char ? Char->GetMesh() : nullptr;
		return Mesh && Mesh->DoesSocketExist(TEXT("pelvis")) ? Mesh->GetSocketLocation(TEXT("pelvis")) : Actor->GetActorLocation();
	}

	float EaseInOut(float A) { return A * A * (3.f - 2.f * A); }

#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS
	constexpr bool bCanDraw = true;
#else
	constexpr bool bCanDraw = false;
#endif
}

UHVFinisherComponent::UHVFinisherComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;            // ticks only while a finisher plays
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;            // after the anims moved the bodies: camera sees final poses
	FinisherData = TSoftObjectPtr<UHVFinisherDataAsset>(FSoftObjectPath(DefaultDataPath));
}

UHVFinisherDataAsset* UHVFinisherComponent::GetData() const
{
	return LoadedData;
}

void UHVFinisherComponent::BeginPlay()
{
	Super::BeginPlay();
	LoadedData = FinisherData.LoadSynchronous(); // small asset; montages load with it
	if (!LoadedData)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVFinisher: no finisher data (%s). Run Content/Main/Python/setup_finisher.py."), *FinisherData.ToString());
	}

	// BP equivalent: "Bind Event to On Melee Hit / On Attack Started / On Hit Received / On Health Changed".
	if (const AHVCharacterBase* Owner = Cast<AHVCharacterBase>(GetOwner()))
	{
		Owner->CombatComponent->OnAttackStarted.AddDynamic(this, &UHVFinisherComponent::HandleAttackStarted);
		Owner->CombatComponent->OnMeleeHit.AddDynamic(this, &UHVFinisherComponent::HandleMeleeHit);
		Owner->CombatComponent->OnHitReceived.AddDynamic(this, &UHVFinisherComponent::HandleHitReceived);
		Owner->HealthComponent->OnHealthChanged.AddDynamic(this, &UHVFinisherComponent::HandleOwnerHealthChanged);
	}
	RegisterDevMenu();
}

void UHVFinisherComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Phase != EPhase::Idle)
	{
		Finish(true);
	}
	ClosePrompt();
	SetHealthFloor(FlooredTarget.Get(), false);
	DestroyCamera();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
		if (UHVDevMenuSubsystem* Menu = World->GetSubsystem<UHVDevMenuSubsystem>())
		{
			Menu->RemoveEntriesFor(this);
		}
	}
	if (PromptWidget)
	{
		PromptWidget->RemoveFromParent();
		PromptWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------------------------------------------ streak

void UHVFinisherComponent::HandleAttackStarted(int32 ComboIndex, UAnimMontage* Montage)
{
	if (Phase != EPhase::Idle || !LoadedData)
	{
		return;
	}
	const AHVCharacterBase* Owner = Cast<AHVCharacterBase>(GetOwner());
	const UHVMeleeDataAsset* Melee = Owner ? Owner->CombatComponent->MeleeData.Get() : nullptr;
	const int32 NumAttacks = Melee ? FMath::Max(1, Melee->Attacks.Num()) : 1;
	const float Now = GetWorld()->GetTimeSeconds();

	if (StreakCount > 0)
	{
		const bool bMissed = bSwingPending;                                         // last swing hit nobody
		const bool bChainBroken = ComboIndex != (LastComboIndex + 1) % NumAttacks;  // combo restarted = not chained in the window
		const bool bTooSlow = Now - LastHitTime > LoadedData->MaxGapBetweenHits;
		if (bMissed || bChainBroken || bTooSlow)
		{
			ResetStreak();
		}
	}
	bSwingPending = true;
	LastComboIndex = ComboIndex;
}

void UHVFinisherComponent::HandleMeleeHit(AActor* HitVictim, float Damage)
{
	if (Phase != EPhase::Idle || !LoadedData || !bSwingPending)
	{
		return; // our own impact broadcast, or a 2nd body in the same swing
	}
	bSwingPending = false;
	if (!IsFinishable(HitVictim))
	{
		ResetStreak(); // Gupta, Bhai, a civilian, or he just died from this punch
		return;
	}
	if (HitVictim != StreakTarget.Get())
	{
		ResetStreak();
		SetStreakTarget(HitVictim);
	}
	++StreakCount;
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (StreakCount >= LoadedData->RequiredPerfectHits)
	{
		OpenPrompt(HitVictim, EHVFinisherWeapon::Fists); // already open on him: refreshes the timer
	}
}

void UHVFinisherComponent::HandleHitReceived(AActor* Attacker)
{
	if (Phase == EPhase::Idle)
	{
		ResetStreak();
		ClosePrompt();
	}
}

void UHVFinisherComponent::HandleOwnerHealthChanged(float NewHealth, float Delta, AActor* DamageCauser)
{
	if (Delta < 0.f && Phase == EPhase::Idle)
	{
		ResetStreak(); // a bullet counts as "hit in between" too
		ClosePrompt();
	}
}

void UHVFinisherComponent::ResetStreak()
{
	StreakCount = 0;
	bSwingPending = false;
	if (!PromptTarget.IsValid())
	{
		SetStreakTarget(nullptr);
	}
}

void UHVFinisherComponent::SetStreakTarget(AActor* NewTarget)
{
	if (StreakTarget.Get() != NewTarget)
	{
		SetHealthFloor(StreakTarget.Get(), false);
	}
	StreakTarget = NewTarget;
	if (NewTarget && LoadedData && LoadedData->bKeepStreakTargetAlive)
	{
		SetHealthFloor(NewTarget, true);
	}
}

void UHVFinisherComponent::SetHealthFloor(AActor* Target, bool bOn)
{
	if (UHVHealthComponent* Health = Target ? Target->FindComponentByClass<UHVHealthComponent>() : nullptr)
	{
		Health->MinHealthFloor = bOn ? 1.f : 0.f;
	}
	FlooredTarget = bOn ? Target : nullptr;
}

// ------------------------------------------------------------------------------------------------ prompt

bool UHVFinisherComponent::IsFinishable(const AActor* Target) const
{
	const AHVCharacterBase* Char = Cast<AHVCharacterBase>(Target);
	const AActor* Owner = GetOwner();
	if (!Char || !Owner || Char == Owner || !Char->CanBeFinished())
	{
		return false;
	}
	if (Char->GetMovementState() == EALSMovementState::Ragdoll || Char->GetMovementState() == EALSMovementState::InAir)
	{
		return false;
	}
	if (Char->Team == EHVTeam::Civilian && !(LoadedData && LoadedData->bAllowCivilians))
	{
		return false;
	}
	return Char->HealthComponent && Char->HealthComponent->CanBeHitBy(Owner);
}

EHVFinisherWeapon UHVFinisherComponent::GetHeldWeapon() const
{
	const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
	return Player && Player->HasGunEquipped() ? EHVFinisherWeapon::Pistol : EHVFinisherWeapon::Fists;
}

int32 UHVFinisherComponent::PickEntry(EHVFinisherWeapon Weapon) const
{
	if (!LoadedData)
	{
		return INDEX_NONE;
	}
	// Weighted random among the rows for this weapon. BP equivalent: "Random Float in Range" over summed weights.
	float Total = 0.f;
	for (const FHVFinisherEntry& E : LoadedData->Finishers)
	{
		if ((E.RequiredWeapon == Weapon || E.RequiredWeapon == EHVFinisherWeapon::Any) && E.AttackerMontage && E.VictimMontage)
		{
			Total += E.Weight;
		}
	}
	if (Total <= 0.f)
	{
		return INDEX_NONE;
	}
	float Roll = FMath::FRandRange(0.f, Total);
	for (int32 i = 0; i < LoadedData->Finishers.Num(); ++i)
	{
		const FHVFinisherEntry& E = LoadedData->Finishers[i];
		if ((E.RequiredWeapon == Weapon || E.RequiredWeapon == EHVFinisherWeapon::Any) && E.AttackerMontage && E.VictimMontage && E.Weight > 0.f)
		{
			Roll -= E.Weight;
			if (Roll <= 0.f)
			{
				return i;
			}
		}
	}
	return INDEX_NONE;
}

bool UHVFinisherComponent::OpenPrompt(AActor* Target, EHVFinisherWeapon Weapon)
{
	if (Phase != EPhase::Idle || !LoadedData || !IsFinishable(Target) || PickEntry(Weapon) == INDEX_NONE)
	{
		return false;
	}
	APlayerController* PC = Cast<APlayerController>(Cast<APawn>(GetOwner()) ? Cast<APawn>(GetOwner())->GetController() : nullptr);
	if (!PC)
	{
		return false;
	}
	const bool bWasOpen = PromptTarget.Get() == Target;
	PromptTarget = Target;
	PromptWeapon = Weapon;
	if (StreakTarget.Get() != Target)
	{
		StreakTarget = nullptr;
		SetStreakTarget(Target); // keeps him at >= 1 HP while the prompt is up
	}
	GetWorld()->GetTimerManager().SetTimer(PromptTimer, this, &UHVFinisherComponent::OnPromptExpired, LoadedData->PromptDuration, false);

	if (!PromptWidget)
	{
		// BP equivalent: "Create Widget" + "Add to Viewport".
		PromptWidget = CreateWidget<UHVFinisherPromptWidget>(PC, UHVFinisherPromptWidget::StaticClass());
		if (PromptWidget)
		{
			PromptWidget->AddToViewport(50);
			PromptWidget->OnPressed.BindWeakLambda(this, [this]() { TryStartFinisher(); });
		}
	}
	if (PromptWidget)
	{
		PromptWidget->ShowFor(Target, LoadedData->PromptText, LoadedData->PromptKeyHint, LoadedData->PromptColor,
			LoadedData->PromptPulseSpeed, LoadedData->PromptHeight);
	}
	if (!bWasOpen)
	{
		if (AHVPlayerController* HVPC = Cast<AHVPlayerController>(PC))
		{
			HVPC->SetFinisherInputActive(true); // F / V / gamepad Y = FINISH while the prompt is up
		}
		OnPromptChanged.Broadcast(true, Target);
	}
	return true;
}

void UHVFinisherComponent::OnPromptExpired()
{
	ClosePrompt();
	ResetStreak(); // missed the chance: the next punches kill normally again
}

void UHVFinisherComponent::ClosePrompt()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PromptTimer);
	}
	if (PromptWidget)
	{
		PromptWidget->HidePrompt();
	}
	if (!PromptTarget.IsValid())
	{
		return;
	}
	AActor* Old = PromptTarget.Get();
	PromptTarget.Reset();
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (AHVPlayerController* HVPC = Pawn ? Cast<AHVPlayerController>(Pawn->GetController()) : nullptr)
	{
		HVPC->SetFinisherInputActive(false);
	}
	OnPromptChanged.Broadcast(false, Old);
}

bool UHVFinisherComponent::DevForcePrompt()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}
	AHVCharacterBase* Best = nullptr;
	float BestDist = 600.f;
	for (TActorIterator<AHVCharacterBase> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist(It->GetActorLocation(), Owner->GetActorLocation());
		if (D < BestDist && IsFinishable(*It))
		{
			BestDist = D;
			Best = *It;
		}
	}
	return Best && OpenPrompt(Best, GetHeldWeapon());
}

// ------------------------------------------------------------------------------------------------ start

bool UHVFinisherComponent::PlanLayout(const FHVFinisherEntry& Entry, AHVCharacterBase* InVictim, FVector& OutAttackerLoc, FVector& OutVictimLoc, FVector& OutForward) const
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	const float Radius = InVictim->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float Half = InVictim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector A = Owner->GetActorLocation();
	FVector F0 = (InVictim->GetActorLocation() - A).GetSafeNormal2D();
	if (F0.IsNearlyZero())
	{
		F0 = Owner->GetActorForwardVector().GetSafeNormal2D();
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVFinisherLayout), false, Owner);
	Params.AddIgnoredActor(InVictim);
	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, Half);

	float BestScore = -BIG_NUMBER;
	bool bFound = false;
	TArray<float> Tries = LoadedData->LayoutYawTries;
	if (Tries.Num() == 0)
	{
		Tries.Add(0.f);
	}
	for (const float Yaw : Tries)
	{
		// Attacker stays put and turns; the victim goes to the paired-anim slot in front of him.
		// BP equivalent: "Rotate Vector Around Axis" + "Capsule Overlap" + "Line Trace" for the floor.
		const FVector F = F0.RotateAngleAxis(Yaw, FVector::UpVector);
		const FVector R = FVector::CrossProduct(FVector::UpVector, F);
		FVector V = A + F * Entry.VictimDistance + R * Entry.VictimSideOffset;

		FHitResult Floor;
		if (!World->LineTraceSingleByChannel(Floor, V + FVector(0.f, 0.f, 60.f), V - FVector(0.f, 0.f, Half + 120.f), ECC_Visibility, Params))
		{
			continue; // no floor (ledge)
		}
		V.Z = Floor.ImpactPoint.Z + Half + 2.f;
		if (World->OverlapBlockingTestByChannel(V, FQuat::Identity, ECC_Pawn, Capsule, Params))
		{
			if (bDebugDraw && bCanDraw) { DrawDebugCapsule(World, V, Half, Radius, FQuat::Identity, FColor::Red, false, 3.f); }
			continue; // no room for him
		}
		// Room behind him: he flies back VictimTravel cm.
		float Free = 1.f;
		const float Travel = FMath::Max(Entry.VictimTravel, 50.f);
		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, V, V + F * Travel, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Radius * 0.8f), Params))
		{
			Free = Hit.Time;
		}
		const float Score = Free * 3.f - FMath::Abs(Yaw) / 180.f;
		if (bDebugDraw && bCanDraw)
		{
			DrawDebugCapsule(World, V, Half, Radius, FQuat::Identity, FColor::Cyan, false, 3.f);
			DrawDebugLine(World, V, V + F * Travel * Free, Free > 0.99f ? FColor::Green : FColor::Orange, false, 3.f, 0, 2.f);
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			OutVictimLoc = V;
			OutForward = F;
			bFound = true;
			if (Free > 0.99f)
			{
				break; // tries are in preference order: the first fully clear one wins
			}
		}
	}
	OutAttackerLoc = A;
	return bFound;
}

bool UHVFinisherComponent::TryStartFinisher()
{
	AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
	AHVCharacterBase* Target = Cast<AHVCharacterBase>(PromptTarget.Get());
	if (Phase != EPhase::Idle || !Player || !Target || !LoadedData || !IsFinishable(Target)
		|| Player->HealthComponent->IsDead() || Player->IsStoryLocked()
		|| FVector::Dist2D(Player->GetActorLocation(), Target->GetActorLocation()) > LoadedData->MaxStartDistance)
	{
		return false;
	}
	const int32 Index = PickEntry(PromptWeapon);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const FHVFinisherEntry& Entry = LoadedData->Finishers[Index];
	FVector ALoc, VLoc, Fwd;
	if (!PlanLayout(Entry, Target, ALoc, VLoc, Fwd))
	{
		UE_LOG(LogTemp, Log, TEXT("HVFinisher: no room to finish %s here."), *Target->GetName());
		return false;
	}

	ClosePrompt();
	EntryIndex = Index;
	Victim = Target;
	PairForward = Fwd;
	bVictimKilled = false;
	bCameraReturning = false;
	PlayElapsed = 0.f;
	AlignElapsed = 0.f;
	PunchInClock = -1.f;

	const FRotator AttackerRot(0.f, Fwd.Rotation().Yaw, 0.f);
	const FRotator VictimRot(0.f, Fwd.Rotation().Yaw + Entry.VictimYaw, 0.f);
	AttackerFrom = Player->GetActorTransform();
	AttackerTo = FTransform(AttackerRot, ALoc);
	VictimFrom = Target->GetActorTransform();
	VictimTo = FTransform(VictimRot, VLoc);

	if (UHVFinisherSubsystem* Sub = GetWorld()->GetSubsystem<UHVFinisherSubsystem>())
	{
		Sub->BeginFinisher(Player, Target); // everyone else holds their attacks
	}
	SetOwnerLocked(true);
	FreezeVictim(Target, true);
	Target->HealthComponent->OnDied.AddDynamic(this, &UHVFinisherComponent::HandleVictimDied);

	// The two capsules must not push each other while the anims bring them together.
	// BP equivalent: "Ignore Actor when Moving" on both capsules.
	Player->GetCapsuleComponent()->IgnoreActorWhenMoving(Target, true);
	Target->GetCapsuleComponent()->IgnoreActorWhenMoving(Player, true);

	Phase = EPhase::Aligning;
	SetComponentTickEnabled(true);
	SetupCamera();
	GetWorld()->GetTimerManager().SetTimer(SafetyTimer, FTimerDelegate::CreateUObject(this, &UHVFinisherComponent::Finish, true), LoadedData->SafetyTimeout, false);
	OnFinisherStarted.Broadcast(Target, Entry.Id);

	if (Entry.AlignTime <= 0.f)
	{
		Player->SetActorLocationAndTargetRotation(ALoc, AttackerRot);
		Target->SetActorLocationAndTargetRotation(VLoc, VictimRot);
		StartMontages();
	}
	return true;
}

void UHVFinisherComponent::SetOwnerLocked(bool bLock)
{
	AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
	if (!Player)
	{
		return;
	}
	if (bLock)
	{
		Player->CombatComponent->CancelAttack();
		Player->SetFinisherLocked(true); // no move / look / punch / aim / jump (touch calls the character directly)
		bOwnerCouldBeDamaged = Player->CanBeDamaged();
		Player->SetCanBeDamaged(false); // bullets and punches ignored (UHVHealthComponent::CanBeDamagedBy)
		Player->GetCharacterMovement()->StopMovementImmediately();
		// ALS turn-in-place (LookingDirection) would cut our montage: velocity mode never turns in place.
		SavedOwnerRotationMode = static_cast<uint8>(Player->GetRotationMode());
		Player->SetRotationMode(EALSRotationMode::VelocityDirection);
		if (AHVPlayerController* PC = Cast<AHVPlayerController>(Player->GetController()))
		{
			if (UHVTouchControlsWidget* Touch = PC->GetTouchControls())
			{
				bTouchWasVisible = Touch->IsVisible();
				if (LoadedData && LoadedData->bHideTouchControls)
				{
					PC->SetTouchControlsVisible(false);
				}
			}
		}
	}
	else
	{
		Player->SetFinisherLocked(false);
		Player->SetCanBeDamaged(bOwnerCouldBeDamaged);
		Player->SetRotationMode(static_cast<EALSRotationMode>(SavedOwnerRotationMode));
		if (AHVPlayerController* PC = Cast<AHVPlayerController>(Player->GetController()))
		{
			if (bTouchWasVisible && !PC->IsStoryLocked())
			{
				PC->SetTouchControlsVisible(true);
			}
		}
	}
}

void UHVFinisherComponent::FreezeVictim(AHVCharacterBase* InVictim, bool bFreeze)
{
	if (!InVictim)
	{
		return;
	}
	AAIController* AI = Cast<AAIController>(InVictim->GetController());
	if (bFreeze)
	{
		// BP equivalent: Stop Movement, Clear Focus, Brain "Pause Logic", Cancel Attack, Stop Fire, Leave Cover.
		InVictim->CombatComponent->CancelAttack();
		InVictim->HitReactComponent->StopFlinch(false);
		InVictim->CoverComponent->LeaveCover();
		bVictimCouldBeDamaged = InVictim->CanBeDamaged();
		InVictim->SetCanBeDamaged(false); // stray bullets can't steal the kill
		InVictim->GetCharacterMovement()->StopMovementImmediately();
		SavedVictimRotationMode = static_cast<uint8>(InVictim->GetRotationMode());
		InVictim->SetRotationMode(EALSRotationMode::VelocityDirection);
		if (const AHVNPCCharacter* NPC = Cast<AHVNPCCharacter>(InVictim))
		{
			if (AHVWeaponBase* Gun = NPC->GetGun())
			{
				Gun->StopFire();
			}
		}
		if (AI)
		{
			AI->StopMovement();
			AI->ClearFocus(EAIFocusPriority::Gameplay);
			if (UBrainComponent* Brain = AI->GetBrainComponent())
			{
				Brain->PauseLogic(TEXT("Finisher"));
			}
		}
	}
	else
	{
		InVictim->SetCanBeDamaged(bVictimCouldBeDamaged);
		if (!InVictim->IsDead())
		{
			InVictim->SetRotationMode(static_cast<EALSRotationMode>(SavedVictimRotationMode));
			if (AI)
			{
				if (UBrainComponent* Brain = AI->GetBrainComponent())
				{
					Brain->ResumeLogic(TEXT("Finisher"));
				}
			}
		}
	}
}

void UHVFinisherComponent::ApplyMeshYaw(bool bApply)
{
	// Turns the skeletal MESH (not the actor) by the row's offsets, so a finisher anim that faces the wrong way can be
	// corrected from the data asset. Root motion is read through the mesh transform, so it turns with it.
	// BP equivalent: Get Mesh -> Add Relative Rotation (Z); at the end Set Relative Rotation back.
	ACharacter* Attacker = Cast<ACharacter>(GetOwner());
	ACharacter* V = Victim.Get();
	if (bApply)
	{
		if (bMeshYawApplied || !LoadedData || !LoadedData->Finishers.IsValidIndex(EntryIndex))
		{
			return;
		}
		const FHVFinisherEntry& Entry = LoadedData->Finishers[EntryIndex];
		if (Attacker)
		{
			AttackerMeshRotSaved = Attacker->GetMesh()->GetRelativeRotation();
			Attacker->GetMesh()->SetRelativeRotation(AttackerMeshRotSaved + FRotator(0.f, Entry.AttackerYawOffset, 0.f));
		}
		if (V)
		{
			VictimMeshRotSaved = V->GetMesh()->GetRelativeRotation();
			V->GetMesh()->SetRelativeRotation(VictimMeshRotSaved + FRotator(0.f, Entry.VictimYawOffset, 0.f));
		}
		bMeshYawApplied = true;
		return;
	}
	if (!bMeshYawApplied)
	{
		return;
	}
	bMeshYawApplied = false;
	if (Attacker)
	{
		Attacker->GetMesh()->SetRelativeRotation(AttackerMeshRotSaved);
	}
	const AHVCharacterBase* VBase = Cast<AHVCharacterBase>(V);
	if (V && !(VBase && VBase->IsDead())) // a ragdolled body keeps its pose; don't snap it
	{
		V->GetMesh()->SetRelativeRotation(VictimMeshRotSaved);
	}
}

void UHVFinisherComponent::StartMontages()
{
	AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
	AHVCharacterBase* V = Victim.Get();
	if (!Player || !V || !LoadedData || !LoadedData->Finishers.IsValidIndex(EntryIndex))
	{
		Finish(true);
		return;
	}
	const FHVFinisherEntry& Entry = LoadedData->Finishers[EntryIndex];
	const float Rate = FMath::Max(Entry.PlayRate, 0.1f);
	ApplyMeshYaw(true);
	UAnimInstance* AttackerAnim = Player->GetMesh()->GetAnimInstance();
	UAnimInstance* VictimAnim = V->GetMesh()->GetAnimInstance();
	// BP equivalent: "Play Anim Montage" on both, same frame. Root motion in the montages moves the capsules.
	const float Length = AttackerAnim ? AttackerAnim->Montage_Play(Entry.AttackerMontage, Rate) : 0.f;
	if (Length <= 0.f)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVFinisher: attacker montage %s did not play (slot missing in the AnimBP?)."), *GetNameSafe(Entry.AttackerMontage));
		Finish(true);
		return;
	}
	if (VictimAnim)
	{
		VictimAnim->Montage_Play(Entry.VictimMontage, Rate);
	}
	FOnMontageBlendingOutStarted BlendOut;
	BlendOut.BindUObject(this, &UHVFinisherComponent::HandleAttackerMontageBlendingOut);
	AttackerAnim->Montage_SetBlendingOutDelegate(BlendOut, Entry.AttackerMontage);

	Phase = EPhase::Playing;
	PlayElapsed = 0.f;
	PlayLength = Entry.AttackerMontage->GetPlayLength() / Rate;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.SetTimer(ImpactTimer, this, &UHVFinisherComponent::OnImpact, FMath::Max(Entry.ImpactTime / Rate, 0.01f), false);
	Timers.SetTimer(DeathTimer, this, &UHVFinisherComponent::OnDeathTime, FMath::Max(Entry.DeathTime / Rate, 0.02f), false);
	Timers.SetTimer(ReturnTimer, this, &UHVFinisherComponent::BeginCameraReturn, FMath::Max(PlayLength - Entry.CameraReturnLead, 0.05f), false);
}

void UHVFinisherComponent::OnImpact()
{
	AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
	if (!Player || !LoadedData || !LoadedData->Finishers.IsValidIndex(EntryIndex))
	{
		return;
	}
	const FHVFinisherEntry& Entry = LoadedData->Finishers[EntryIndex];
	// Feel: slow-mo + shake + FOV punch-in (camera). The hit itself is in the anims.
	if (Entry.SlowMoScale < 1.f && Entry.SlowMoDuration > 0.f)
	{
		// BP equivalent: "Set Global Time Dilation", then a Delay. Timers run in slowed time: scale the wait.
		if (!bSlowMoOn)
		{
			SavedGlobalDilation = UGameplayStatics::GetGlobalTimeDilation(this);
		}
		bSlowMoOn = true;
		UGameplayStatics::SetGlobalTimeDilation(this, Entry.SlowMoScale);
		GetWorld()->GetTimerManager().SetTimer(SlowMoTimer, this, &UHVFinisherComponent::EndSlowMo, Entry.SlowMoDuration * Entry.SlowMoScale, false);
	}
	if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		if (Entry.ImpactShake && Entry.ImpactShakeScale > 0.f)
		{
			PC->ClientStartCameraShake(Entry.ImpactShake, Entry.ImpactShakeScale);
		}
	}
	PunchInClock = 0.f;
	// Same event as a landed punch: crime flag for witnesses, haptics. Our own streak handler ignores it (Phase).
	Player->CombatComponent->OnMeleeHit.Broadcast(Victim.Get(), 0.f);
}

void UHVFinisherComponent::EndSlowMo()
{
	if (bSlowMoOn)
	{
		bSlowMoOn = false;
		UGameplayStatics::SetGlobalTimeDilation(this, SavedGlobalDilation);
	}
}

void UHVFinisherComponent::OnDeathTime()
{
	AHVCharacterBase* V = Victim.Get();
	if (!V || bVictimKilled)
	{
		return;
	}
	bVictimKilled = true;
	SetHealthFloor(V, false);
	V->SetCanBeDamaged(bVictimCouldBeDamaged);
	V->bRagdollOnDeath = true; // the body must fall, whatever the Blueprint says
	// Normal death path (AHVCharacterBase::HandleDeath): ragdoll (ALS stops the montage), police, encounter count.
	V->HealthComponent->Kill(GetOwner());
}

void UHVFinisherComponent::HandleVictimDied(AActor* DeadVictim, AActor* Killer)
{
	bVictimKilled = true; // dead early (scripted kill): the attacker anim plays on, nothing else to do
}

void UHVFinisherComponent::BeginCameraReturn()
{
	if (bCameraReturning)
	{
		return;
	}
	bCameraReturning = true;
	APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !CineCamera)
	{
		return;
	}
	const float BlendOut = LoadedData ? LoadedData->CameraBlendOut : 0.4f;
	// BP equivalent: "Set View Target with Blend" back to the pawn (its FollowCamera).
	PC->SetViewTargetWithBlend(Pawn, BlendOut, EViewTargetBlendFunction::VTBlend_Cubic, 0.f, false);
	GetWorld()->GetTimerManager().SetTimer(CameraCleanupTimer, this, &UHVFinisherComponent::DestroyCamera, BlendOut + 0.1f, false);
}

void UHVFinisherComponent::HandleAttackerMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	if (Phase == EPhase::Playing)
	{
		Finish(bInterrupted && !bVictimKilled);
	}
}

void UHVFinisherComponent::Finish(bool bAborted)
{
	if (Phase == EPhase::Idle)
	{
		return;
	}
	const EPhase Was = Phase;
	Phase = EPhase::Idle;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(ImpactTimer);
	Timers.ClearTimer(ReturnTimer);
	Timers.ClearTimer(SafetyTimer);
	EndSlowMo();

	AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
	AHVCharacterBase* V = Victim.Get();
	const FName Id = LoadedData && LoadedData->Finishers.IsValidIndex(EntryIndex) ? LoadedData->Finishers[EntryIndex].Id : NAME_None;

	if (!bVictimKilled && !bAborted)
	{
		Timers.ClearTimer(DeathTimer);
		OnDeathTime(); // DeathTime past the montage end: kill now
	}
	if (bAborted)
	{
		Timers.ClearTimer(DeathTimer);
		if (Player && Was == EPhase::Playing && LoadedData && LoadedData->Finishers.IsValidIndex(EntryIndex))
		{
			Player->GetMesh()->GetAnimInstance()->Montage_Stop(0.2f, LoadedData->Finishers[EntryIndex].AttackerMontage);
		}
		if (V && !V->IsDead() && LoadedData && LoadedData->Finishers.IsValidIndex(EntryIndex))
		{
			V->GetMesh()->GetAnimInstance()->Montage_Stop(0.2f, LoadedData->Finishers[EntryIndex].VictimMontage);
		}
	}
	if (V)
	{
		V->HealthComponent->OnDied.RemoveDynamic(this, &UHVFinisherComponent::HandleVictimDied);
		FreezeVictim(V, false);
		SetHealthFloor(V, false);
		V->GetCapsuleComponent()->IgnoreActorWhenMoving(Player, false);
		if (Player)
		{
			Player->GetCapsuleComponent()->IgnoreActorWhenMoving(V, false);
		}
	}
	ApplyMeshYaw(false);
	SetOwnerLocked(false);
	BeginCameraReturn();
	if (UHVFinisherSubsystem* Sub = GetWorld()->GetSubsystem<UHVFinisherSubsystem>())
	{
		Sub->EndFinisher();
	}
	ResetStreak();
	StreakTarget = nullptr;
	Victim.Reset();
	OnFinisherEnded.Broadcast(V, Id);
	// Keep ticking until the camera is back (UpdateCamera keeps the shot alive during the blend).
	if (!CineCamera)
	{
		SetComponentTickEnabled(false);
	}
}

// ------------------------------------------------------------------------------------------------ camera

// Camera pull-in only against level geometry (walls, shutters), never against other NPCs or props walking by: a body
// near the camera used to pull it inside the fighters. BP equivalent: "Sphere Trace For Objects" (WorldStatic).
static bool SweepCameraWall(UWorld* World, FHitResult& Hit, const FVector& From, const FVector& To, float Radius, const FCollisionQueryParams& Params)
{
	return World->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(Radius), Params);
}

FVector UHVFinisherComponent::ComputeShotLocation(const FHVFinisherShot& Shot, const FVector& Pivot, const FVector& Forward, float Separation, float Alpha) const
{
	// Yaw 0 = behind the attacker. BP equivalent: "Rotate Vector Around Axis" (Z) of -Forward.
	const FVector Dir = (-Forward).RotateAngleAxis(Shot.Yaw + Shot.OrbitDegrees * Alpha, FVector::UpVector);
	const float Frame = LoadedData ? LoadedData->FrameMargin : 1.25f;
	const float Dist = FMath::Max(Shot.Distance, Separation * Frame) - Shot.DollyIn * Alpha;
	return Pivot + Dir * FMath::Max(Dist, 60.f) + FVector(0.f, 0.f, Shot.Height);
}

float UHVFinisherComponent::ScoreShot(const FHVFinisherShot& Shot, const FVector& Forward, bool bDraw) const
{
	// Tests the shot at the start and at the end of the move (the victim flies VictimTravel cm). Each sample: a probe
	// sweep pivot -> camera (no wall in between) + 4 sight rays camera -> both bodies (head, hips). ~10 traces a shot.
	const FHVFinisherEntry& Entry = LoadedData->Finishers[EntryIndex];
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVFinisherCam), false, GetOwner());
	Params.AddIgnoredActor(Victim.Get());
	const FVector AFeet = AttackerTo.GetLocation() - FVector(0.f, 0.f, Cast<ACharacter>(GetOwner())->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector VFeet = VictimTo.GetLocation() - FVector(0.f, 0.f, Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	float Score = Shot.Preference;
	for (int32 Sample = 0; Sample < 2; ++Sample)
	{
		const float Alpha = static_cast<float>(Sample);
		const FVector A = AFeet + Forward * Entry.AttackerTravel * Alpha;
		const FVector V = VFeet + Forward * Entry.VictimTravel * Alpha;
		const FVector Pivot = (A + V) * 0.5f + FVector(0.f, 0.f, LoadedData->LookAtHeight);
		FVector Cam = ComputeShotLocation(Shot, Pivot, Forward, FVector::Dist2D(A, V), Alpha);
		FHitResult Hit;
		float Clear = 1.f;
		if (SweepCameraWall(World, Hit, Pivot, Cam, LoadedData->CameraProbeRadius, Params))
		{
			Clear = Hit.Time;
			Cam = Hit.Location;
		}
		Score += Clear * 3.f;
		const FVector Targets[4] = { A + FVector(0, 0, 60), A + FVector(0, 0, 160), V + FVector(0, 0, 60), V + FVector(0, 0, 160) };
		for (const FVector& T : Targets)
		{
			const bool bBlocked = World->LineTraceTestByChannel(Cam, T, ECC_Camera, Params);
			Score += bBlocked ? 0.f : 0.5f;
			if (bDraw && bCanDraw) { DrawDebugLine(World, Cam, T, bBlocked ? FColor::Red : FColor::Yellow, false, 4.f); }
		}
		if (bDraw && bCanDraw) { DrawDebugSphere(World, Cam, 15.f, 8, Clear > 0.99f ? FColor::Yellow : FColor::Red, false, 4.f); }
	}
	return Score;
}

int32 UHVFinisherComponent::ChooseShot(const FVector& Forward) const
{
	if (!LoadedData || LoadedData->Shots.Num() == 0)
	{
		return INDEX_NONE;
	}
	if (LoadedData->Shots.IsValidIndex(ForcedShotIndex))
	{
		return ForcedShotIndex;
	}
	const TArray<FName>& Allowed = LoadedData->Finishers[EntryIndex].AllowedShots;
	int32 Best = INDEX_NONE;
	float BestScore = -BIG_NUMBER;
	for (int32 i = 0; i < LoadedData->Shots.Num(); ++i)
	{
		const FHVFinisherShot& Shot = LoadedData->Shots[i];
		if (Allowed.Num() > 0 && !Allowed.Contains(Shot.Name))
		{
			continue;
		}
		const float S = ScoreShot(Shot, Forward, bDebugDraw);
		if (S > BestScore)
		{
			BestScore = S;
			Best = i;
		}
	}
	return Best;
}

void UHVFinisherComponent::SetupCamera()
{
	DestroyCamera();
	APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !LoadedData || !LoadedData->bUseCinematicCamera)
	{
		return;
	}
	ShotIndex = ChooseShot(PairForward);
	if (ShotIndex == INDEX_NONE)
	{
		return;
	}
	const FHVFinisherShot& Shot = LoadedData->Shots[ShotIndex];
	const float AHalf = Cast<ACharacter>(Pawn)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float VHalf = Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector AFeet = AttackerTo.GetLocation() - FVector(0, 0, AHalf);
	const FVector VFeet = VictimTo.GetLocation() - FVector(0, 0, VHalf);
	CamPivot = (AFeet + VFeet) * 0.5f + FVector(0.f, 0.f, LoadedData->LookAtHeight);
	CamLocation = ComputeShotLocation(Shot, CamPivot, PairForward, FVector::Dist2D(AFeet, VFeet), 0.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVFinisherCam), false, Pawn);
	Params.AddIgnoredActor(Victim.Get());
	FHitResult Hit;
	if (SweepCameraWall(GetWorld(), Hit, CamPivot, CamLocation, LoadedData->CameraProbeRadius, Params))
	{
		CamLocation = Hit.Location;
	}

	// BP equivalent: "Spawn Actor (Camera Actor)" + "Set View Target with Blend".
	FActorSpawnParameters SpawnParams;
	SpawnParams.ObjectFlags |= RF_Transient;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CineCamera = GetWorld()->SpawnActor<ACameraActor>(CamLocation, (CamPivot - CamLocation).Rotation(), SpawnParams);
	if (!CineCamera)
	{
		return;
	}
	UCameraComponent* Cam = CineCamera->GetCameraComponent();
	Cam->SetFieldOfView(Shot.FOV);
	Cam->bConstrainAspectRatio = false;
	PC->SetViewTargetWithBlend(CineCamera, LoadedData->CameraBlendIn, EViewTargetBlendFunction::VTBlend_Cubic, 0.f, false);
	if (bDebugDraw && bCanDraw)
	{
		DrawDebugSphere(GetWorld(), CamLocation, 25.f, 10, FColor::Green, false, 4.f);
	}
}

void UHVFinisherComponent::UpdateCamera(float DeltaTime)
{
	if (!CineCamera || !LoadedData || !LoadedData->Shots.IsValidIndex(ShotIndex))
	{
		return;
	}
	const FHVFinisherShot& Shot = LoadedData->Shots[ShotIndex];
	const AActor* Owner = GetOwner();
	const AActor* V = Victim.Get();

	// Live centre between the two pelvises (the victim may be flying); height from the attacker's feet, so a body
	// lying on the floor doesn't drag the camera down. BP equivalent: Get Socket Location + "VInterp To".
	FVector Target = CamPivot;
	float Separation = 0.f;
	if (V && !bCameraReturning)
	{
		const FVector PA = PelvisOf(Owner);
		const FVector PV = PelvisOf(V);
		Target = (PA + PV) * 0.5f;
		Target.Z = FeetOf(Owner).Z + LoadedData->LookAtHeight;
		Separation = FVector::Dist2D(PA, PV);
	}
	CamPivot = FMath::VInterpTo(CamPivot, Target, DeltaTime, LoadedData->LookAtFollowSpeed);

	const float Alpha = FMath::Clamp(PlayElapsed / FMath::Max(PlayLength, 0.1f), 0.f, 1.f);
	FVector Desired = ComputeShotLocation(Shot, CamPivot, PairForward, Separation, EaseInOut(Alpha));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVFinisherCam), false, Owner);
	Params.AddIgnoredActor(V);
	FHitResult Hit;
	if (SweepCameraWall(GetWorld(), Hit, CamPivot, Desired, LoadedData->CameraProbeRadius, Params))
	{
		Desired = Hit.Location; // spring-arm style: pull in, never through a wall
	}
	CamLocation = FMath::VInterpTo(CamLocation, Desired, DeltaTime, 8.f);
	CineCamera->SetActorLocationAndRotation(CamLocation, (CamPivot - CamLocation).Rotation());

	// Punch-in at the impact: quick zoom in, slow ease out.
	float FOV = Shot.FOV;
	if (PunchInClock >= 0.f && LoadedData->Finishers.IsValidIndex(EntryIndex))
	{
		const FHVFinisherEntry& Entry = LoadedData->Finishers[EntryIndex];
		PunchInClock += DeltaTime;
		float Amount = 0.f;
		if (PunchInClock < Entry.PunchInTime)
		{
			Amount = EaseInOut(PunchInClock / Entry.PunchInTime);
		}
		else if (PunchInClock < Entry.PunchInTime + Entry.PunchOutTime)
		{
			Amount = 1.f - EaseInOut((PunchInClock - Entry.PunchInTime) / Entry.PunchOutTime);
		}
		else
		{
			PunchInClock = -1.f;
		}
		FOV -= Entry.PunchInFOV * Amount;
	}
	CineCamera->GetCameraComponent()->SetFieldOfView(FOV);
}

void UHVFinisherComponent::DestroyCamera()
{
	if (CineCamera)
	{
		CineCamera->Destroy();
		CineCamera = nullptr;
	}
	if (Phase == EPhase::Idle)
	{
		SetComponentTickEnabled(false);
	}
}

void UHVFinisherComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Phase == EPhase::Aligning && LoadedData && LoadedData->Finishers.IsValidIndex(EntryIndex))
	{
		// Slide + turn both bodies into the paired layout, then start the anims. BP equivalent: a Timeline lerping
		// "Set Actor Location and Rotation" (ALS: SetActorLocationAndTargetRotation so ALS doesn't turn them back).
		AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner());
		AHVCharacterBase* V = Victim.Get();
		if (!Player || !V)
		{
			Finish(true);
			return;
		}
		AlignElapsed += DeltaTime;
		const float A = EaseInOut(FMath::Clamp(AlignElapsed / FMath::Max(LoadedData->Finishers[EntryIndex].AlignTime, 0.01f), 0.f, 1.f));
		auto Blend = [A](const FTransform& From, const FTransform& To, FVector& OutLoc, FRotator& OutRot)
		{
			OutLoc = FMath::Lerp(From.GetLocation(), To.GetLocation(), A);
			OutRot = FMath::Lerp(From.Rotator(), To.Rotator(), A); // FRotator lerp takes the short way round
			OutRot.Pitch = 0.f;
			OutRot.Roll = 0.f;
		};
		FVector L;
		FRotator R;
		Blend(AttackerFrom, AttackerTo, L, R);
		Player->SetActorLocationAndTargetRotation(L, R);
		Blend(VictimFrom, VictimTo, L, R);
		V->SetActorLocationAndTargetRotation(L, R);
		if (A >= 1.f)
		{
			StartMontages();
		}
	}
	else if (Phase == EPhase::Playing)
	{
		PlayElapsed += DeltaTime;
	}
	UpdateCamera(DeltaTime);
}

// ------------------------------------------------------------------------------------------------ dev menu

void UHVFinisherComponent::RegisterDevMenu()
{
	UHVDevMenuSubsystem* Menu = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	const FString Tab = TEXT("Combat");
	const FString Section = TEXT("Finisher");
	TWeakObjectPtr<UHVFinisherComponent> Weak(this);
	Menu->AddButton(this, Tab, Section, TEXT("FINISH prompt on nearest enemy (6 m)"), TEXT("Show"),
		[Weak]() { if (Weak.IsValid()) { Weak->DevForcePrompt(); } });
	Menu->AddButton(this, Tab, Section, TEXT("Finish nearest enemy now"), TEXT("Go"),
		[Weak]() { if (Weak.IsValid() && Weak->DevForcePrompt()) { Weak->TryStartFinisher(); } });
	Menu->AddToggle(this, Tab, Section, TEXT("Debug camera candidates + layout (PC only)"),
		[]() { return UHVFinisherComponent::bDebugDraw; },
		[]() { UHVFinisherComponent::bDebugDraw = !UHVFinisherComponent::bDebugDraw; });
	Menu->AddToggle(this, Tab, Section, TEXT("Cinematic camera"),
		[Weak]() { return Weak.IsValid() && Weak->LoadedData && Weak->LoadedData->bUseCinematicCamera; },
		[Weak]() { if (Weak.IsValid() && Weak->LoadedData) { Weak->LoadedData->bUseCinematicCamera = !Weak->LoadedData->bUseCinematicCamera; } });
	Menu->AddCycle(this, Tab, Section, TEXT("Camera shot"),
		[Weak]()
		{
			if (!Weak.IsValid() || !Weak->LoadedData || !Weak->LoadedData->Shots.IsValidIndex(Weak->ForcedShotIndex))
			{
				return FString(TEXT("Auto (clearest)"));
			}
			return Weak->LoadedData->Shots[Weak->ForcedShotIndex].Name.ToString();
		},
		[Weak](int32 Dir)
		{
			if (!Weak.IsValid() || !Weak->LoadedData)
			{
				return;
			}
			const int32 Count = Weak->LoadedData->Shots.Num() + 1; // + Auto
			const int32 Cur = Weak->ForcedShotIndex + 1;
			Weak->ForcedShotIndex = ((Cur + (Dir < 0 ? Count - 1 : 1)) % Count) - 1;
		});
	// Live facing fix: +/-15 deg per click on the first finisher row, then "Finish nearest enemy now" to see it.
	// Changes stay in the loaded DA_Finishers; save the asset after PIE to keep them.
	auto AddYawCycle = [&](const TCHAR* Label, bool bAttacker)
	{
		Menu->AddCycle(this, Tab, Section, Label,
			[Weak, bAttacker]()
			{
				if (!Weak.IsValid() || !Weak->LoadedData || Weak->LoadedData->Finishers.Num() == 0) { return FString(TEXT("-")); }
				const FHVFinisherEntry& E = Weak->LoadedData->Finishers[0];
				return FString::Printf(TEXT("%.0f deg"), bAttacker ? E.AttackerYawOffset : E.VictimYawOffset);
			},
			[Weak, bAttacker](int32 Dir)
			{
				if (!Weak.IsValid() || !Weak->LoadedData || Weak->LoadedData->Finishers.Num() == 0) { return; }
				FHVFinisherEntry& E = Weak->LoadedData->Finishers[0];
				float& Yaw = bAttacker ? E.AttackerYawOffset : E.VictimYawOffset;
				Yaw = FRotator::NormalizeAxis(Yaw + (Dir < 0 ? -15.f : 15.f));
				Weak->LoadedData->MarkPackageDirty();
			});
	};
	AddYawCycle(TEXT("Attacker facing offset (row 1)"), true);
	AddYawCycle(TEXT("Victim facing offset (row 1)"), false);
	Menu->AddInfo(this, Tab, Section, TEXT("Perfect streak"),
		[Weak]()
		{
			if (!Weak.IsValid())
			{
				return FString();
			}
			const int32 Need = Weak->LoadedData ? Weak->LoadedData->RequiredPerfectHits : 3;
			return FString::Printf(TEXT("%d / %d on %s%s"), Weak->StreakCount, Need, *GetNameSafe(Weak->StreakTarget.Get()),
				Weak->IsPromptOpen() ? TEXT("  [PROMPT]") : (Weak->IsFinisherPlaying() ? TEXT("  [PLAYING]") : TEXT("")));
		});
}
