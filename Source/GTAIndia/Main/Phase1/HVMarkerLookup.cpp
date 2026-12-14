#include "Phase1/HVMarkerLookup.h"

#include "Combat/HVHealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Phase1/HVMarkerPointComponent.h"

UHVMarkerPointComponent* UHVMarkerLookup::FindMarkerPoint(const UWorld* World, FName Id, bool bOnPawn)
{
	if (!World || Id.IsNone())
	{
		return nullptr;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (bOnPawn && !It->IsA<APawn>())
		{
			continue;
		}
		TArray<UHVMarkerPointComponent*> Points;
		It->GetComponents<UHVMarkerPointComponent>(Points);
		for (UHVMarkerPointComponent* Point : Points)
		{
			if (Point->TargetId == Id)
			{
				return Point;
			}
		}
	}
	return nullptr;
}

AActor* UHVMarkerLookup::FindMarkerActor(const UObject* WorldContext, FName Id, bool bNeedsHealth)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || Id.IsNone())
	{
		return nullptr;
	}
	AActor* Tagged = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (bNeedsHealth && !Actor->FindComponentByClass<UHVHealthComponent>())
		{
			continue;
		}
		TArray<UHVMarkerPointComponent*> Points;
		Actor->GetComponents<UHVMarkerPointComponent>(Points);
		for (const UHVMarkerPointComponent* Point : Points)
		{
			if (Point->TargetId == Id)
			{
				return Actor; // 1) a marker point wins
			}
		}
		if (!Tagged && Actor->ActorHasTag(Id))
		{
			Tagged = Actor; // 2) remembered as the fallback
		}
	}
	return Tagged;
}
