#include "Combat/HVAmmoPickup.h"

#include "Combat/HVGunData.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponData.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/HVPlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Gangwar/HVAmmoDropTuning.h"
#include "TimerManager.h"
#include "UI/HVHUDWidget.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float GRetryInterval = 0.5f;
}

AHVAmmoPickup::AHVAmmoPickup()
{
	PrimaryActorTick.bCanEverTick = false; // timers only

	PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
	SetRootComponent(PickupSphere);
	PickupSphere->InitSphereRadius(90.f);
	PickupSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PickupSphere->SetGenerateOverlapEvents(true);
	PickupSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision); // pooled: off until ActivateDrop

	BoxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoxMesh"));
	BoxMesh->SetupAttachment(PickupSphere);
	BoxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoxMesh->SetGenerateOverlapEvents(false);
	BoxMesh->SetCastShadow(false); // mobile: no extra shadow draw
	BoxMesh->SetRelativeScale3D(FVector(0.3f, 0.2f, 0.15f)); // 30 x 20 x 15 cm "ammo tin"
	// Placeholder look (approved): the engine cube. BP equivalent: pick the Static Mesh in the Details panel.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		BoxMesh->SetStaticMesh(Cube.Object);
	}

	SetActorHiddenInGame(true);
}

void AHVAmmoPickup::BeginPlay()
{
	Super::BeginPlay();
	// BP equivalent: "On Component Begin Overlap (PickupSphere)".
	PickupSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &AHVAmmoPickup::HandleBeginOverlap);
}

void AHVAmmoPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearTimers();
	Super::EndPlay(EndPlayReason);
}

void AHVAmmoPickup::ClearTimers()
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& TM = World->GetTimerManager();
		TM.ClearTimer(LifeTimer);
		TM.ClearTimer(BlinkStartTimer);
		TM.ClearTimer(BlinkTimer);
		TM.ClearTimer(RetryTimer);
	}
}

void AHVAmmoPickup::ActivateDrop(const FVector& Location, FName InWeaponId, int32 InRounds, const UHVAmmoDropTuning* Tuning)
{
	ClearTimers();
	WeaponId = InWeaponId;
	Rounds = FMath::Max(1, InRounds);
	bCollectWhenFull = Tuning->bCollectWhenFull;
	ToastFormat = Tuning->ToastFormat;
	ToastSeconds = Tuning->ToastSeconds;
	BlinkInterval = FMath::Max(0.05f, Tuning->BlinkInterval);
	ActivatedTime = GetWorld()->GetTimeSeconds();
	bDropActive = true;

	SetActorLocationAndRotation(Location, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	PickupSphere->SetSphereRadius(Tuning->PickupRadius);
	BoxMesh->SetVisibility(true);
	SetActorHiddenInGame(false);
	// BP equivalent: Set Collision Enabled (Query Only). Overlaps fire for whoever is already inside.
	PickupSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	if (Tuning->Lifetime > 0.f)
	{
		FTimerManager& TM = GetWorldTimerManager();
		TM.SetTimer(LifeTimer, this, &AHVAmmoPickup::Expire, Tuning->Lifetime, false);
		const float BlinkAt = Tuning->Lifetime - Tuning->BlinkSeconds;
		if (Tuning->BlinkSeconds > 0.f)
		{
			if (BlinkAt > 0.f)
			{
				TM.SetTimer(BlinkStartTimer, this, &AHVAmmoPickup::StartBlink, BlinkAt, false);
			}
			else
			{
				StartBlink();
			}
		}
	}
	OnDropActivated();
	// The player may already be standing there (teleported boxes don't always fire BeginOverlap).
	PickupSphere->UpdateOverlaps();
	if (bDropActive)
	{
		RetryOverlap();
	}
}

void AHVAmmoPickup::DeactivateDrop()
{
	ClearTimers();
	bDropActive = false;
	PickupSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorHiddenInGame(true);
}

void AHVAmmoPickup::StartBlink()
{
	// BP equivalent: Set Timer by Event (looping) -> Toggle Visibility.
	GetWorldTimerManager().SetTimer(BlinkTimer, this, &AHVAmmoPickup::ToggleBlink, BlinkInterval, true);
}

void AHVAmmoPickup::ToggleBlink()
{
	BoxMesh->ToggleVisibility();
}

void AHVAmmoPickup::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bDropActive && OtherActor && !TryCollect(OtherActor))
	{
		const APawn* Pawn = Cast<APawn>(OtherActor);
		if (Pawn && Pawn->IsPlayerControlled() && !GetWorldTimerManager().IsTimerActive(RetryTimer))
		{
			// Full right now: keep checking while he stands on it (he may fire and make room).
			GetWorldTimerManager().SetTimer(RetryTimer, this, &AHVAmmoPickup::RetryOverlap, GRetryInterval, true);
		}
	}
}

void AHVAmmoPickup::RetryOverlap()
{
	if (!bDropActive)
	{
		GetWorldTimerManager().ClearTimer(RetryTimer);
		return;
	}
	TArray<AActor*> Overlapping;
	PickupSphere->GetOverlappingActors(Overlapping, APawn::StaticClass());
	bool bPlayerOn = false;
	for (AActor* Actor : Overlapping)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		if (Pawn && Pawn->IsPlayerControlled())
		{
			bPlayerOn = true;
			if (TryCollect(Actor))
			{
				return;
			}
		}
	}
	if (!bPlayerOn)
	{
		GetWorldTimerManager().ClearTimer(RetryTimer); // he walked off: BeginOverlap takes over again
	}
}

bool AHVAmmoPickup::TryCollect(AActor* Picker)
{
	const APawn* Pawn = Cast<APawn>(Picker);
	if (!bDropActive || !Pawn || !Pawn->IsPlayerControlled())
	{
		return false; // allies, Bhai and cops walk through
	}
	UHVInventoryComponent* Inventory = Picker->FindComponentByClass<UHVInventoryComponent>();
	const FHVOwnedWeapon* Mine = Inventory ? Inventory->FindOwned(WeaponId) : nullptr;
	if (!Mine)
	{
		return false; // gun dropped since the box appeared: leave it
	}
	const FHVWeaponEntry* Entry = Inventory->FindEntry(WeaponId);
	const int32 MaxReserve = (Entry && Entry->GunData) ? Entry->GunData->MaxReserve : TNumericLimits<int32>::Max();
	const int32 Room = FMath::Max(0, MaxReserve - Mine->State.AmmoReserve);
	if (Room <= 0 && !bCollectWhenFull)
	{
		return false;
	}
	const int32 Added = FMath::Min(Rounds, Room);
	Inventory->AddAmmo(WeaponId, Rounds); // clamps to MaxReserve itself; the gun in hand auto-reloads if empty

	if (!ToastFormat.IsEmpty())
	{
		const AHVPlayerController* PC = Cast<AHVPlayerController>(Pawn->GetController());
		if (PC && PC->GetHUDWidget())
		{
			FFormatNamedArguments Args;
			Args.Add(TEXT("Rounds"), Added);
			Args.Add(TEXT("Weapon"), (Entry && !Entry->DisplayName.IsEmpty()) ? Entry->DisplayName : FText::FromName(WeaponId));
			PC->GetHUDWidget()->ShowToast(FText::Format(ToastFormat, Args), ToastSeconds); // BP: Format Text
		}
	}
	OnAmmoPickedUp(Picker, WeaponId, Added);
	DeactivateDrop();
	return true;
}
