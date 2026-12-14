// Team coordination for gunfights (Docs/Combat/Plan_Cover.md). Step 2: PEEK TOKENS - at most N shooters per team
// out of cover at once, so a fight reads as "two pop up, two duck" instead of everyone shooting at once (and the
// player gets a window to move). Step D (Cover v2) adds COVERING FIRE: a mover posts an order, one teammate in cover
// claims it and fires at the target until the mover is safe (bounding overwatch).
// Dead or destroyed holders are dropped automatically, so a token can never get stuck.
// BP equivalent: a manager Blueprint with a Map<Team, Array<Actor>> and Try Take / Release functions.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/HVTypes.h"
#include "HVSquadSubsystem.generated.h"

UCLASS()
class GTAINDIA_API UHVSquadSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Take a peek token for Team (true if Holder already has one). Max = DA_CoverTuning -> Peek Tokens Per Team. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	bool TryTakePeekToken(EHVTeam Team, AActor* Holder);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void ReleasePeekToken(AActor* Holder);

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	int32 GetPeekCount(EHVTeam Team) const;

	// --- Covering fire (step D): one order per team at a time ("I'm moving, cover me" -> one teammate fires) ---

	/** Mover (a gunman changing cover, or the player) asks his team to keep Target's head down for Duration. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	bool RequestCoverFire(EHVTeam Team, AActor* Mover, AActor* Target, float Duration);

	/** The mover is safe (reached cover): the order ends. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void EndCoverFire(AActor* Mover);

	/** A teammate in cover takes the open order (true if he has it). Never the mover himself. */
	bool ClaimCoverFire(EHVTeam Team, AActor* Coverer, AActor*& OutTarget, float& OutUntil);

	/** Still an active order held by Coverer? */
	bool IsCoverFireActiveFor(AActor* Coverer) const;

	void ReleaseCoverFire(AActor* Coverer);

	/** For the dev menu: "mover -> coverer" or empty. */
	FString DescribeCoverFire(EHVTeam Team) const;

private:
	void Prune(TArray<TWeakObjectPtr<AActor>>& Holders) const;

	TMap<EHVTeam, TArray<TWeakObjectPtr<AActor>>> PeekHolders;

	struct FCoverFireOrder
	{
		TWeakObjectPtr<AActor> Mover;
		TWeakObjectPtr<AActor> Target;
		TWeakObjectPtr<AActor> Coverer;
		float Until = 0.f;
	};
	TMap<EHVTeam, FCoverFireOrder> CoverFireOrders;
	bool IsOrderLive(const FCoverFireOrder& Order) const;
};
