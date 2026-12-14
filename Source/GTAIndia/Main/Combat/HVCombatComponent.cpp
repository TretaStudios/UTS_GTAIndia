#include "Combat/HVCombatComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraShakeBase.h"
#include "Combat/HVFinisherSubsystem.h"
#include "Combat/HVHealthComponent.h"
#include "Core/HVCharacterBase.h"
#include "Combat/HVHitReactComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

bool UHVCombatComponent::bDebugDrawAll = false;

UHVCombatComponent::UHVCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // everything runs from timers
}

void UHVCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(HitTimer);
		Timers.ClearTimer(ChainTimer);
		Timers.ClearTimer(EndTimer);
		Timers.ClearTimer(StaggerTimer);
		Timers.ClearTimer(HitStopTimer);
		Timers.ClearTimer(TraceTimer);
		Timers.ClearTimer(WindowEndTimer);
	}
	EndHitStop(); // never leave the victim frozen in slow motion
	SetMoveLock(false);
	Super::EndPlay(EndPlayReason);
}

bool UHVCombatComponent::IsOwnerDead() const
{
	const UHVHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UHVHealthComponent>() : nullptr;
	return Health && Health->IsDead();
}

const FHVMeleeAttack* UHVCombatComponent::GetCurrentAttack() const
{
	return MeleeData && MeleeData->Attacks.IsValidIndex(ComboIndex) ? &MeleeData->Attacks[ComboIndex] : nullptr;
}

bool UHVCombatComponent::RequestAttack()
{
	UWorld* World = GetWorld();
	if (!World || !MeleeData || MeleeData->Attacks.Num() == 0 || IsOwnerDead() || bStaggered)
	{
		return false;
	}
	// A cinematic finisher is playing and we are not its attacker: hold the punch (AI waits, victim can't swing).
	if (UHVFinisherSubsystem::IsHoldingAttacks(GetOwner()))
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	LastPressTime = Now; // remembered for the input buffer

	if (bAttacking)
	{
		if (bChainOpen)
		{
			StartAttack((ComboIndex + 1) % MeleeData->Attacks.Num()); // chain window already open: go now
		}
		return true; // otherwise buffered: OpenChain() checks LastPressTime
	}

	const bool bContinue = ComboIndex >= 0 && Now - LastAttackEndTime <= MeleeData->ComboResetTime;
	StartAttack(bContinue ? (ComboIndex + 1) % MeleeData->Attacks.Num() : 0);
	return true;
}

void UHVCombatComponent::StartAttack(int32 Index)
{
	UWorld* World = GetWorld();
	if (!World || !MeleeData || !MeleeData->Attacks.IsValidIndex(Index))
	{
		return;
	}
	FTimerManager& Timers = World->GetTimerManager();
	Timers.ClearTimer(HitTimer);
	Timers.ClearTimer(ChainTimer);
	Timers.ClearTimer(EndTimer);
	CloseHitWindow(); // a chained attack starts a fresh swing
	++AttackSerial;

	ComboIndex = Index;
	bAttacking = true;
	bChainOpen = false;
	const FHVMeleeAttack& Attack = MeleeData->Attacks[Index];
	const float Rate = FMath::Max(Attack.PlayRate, 0.1f);

	SoftLockOnTarget();
	SetMoveLock(MeleeData->bLockMovementWhileAttacking);
	PlayShake(MeleeData->AttackShake, MeleeData->AttackShakeScale);

	// BP equivalent: "Play Anim Montage". The montage plays on the AnimBP's slot (see Handover: DefaultSlot node).
	float Length = Attack.ChainOpenTime + 0.2f; // no montage set: still time the combo so the logic is testable
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (Attack.Montage)
			{
				CurrentMontage = Attack.Montage;
				Anim->Montage_Play(Attack.Montage, Rate);
				Length = Attack.Montage->GetPlayLength();
				// Montage ended / interrupted (a hit react, another montage) -> the hit window closes with it.
				// BP equivalent: the "On Interrupted" / "On Completed" pins of "Play Montage".
				FOnMontageEnded EndDelegate;
				EndDelegate.BindUObject(this, &UHVCombatComponent::HandleMontageEnded, AttackSerial);
				Anim->Montage_SetEndDelegate(EndDelegate, Attack.Montage);
			}
		}
	}

	// No anim notifies on the montages: the hit frame, chain window and end are plain timers.
	Timers.SetTimer(HitTimer, this, &UHVCombatComponent::DoHit, FMath::Max(Attack.HitTime / Rate, 0.01f), false);
	Timers.SetTimer(ChainTimer, this, &UHVCombatComponent::OpenChain, FMath::Max(Attack.ChainOpenTime / Rate, 0.01f), false);
	Timers.SetTimer(EndTimer, this, &UHVCombatComponent::EndAttack, FMath::Max(Length / Rate, 0.05f), false);

	OnAttackStarted.Broadcast(Index, Attack.Montage);
}

void UHVCombatComponent::OpenChain()
{
	bChainOpen = true;
	const UWorld* World = GetWorld();
	if (World && MeleeData && World->GetTimeSeconds() - LastPressTime <= MeleeData->BufferTime)
	{
		StartAttack((ComboIndex + 1) % MeleeData->Attacks.Num()); // a buffered press chains in
	}
}

void UHVCombatComponent::HandleMontageEnded(UAnimMontage* Montage, bool bInterrupted, int32 Serial)
{
	if (Serial != AttackSerial || !bAttacking)
	{
		return; // an older attack's montage (the combo chained on), or already over
	}
	CloseHitWindow();
	if (bInterrupted)
	{
		// Something else took the slot (hit react, death, another montage): the attack is over, not just its hit.
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(HitTimer);
			World->GetTimerManager().ClearTimer(ChainTimer);
			World->GetTimerManager().ClearTimer(EndTimer);
		}
		EndAttack();
		ComboIndex = -1;
	}
}

void UHVCombatComponent::EndAttack()
{
	CloseHitWindow();
	bAttacking = false;
	bChainOpen = false;
	CurrentMontage = nullptr;
	if (const UWorld* World = GetWorld())
	{
		LastAttackEndTime = World->GetTimeSeconds();
	}
	SetMoveLock(false);
}

void UHVCombatComponent::CancelAttack()
{
	if (!bAttacking)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(HitTimer);
		Timers.ClearTimer(ChainTimer);
		Timers.ClearTimer(EndTimer);
	}
	CloseHitWindow();
	++AttackSerial; // our own Montage_Stop below must not run HandleMontageEnded's cleanup a second time
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (CurrentMontage)
			{
				Anim->Montage_Stop(0.15f, CurrentMontage);
			}
		}
	}
	EndAttack();
	ComboIndex = -1; // a cut-off combo starts over
}

void UHVCombatComponent::DoHit()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	const FHVMeleeAttack* Attack = GetCurrentAttack();
	if (!World || !Owner || !Attack || !bAttacking)
	{
		return;
	}

	HitThisSwing.Reset();
	bShookThisSwing = false;

	if (Attack->TraceSource == EHVMeleeTraceSource::FrontSphere)
	{
		// Old mode: one sphere in front of the body at HitTime. BP equivalent: "Sphere Overlap Actors" (Pawn).
		const FVector Center = Owner->GetActorLocation() + Owner->GetActorForwardVector() * Attack->Reach;
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HVMeleeHit), false, Owner);
		World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeSphere(Attack->Radius), Params);
#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS // not on phones, see HVWeaponBase.cpp
		if (bDebugDraw || bDebugDrawAll)
		{
			DrawDebugSphere(World, Center, Attack->Radius, 12, FColor::Red, false, 0.4f);
		}
#endif
		for (const FOverlapResult& Overlap : Overlaps)
		{
			ProcessVictim(Overlap.GetActor(), Center, NAME_None);
		}
		return;
	}

	// Swept hit window: the box follows the striking hand / foot / weapon from HitTime for HitWindowLength, sweeping
	// the path between steps so a fast swing can't skip through a body. BP equivalent: an Anim Notify State whose
	// Tick does "Box Trace Multi" from the last socket position to the current one.
	bWindowOpen = true;
	bHavePrevCenter = false;
	ChosenSocket = NAME_None;
	TraceStep();
	const float Rate = FMath::Max(Attack->PlayRate, 0.1f);
	if (Attack->HitWindowLength <= 0.f || !bWindowOpen)
	{
		CloseHitWindow(); // single check at HitTime
		return;
	}
	FTimerManager& Timers = World->GetTimerManager();
	Timers.SetTimer(TraceTimer, this, &UHVCombatComponent::TraceStep, 1.f / FMath::Clamp(MeleeData->TraceRate, 10.f, 60.f), true);
	Timers.SetTimer(WindowEndTimer, this, &UHVCombatComponent::CloseHitWindow, Attack->HitWindowLength / Rate, false);
}

void UHVCombatComponent::CloseHitWindow()
{
	bWindowOpen = false;
	bHavePrevCenter = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TraceTimer);
		World->GetTimerManager().ClearTimer(WindowEndTimer);
	}
}

UPrimitiveComponent* UHVCombatComponent::FindHeldWeapon() const
{
	// A visible static mesh attached (directly or via a root) to a hand socket of the character mesh = a held lathi.
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh)
	{
		return nullptr;
	}
	TArray<UStaticMeshComponent*> StaticMeshes;
	GetOwner()->GetComponents(StaticMeshes);
	for (UStaticMeshComponent* Comp : StaticMeshes)
	{
		if (!Comp->GetStaticMesh() || !Comp->IsVisible())
		{
			continue;
		}
		for (const USceneComponent* Child = Comp; Child && Child->GetAttachParent(); Child = Child->GetAttachParent())
		{
			if (Child->GetAttachParent() == Mesh)
			{
				if (Child->GetAttachSocketName().ToString().Contains(TEXT("hand"), ESearchCase::IgnoreCase))
				{
					return Comp;
				}
				break;
			}
		}
	}
	return nullptr;
}

bool UHVCombatComponent::ComputeTraceBox(const FHVMeleeAttack& Attack, FVector& OutCenter, FQuat& OutRotation, FVector& OutHalfSize)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh)
	{
		return false;
	}
	OutHalfSize = Attack.TraceHalfSize;
	OutRotation = FQuat::Identity;

	EHVMeleeTraceSource Source = Attack.TraceSource;
	if (Source == EHVMeleeTraceSource::HeldWeapon)
	{
		if (const UPrimitiveComponent* Weapon = FindHeldWeapon())
		{
			// The weapon's bounds (a lathi swinging = a long box). BP equivalent: "Get Component Bounds".
			OutCenter = Weapon->Bounds.Origin;
			OutHalfSize = Weapon->Bounds.BoxExtent + Attack.TraceHalfSize * 0.5f;
			return true;
		}
		Source = EHVMeleeTraceSource::AutoLimb; // nothing in the hand: use the striking limb
	}
	if (Source == EHVMeleeTraceSource::Socket && !Attack.TraceSocket.IsNone() && Mesh->DoesSocketExist(Attack.TraceSocket))
	{
		const FVector A = Mesh->GetSocketLocation(Attack.TraceSocket);
		if (!Attack.TraceSocketEnd.IsNone() && Mesh->DoesSocketExist(Attack.TraceSocketEnd))
		{
			// Box from one socket to the other (forearm, hand to weapon tip).
			const FVector B = Mesh->GetSocketLocation(Attack.TraceSocketEnd);
			OutCenter = (A + B) * 0.5f;
			OutRotation = FRotationMatrix::MakeFromX(B - A).ToQuat();
			OutHalfSize.X += FVector::Dist(A, B) * 0.5f;
		}
		else
		{
			OutCenter = A;
			OutRotation = Mesh->GetSocketQuaternion(Attack.TraceSocket);
		}
		return true;
	}

	// AutoLimb: when the window opens, the limb pushed furthest forward is the one striking (fist out, foot out).
	if (ChosenSocket.IsNone() && MeleeData)
	{
		const FVector Base = GetOwner()->GetActorLocation();
		const FVector Forward = GetOwner()->GetActorForwardVector();
		float Best = -BIG_NUMBER;
		for (const FName& Candidate : MeleeData->AutoTraceSockets)
		{
			if (!Mesh->DoesSocketExist(Candidate))
			{
				continue;
			}
			const float Reach = FVector::DotProduct(Mesh->GetSocketLocation(Candidate) - Base, Forward);
			if (Reach > Best)
			{
				Best = Reach;
				ChosenSocket = Candidate;
			}
		}
	}
	if (ChosenSocket.IsNone())
	{
		return false;
	}
	OutCenter = Mesh->GetSocketLocation(ChosenSocket);
	return true;
}

void UHVCombatComponent::TraceStep()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	const FHVMeleeAttack* Attack = GetCurrentAttack();
	if (!bWindowOpen || !World || !Owner || !Attack || IsOwnerDead())
	{
		CloseHitWindow();
		return;
	}
	FVector Center;
	FQuat Rotation;
	FVector Half;
	if (!ComputeTraceBox(*Attack, Center, Rotation, Half))
	{
		return;
	}
	// Sweep from where the box was last step to where it is now. First step: a tiny sweep = an overlap test there.
	const FVector From = bHavePrevCenter ? PrevCenter : Center - Owner->GetActorForwardVector();
	PrevCenter = Center;
	bHavePrevCenter = true;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVMeleeSweep), false, Owner);
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, From, Center, Rotation, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(Half), Params);

#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS // not on phones, see HVWeaponBase.cpp
	if (bDebugDraw || bDebugDrawAll)
	{
		DrawDebugBox(World, Center, Half, Rotation, Hits.Num() > 0 ? FColor::Red : FColor::Yellow, false, 0.5f);
		DrawDebugLine(World, From, Center, FColor::Orange, false, 0.5f);
	}
#endif

	// One result per actor; the skeletal mesh hit wins over the capsule because it knows the BONE that was struck.
	TMap<AActor*, const FHitResult*> Best;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Victim = Hit.GetActor();
		if (!Victim)
		{
			continue;
		}
		const FHitResult** Existing = Best.Find(Victim);
		if (!Existing || ((*Existing)->BoneName.IsNone() && !Hit.BoneName.IsNone()))
		{
			Best.Add(Victim, &Hit);
		}
	}
	for (const TPair<AActor*, const FHitResult*>& Pair : Best)
	{
		const FVector Where = Pair.Value->bStartPenetrating ? Center : FVector(Pair.Value->ImpactPoint);
		ProcessVictim(Pair.Key, Where, Pair.Value->BoneName);
	}
}

void UHVCombatComponent::ProcessVictim(AActor* Victim, const FVector& HitLocation, FName HitBone)
{
	AActor* Owner = GetOwner();
	const FHVMeleeAttack* Attack = GetCurrentAttack();
	if (!Victim || Victim == Owner || !Attack)
	{
		return;
	}
	// Each body only once per swing, however many steps the box overlaps it.
	if (HitThisSwing.ContainsByPredicate([Victim](const TWeakObjectPtr<AActor>& W) { return W.Get() == Victim; }))
	{
		return;
	}
	HitThisSwing.Add(Victim);
	const UHVHealthComponent* VictimHealth = Victim->FindComponentByClass<UHVHealthComponent>();
	if (!VictimHealth || !VictimHealth->CanBeHitBy(Owner))
	{
		return; // no health, same team (the player hitting his own gang still lands: step F), dead, or gave up
	}
	AController* InstigatorController = Cast<APawn>(Owner) ? Cast<APawn>(Owner)->GetController() : nullptr;
	const AHVCharacterBase* OwnerChar = Cast<AHVCharacterBase>(Owner);
	const float Damage = Attack->Damage * (OwnerChar ? OwnerChar->OutgoingDamageScale : 1.f); // OutgoingDamageScale (gang followers 0.5)
	UGameplayStatics::ApplyDamage(Victim, Damage, InstigatorController, Owner, UDamageType::StaticClass());
	if (UHVCombatComponent* VictimCombat = Victim->FindComponentByClass<UHVCombatComponent>())
	{
		VictimCombat->ReceiveHit(Owner, Attack->KnockbackImpulse, Attack->VictimHitReact, HitLocation, HitBone);
	}
	ApplyHitStop(Victim);
	OnMeleeHit.Broadcast(Victim, Attack->Damage);
	if (!bShookThisSwing && MeleeData)
	{
		bShookThisSwing = true;
		PlayShake(MeleeData->HitShake, MeleeData->HitShakeScale); // once per swing, however many victims
	}
}

void UHVCombatComponent::ReceiveHit(AActor* Attacker, float ShoveImpulse, UAnimMontage* HitReactOverride, FVector HitLocation, FName HitBone)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || IsOwnerDead())
	{
		return;
	}
	CancelAttack();
	OnHitReceived.Broadcast(Attacker);
	if (MeleeData)
	{
		PlayShake(MeleeData->DamageShake, MeleeData->DamageShakeScale);
	}

	// Shove away from the attacker: a velocity change on the movement component (stays "grounded", no jump anim).
	if (Attacker && ShoveImpulse > 0.f)
	{
		if (const ACharacter* Character = Cast<ACharacter>(Owner))
		{
			FVector Away = (Owner->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
			Character->GetCharacterMovement()->AddImpulse(Away * ShoveImpulse, true);
		}
	}

	// The attacker's attack decides the reaction; fall back to this fighter's default one; with no montage at all, the
	// struck body part flinches (procedural, see UHVHitReactComponent).
	UAnimMontage* React = HitReactOverride ? HitReactOverride : (MeleeData ? MeleeData->HitReactMontage.Get() : nullptr);
	bool bReacted = false;
	if (React)
	{
		if (const ACharacter* Character = Cast<ACharacter>(Owner))
		{
			if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
			{
				bReacted = Anim->Montage_Play(React) > 0.f;
			}
		}
	}
	if (!bReacted)
	{
		if (UHVHitReactComponent* HitReact = Owner->FindComponentByClass<UHVHitReactComponent>())
		{
			const FVector Where = HitLocation.IsZero() ? Owner->GetActorLocation() + FVector(0.f, 0.f, 50.f) : HitLocation;
			const FVector Push = Attacker ? (Owner->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D() : -Owner->GetActorForwardVector();
			HitReact->Flinch(HitBone, Where, Push, true);
		}
	}

	if (MeleeData)
	{
		if (MeleeData->StaggerTime > 0.f)
		{
			bStaggered = true;
			World->GetTimerManager().SetTimer(StaggerTimer, this, &UHVCombatComponent::EndStagger, MeleeData->StaggerTime, false);
		}
	}
}

void UHVCombatComponent::EndStagger()
{
	bStaggered = false;
}

void UHVCombatComponent::ApplyHitStop(AActor* Victim)
{
	UWorld* World = GetWorld();
	if (!bEnableHitStop || !MeleeData || MeleeData->HitStopTime <= 0.f || !World || !Victim)
	{
		return;
	}
	// BP equivalent: "Set Custom Time Dilation" on both actors, then a Delay to put it back.
	const bool bAlreadyStopped = World->GetTimerManager().IsTimerActive(HitStopTimer);
	if (HitStopVictim.IsValid() && HitStopVictim.Get() != Victim)
	{
		HitStopVictim->CustomTimeDilation = 1.f; // a second victim in the same swing: free the first one
	}
	GetOwner()->CustomTimeDilation = MeleeData->HitStopDilation;
	Victim->CustomTimeDilation = MeleeData->HitStopDilation;
	HitStopVictim = Victim;
	World->GetTimerManager().SetTimer(HitStopTimer, this, &UHVCombatComponent::EndHitStop, MeleeData->HitStopTime, false);
	if (!bAlreadyStopped)
	{
		// The attacker's montage nearly froze for HitStopTime, but our timers run on world time: push them so the
		// rest of the swing (window end, chain, end) stays in sync with the animation.
		PushAttackTimers(MeleeData->HitStopTime * (1.f - MeleeData->HitStopDilation));
	}
}

void UHVCombatComponent::PushAttackTimers(float Extra)
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	auto Push = [this, &Timers, Extra](FTimerHandle& Handle, void (UHVCombatComponent::*Fn)())
	{
		const float Remaining = Timers.GetTimerRemaining(Handle);
		if (Remaining > 0.f)
		{
			Timers.SetTimer(Handle, this, Fn, Remaining + Extra, false);
		}
	};
	Push(WindowEndTimer, &UHVCombatComponent::CloseHitWindow);
	Push(ChainTimer, &UHVCombatComponent::OpenChain);
	Push(EndTimer, &UHVCombatComponent::EndAttack);
}

void UHVCombatComponent::EndHitStop()
{
	if (GetOwner())
	{
		GetOwner()->CustomTimeDilation = 1.f;
	}
	if (HitStopVictim.IsValid())
	{
		HitStopVictim->CustomTimeDilation = 1.f;
	}
}

void UHVCombatComponent::SoftLockOnTarget()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || !MeleeData || MeleeData->SoftLockRange <= 0.f)
	{
		return;
	}
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVSoftLock), false, Owner);
	World->OverlapMultiByObjectType(Overlaps, Owner->GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(MeleeData->SoftLockRange), Params);

	const float MinDot = FMath::Cos(FMath::DegreesToRadians(MeleeData->SoftLockHalfAngle));
	AActor* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		const UHVHealthComponent* Health = Candidate ? Candidate->FindComponentByClass<UHVHealthComponent>() : nullptr;
		if (!Health || !Health->CanBeDamagedBy(Owner))
		{
			continue;
		}
		const FVector To = Candidate->GetActorLocation() - Owner->GetActorLocation();
		const float Distance = To.Size2D();
		if (Distance < BestDistance && FVector::DotProduct(Owner->GetActorForwardVector(), To.GetSafeNormal2D()) >= MinDot)
		{
			BestDistance = Distance;
			Best = Candidate;
		}
	}
	if (Best)
	{
		const FVector To = Best->GetActorLocation() - Owner->GetActorLocation();
		Owner->SetActorRotation(FRotator(0.f, To.Rotation().Yaw, 0.f));
	}
}

void UHVCombatComponent::PlayShake(TSubclassOf<UCameraShakeBase> Shake, float Scale)
{
	// Only the player has a camera to shake. BP equivalent: Player Controller > "Client Start Camera Shake".
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr)
	{
		if (Shake && Scale > 0.f)
		{
			PC->ClientStartCameraShake(Shake, Scale);
		}
	}
}

void UHVCombatComponent::SetMoveLock(bool bLock)
{
	// Only a player-controlled pawn needs its input blocked. Counted by the controller, so keep our own flag balanced.
	if (bLock == bMoveLocked)
	{
		return;
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr)
	{
		PC->SetIgnoreMoveInput(bLock);
		bMoveLocked = bLock;
	}
}

