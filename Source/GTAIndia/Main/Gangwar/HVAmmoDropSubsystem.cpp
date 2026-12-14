#include "Gangwar/HVAmmoDropSubsystem.h"

#include "Combat/HVAmmoPickup.h"
#include "Combat/HVGunData.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponData.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Gangwar/HVAmmoDropTuning.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float GTraceStartLift = 50.f; // start the floor trace a little above the body

	UHVInventoryComponent* GetPlayerInventory(const UObject* WorldContext, APawn*& OutPawn)
	{
		OutPawn = UGameplayStatics::GetPlayerPawn(WorldContext, 0); // BP: Get Player Pawn
		return OutPawn ? OutPawn->FindComponentByClass<UHVInventoryComponent>() : nullptr;
	}
}

bool UHVAmmoDropSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UHVAmmoDropSubsystem::Prewarm()
{
	const UHVAmmoDropTuning* T = UHVAmmoDropTuning::Get(GetWorld());
	if (!T->bEnabled)
	{
		return;
	}
	UWorld* World = GetWorld();
	UClass* BoxClass = T->PickupClass ? T->PickupClass.Get() : AHVAmmoPickup::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	while (Pool.Num() < T->MaxActiveDrops)
	{
		// Spawned once, hidden, collision off (the box's constructor does that). BP: Spawn Actor from Class.
		AHVAmmoPickup* Box = World->SpawnActor<AHVAmmoPickup>(BoxClass, FTransform::Identity, Params);
		if (!Box)
		{
			break;
		}
		Pool.Add(Box);
	}
}

int32 UHVAmmoDropSubsystem::GetActiveCount() const
{
	int32 Count = 0;
	for (const AHVAmmoPickup* Box : Pool)
	{
		Count += (Box && Box->IsDropActive()) ? 1 : 0;
	}
	return Count;
}

void UHVAmmoDropSubsystem::ClearAll()
{
	for (AHVAmmoPickup* Box : Pool)
	{
		if (Box)
		{
			Box->DeactivateDrop();
		}
	}
	MissStreak = 0;
}

bool UHVAmmoDropSubsystem::PickWeapon(const UHVAmmoDropTuning* T, FName& OutWeaponId, int32& OutRounds, float& OutReserveFraction) const
{
	APawn* Player = nullptr;
	const UHVInventoryComponent* Inventory = GetPlayerInventory(this, Player);
	if (!Inventory)
	{
		return false;
	}

	// Weighted random among owned guns that still have room. BP equivalent: a ForEach that builds a weight list,
	// then "Random Float in Range (0, Total)" and walk the list.
	struct FCandidate { const FHVAmmoDropRule* Rule; float Weight; };
	TArray<FCandidate, TInlineAllocator<4>> Candidates;
	int64 ReserveSum = 0;
	int64 MaxSum = 0;
	float TotalWeight = 0.f;
	for (const FHVAmmoDropRule& Rule : T->Rules)
	{
		const FHVOwnedWeapon* Mine = Inventory->FindOwned(Rule.WeaponId);
		const FHVWeaponEntry* Entry = Inventory->FindEntry(Rule.WeaponId);
		if (!Mine || !Entry || !Entry->GunData || Rule.Weight <= 0.f)
		{
			continue; // not owned, or not a gun
		}
		const int32 MaxReserve = Entry->GunData->MaxReserve;
		ReserveSum += Mine->State.AmmoReserve;
		MaxSum += MaxReserve;
		if (Mine->State.AmmoReserve >= MaxReserve && !T->bCollectWhenFull)
		{
			continue; // full: a box for it would be wasted
		}
		const float W = Rule.Weight * (Inventory->GetEquippedId() == Rule.WeaponId ? T->EquippedWeightMultiplier : 1.f);
		if (W > 0.f)
		{
			Candidates.Add({ &Rule, W });
			TotalWeight += W;
		}
	}
	OutReserveFraction = MaxSum > 0 ? float(double(ReserveSum) / double(MaxSum)) : 1.f;
	if (Candidates.Num() == 0 || TotalWeight <= 0.f)
	{
		return false;
	}
	float Roll = FMath::FRandRange(0.f, TotalWeight);
	const FHVAmmoDropRule* Picked = Candidates.Last().Rule;
	for (const FCandidate& C : Candidates)
	{
		Roll -= C.Weight;
		if (Roll <= 0.f)
		{
			Picked = C.Rule;
			break;
		}
	}
	OutWeaponId = Picked->WeaponId;
	OutRounds = FMath::RandRange(FMath::Max(1, Picked->MinRounds), FMath::Max(Picked->MinRounds, Picked->MaxRounds));
	return true;
}

bool UHVAmmoDropSubsystem::TryDropForKill(AActor* Victim)
{
	const UHVAmmoDropTuning* T = UHVAmmoDropTuning::Get(GetWorld());
	if (!Victim || !T->bEnabled || DevMode == EHVAmmoDropDevMode::Off)
	{
		return false;
	}
	FName WeaponId;
	int32 Rounds = 0;
	float Fraction = 1.f;
	if (!PickWeapon(T, WeaponId, Rounds, Fraction))
	{
		return false; // nothing needed: not counted as a miss
	}
	++TotalRolls;
	const float Chance = Fraction < T->LowAmmoFraction ? T->LowAmmoChance : T->DropChance;
	const bool bPity = T->PityAfterMisses > 0 && MissStreak >= T->PityAfterMisses;
	const bool bDrop = DevMode == EHVAmmoDropDevMode::Always || bPity || FMath::FRand() < Chance;
	if (!bDrop)
	{
		++MissStreak;
		return false;
	}
	if (!PlaceBox(T, Victim->GetActorLocation(), Victim, WeaponId, Rounds))
	{
		return false;
	}
	MissStreak = 0;
	++TotalDrops;
	return true;
}

bool UHVAmmoDropSubsystem::ForceDropAt(const FVector& Location)
{
	const UHVAmmoDropTuning* T = UHVAmmoDropTuning::Get(GetWorld());
	FName WeaponId;
	int32 Rounds = 0;
	float Fraction = 1.f;
	if (!PickWeapon(T, WeaponId, Rounds, Fraction))
	{
		UE_LOG(LogTemp, Log, TEXT("HVAmmoDrop: nothing to drop (no owned gun in DA_AmmoDrops Rules, or all full)."));
		return false;
	}
	const bool bPlaced = PlaceBox(T, Location, nullptr, WeaponId, Rounds);
	TotalDrops += bPlaced ? 1 : 0;
	return bPlaced;
}

AHVAmmoPickup* UHVAmmoDropSubsystem::GetFreeBox(const UHVAmmoDropTuning* T)
{
	Prewarm();
	AHVAmmoPickup* Oldest = nullptr;
	int32 Active = 0;
	for (AHVAmmoPickup* Box : Pool)
	{
		if (!Box)
		{
			continue;
		}
		if (Box->IsDropActive())
		{
			++Active;
			if (!Oldest || Box->GetActivatedTime() < Oldest->GetActivatedTime())
			{
				Oldest = Box;
			}
		}
	}
	if (Active < T->MaxActiveDrops)
	{
		for (AHVAmmoPickup* Box : Pool)
		{
			if (Box && !Box->IsDropActive())
			{
				return Box;
			}
		}
	}
	// Cap reached: recycle the oldest box on the floor.
	if (Oldest)
	{
		Oldest->DeactivateDrop();
	}
	return Oldest;
}

bool UHVAmmoDropSubsystem::PlaceBox(const UHVAmmoDropTuning* T, const FVector& Around, const AActor* IgnoreActor, FName WeaponId, int32 Rounds)
{
	AHVAmmoPickup* Box = GetFreeBox(T);
	UWorld* World = GetWorld();
	if (!Box || !World)
	{
		return false;
	}
	APawn* Player = nullptr;
	GetPlayerInventory(this, Player);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVAmmoDrop), false);
	Params.AddIgnoredActor(Box);
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}
	if (Player)
	{
		Params.AddIgnoredActor(Player);
	}
	// WorldStatic only: the floor and walls of L_Basti. (WorldDynamic would also hit the other boxes' spheres.)
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);

	// Scatter a little, but never through a wall. BP equivalent: Line Trace For Objects.
	const FVector2D Offset2D = FMath::RandPointInCircle(T->ScatterRadius);
	FVector Spot = Around + FVector(Offset2D.X, Offset2D.Y, 0.f);
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Around, Spot, Objects, Params))
	{
		Spot = Around;
	}
	// Down to the floor.
	const FVector Start = Spot + FVector(0.f, 0.f, GTraceStartLift);
	const FVector End = Spot - FVector(0.f, 0.f, T->FloorTraceDepth);
	FVector Location = Spot;
	if (World->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params))
	{
		Location = Hit.ImpactPoint + FVector(0.f, 0.f, T->FloorOffset);
	}
	Box->ActivateDrop(Location, WeaponId, Rounds, T);
	return true;
}
