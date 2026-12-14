#include "Combat/HVFinisherSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

void UHVFinisherSubsystem::BeginFinisher(AActor* Attacker, AActor* Victim)
{
	ActiveAttacker = Attacker;
	ActiveVictim = Victim;
	OnFinisherStarted.Broadcast(Attacker, Victim);
}

void UHVFinisherSubsystem::EndFinisher()
{
	AActor* Attacker = ActiveAttacker.Get();
	AActor* Victim = ActiveVictim.Get();
	ActiveAttacker.Reset();
	ActiveVictim.Reset();
	OnFinisherEnded.Broadcast(Attacker, Victim);
}

bool UHVFinisherSubsystem::ShouldHoldAttacks(const AActor* Actor) const
{
	return ActiveAttacker.IsValid() && Actor != ActiveAttacker.Get();
}

bool UHVFinisherSubsystem::IsHoldingAttacks(const AActor* Actor)
{
	const UWorld* World = Actor ? Actor->GetWorld() : nullptr;
	const UHVFinisherSubsystem* Sub = World ? World->GetSubsystem<UHVFinisherSubsystem>() : nullptr;
	return Sub && Sub->ShouldHoldAttacks(Actor);
}
