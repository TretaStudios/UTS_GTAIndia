#include "Cover/HVSquadSubsystem.h"

#include "Core/HVCharacterBase.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Engine/World.h"

void UHVSquadSubsystem::Prune(TArray<TWeakObjectPtr<AActor>>& Holders) const
{
	Holders.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
	{
		const AHVCharacterBase* Character = Cast<AHVCharacterBase>(Weak.Get());
		return !Weak.IsValid() || (Character && Character->IsDead());
	});
}

bool UHVSquadSubsystem::TryTakePeekToken(EHVTeam Team, AActor* Holder)
{
	if (!Holder)
	{
		return false;
	}
	TArray<TWeakObjectPtr<AActor>>& Holders = PeekHolders.FindOrAdd(Team);
	Prune(Holders);
	if (Holders.Contains(Holder))
	{
		return true;
	}
	const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	const int32 Max = Cover ? Cover->GetTuning()->PeekTokensPerTeam : 2;
	if (Holders.Num() >= Max)
	{
		return false;
	}
	Holders.Add(Holder);
	return true;
}

void UHVSquadSubsystem::ReleasePeekToken(AActor* Holder)
{
	for (TPair<EHVTeam, TArray<TWeakObjectPtr<AActor>>>& Pair : PeekHolders)
	{
		Pair.Value.Remove(Holder);
	}
}

bool UHVSquadSubsystem::IsOrderLive(const FCoverFireOrder& Order) const
{
	const AHVCharacterBase* Mover = Cast<AHVCharacterBase>(Order.Mover.Get());
	const AHVCharacterBase* Target = Cast<AHVCharacterBase>(Order.Target.Get());
	return Order.Mover.IsValid() && Order.Target.IsValid() && GetWorld()->GetTimeSeconds() < Order.Until
		&& !(Mover && Mover->IsDead()) && !(Target && Target->IsDead());
}

bool UHVSquadSubsystem::RequestCoverFire(EHVTeam Team, AActor* Mover, AActor* Target, float Duration)
{
	if (!Mover || !Target)
	{
		return false;
	}
	FCoverFireOrder& Order = CoverFireOrders.FindOrAdd(Team);
	if (IsOrderLive(Order) && Order.Mover.Get() != Mover)
	{
		return false; // someone else is already being covered: one at a time keeps the fight readable
	}
	const bool bSameMover = Order.Mover.Get() == Mover && IsOrderLive(Order);
	Order.Mover = Mover;
	Order.Target = Target;
	Order.Until = GetWorld()->GetTimeSeconds() + Duration;
	if (!bSameMover)
	{
		Order.Coverer.Reset();
	}
	return true;
}

void UHVSquadSubsystem::EndCoverFire(AActor* Mover)
{
	for (TPair<EHVTeam, FCoverFireOrder>& Pair : CoverFireOrders)
	{
		if (Pair.Value.Mover.Get() == Mover)
		{
			Pair.Value = FCoverFireOrder(); // the coverer sees it end on his next tick
		}
	}
}

bool UHVSquadSubsystem::ClaimCoverFire(EHVTeam Team, AActor* Coverer, AActor*& OutTarget, float& OutUntil)
{
	FCoverFireOrder* Order = CoverFireOrders.Find(Team);
	if (!Order || !Coverer || !IsOrderLive(*Order) || Order->Mover.Get() == Coverer)
	{
		return false;
	}
	const AHVCharacterBase* Current = Cast<AHVCharacterBase>(Order->Coverer.Get());
	if (Order->Coverer.IsValid() && Order->Coverer.Get() != Coverer && !(Current && Current->IsDead()))
	{
		return false; // already taken by a teammate
	}
	Order->Coverer = Coverer;
	OutTarget = Order->Target.Get();
	OutUntil = Order->Until;
	return true;
}

bool UHVSquadSubsystem::IsCoverFireActiveFor(AActor* Coverer) const
{
	for (const TPair<EHVTeam, FCoverFireOrder>& Pair : CoverFireOrders)
	{
		if (Pair.Value.Coverer.Get() == Coverer && IsOrderLive(Pair.Value))
		{
			return true;
		}
	}
	return false;
}

void UHVSquadSubsystem::ReleaseCoverFire(AActor* Coverer)
{
	for (TPair<EHVTeam, FCoverFireOrder>& Pair : CoverFireOrders)
	{
		if (Pair.Value.Coverer.Get() == Coverer)
		{
			Pair.Value.Coverer.Reset();
		}
	}
}

FString UHVSquadSubsystem::DescribeCoverFire(EHVTeam Team) const
{
	const FCoverFireOrder* Order = CoverFireOrders.Find(Team);
	if (!Order || !IsOrderLive(*Order))
	{
		return FString(TEXT("-"));
	}
	return FString::Printf(TEXT("%s covered by %s"), *Order->Mover->GetName(),
		Order->Coverer.IsValid() ? *Order->Coverer->GetName() : TEXT("(nobody yet)"));
}

int32 UHVSquadSubsystem::GetPeekCount(EHVTeam Team) const
{
	const TArray<TWeakObjectPtr<AActor>>* Holders = PeekHolders.Find(Team);
	int32 Count = 0;
	if (Holders)
	{
		for (const TWeakObjectPtr<AActor>& Weak : *Holders)
		{
			const AHVCharacterBase* Character = Cast<AHVCharacterBase>(Weak.Get());
			Count += Weak.IsValid() && !(Character && Character->IsDead()) ? 1 : 0;
		}
	}
	return Count;
}
