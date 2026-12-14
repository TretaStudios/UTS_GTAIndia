#include "Phase1/HVInteractable.h"

#include "GameFramework/Actor.h"

// UHT generates the default _Implementation bodies for interface native events.

UObject* IHVInteractable::Find(AActor* Actor)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (Actor->GetClass()->ImplementsInterface(UHVInteractable::StaticClass()))
	{
		return Actor;
	}
	for (UActorComponent* Component : Actor->GetComponents())
	{
		if (Component && Component->GetClass()->ImplementsInterface(UHVInteractable::StaticClass()))
		{
			return Component;
		}
	}
	return nullptr;
}
