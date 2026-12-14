#include "Combat/HVWeaponPickup.h"

#include "Combat/HVGunData.h"
#include "Combat/HVInventoryComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

AHVWeaponPickup::AHVWeaponPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
	SetRootComponent(PickupSphere);
	PickupSphere->InitSphereRadius(PickupRadius);
	PickupSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic")); // overlaps pawns only matter; nothing blocks
	PickupSphere->SetGenerateOverlapEvents(true);

	PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
	PickupMesh->SetupAttachment(PickupSphere);
	PickupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupMesh->SetCastShadow(false);

	PickupSkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("PickupSkeletalMesh"));
	PickupSkeletalMesh->SetupAttachment(PickupSphere);
	PickupSkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupSkeletalMesh->SetCastShadow(false);
	PickupSkeletalMesh->SetGenerateOverlapEvents(false);
	PickupSkeletalMesh->SetComponentTickEnabled(false); // a prop lying on the floor: never animates
	PickupSkeletalMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AHVWeaponPickup::BeginPlay()
{
	Super::BeginPlay();
	PickupSphere->SetSphereRadius(PickupRadius);
	if (bUseDataStartState && GunData)
	{
		State = GunData->MakeStartState();
	}
	PickupSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &AHVWeaponPickup::HandleBeginOverlap);
}

void AHVWeaponPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ArmTimer);
	Super::EndPlay(EndPlayReason);
}

void AHVWeaponPickup::InitializeAsDrop(UHVGunDataAsset* InData, const FHVWeaponState& InState, float PickupDelay)
{
	GunData = InData;
	State = InState;
	bUseDataStartState = false; // BeginPlay must not reset the state we were given
	if (PickupDelay > 0.f)
	{
		bArmed = false;
		GetWorldTimerManager().SetTimer(ArmTimer, this, &AHVWeaponPickup::EnableAfterDelay, PickupDelay, false);
	}
	OnSpawnedAsDrop();
}

void AHVWeaponPickup::EnableAfterDelay()
{
	bArmed = true;
	// Someone may be standing on it already (they just dropped it): BeginOverlap will not fire again, so look now.
	if (bAutoPickup)
	{
		TArray<AActor*> Overlapping;
		PickupSphere->GetOverlappingActors(Overlapping, APawn::StaticClass());
		for (AActor* Actor : Overlapping)
		{
			if (TryPickup(Actor))
			{
				return;
			}
		}
	}
}

void AHVWeaponPickup::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bAutoPickup && OtherActor)
	{
		TryPickup(OtherActor);
	}
}

bool AHVWeaponPickup::TryPickup(AActor* Picker)
{
	if (!bArmed || !GunData || !Picker)
	{
		return false;
	}
	UHVInventoryComponent* Inventory = Picker->FindComponentByClass<UHVInventoryComponent>();
	if (!Inventory)
	{
		return false; // NPCs and props just walk through
	}

	bool bTaken = false;
	if (bAmmoOnly)
	{
		if (Inventory->HasWeapon(GunData->WeaponId))
		{
			Inventory->AddAmmo(GunData->WeaponId, AmmoRounds);
			bTaken = true;
		}
	}
	else
	{
		bTaken = Inventory->AddWeaponWithState(GunData->WeaponId, State, bEquipOnPickup);
	}

	if (bTaken)
	{
		OnPickedUp(Picker);
		Destroy();
	}
	return bTaken;
}
