#include "Gangwar/HVGetawayVan.h"

#include "AI/HVNPCCharacter.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "Gangwar/HVEncounterManager.h"
#include "Gangwar/HVRaidEncounterTuning.h"

AHVGetawayVan::AHVGetawayVan()
{
	PrimaryActorTick.bCanEverTick = false;

	// UHVInteractionComponent overlaps ECC_Pawn OBJECTS around the player, so the door is a Pawn-type query shape.
	// It overlaps pawns only and blocks nothing (bullets, sight, the NavMesh pass through).
	InteractVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractVolume"));
	InteractVolume->InitSphereRadius(120.f);
	InteractVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractVolume->SetCollisionObjectType(ECC_Pawn);
	InteractVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractVolume->SetGenerateOverlapEvents(false);
	InteractVolume->SetCanEverAffectNavigation(false);
	InteractVolume->SetHiddenInGame(true);
	RootComponent = InteractVolume;
}

AHVEncounterManager* AHVGetawayVan::GetEncounter() const
{
	// BP equivalent: Get Actor Of Class (one manager per level). Runs at the 10 Hz interaction scan only near the van.
	for (TActorIterator<AHVEncounterManager> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AHVGetawayVan::IsBhaiClose() const
{
	const AHVEncounterManager* Encounter = GetEncounter();
	const AActor* Bhai = Encounter ? Encounter->GetBhai() : nullptr;
	if (!Bhai)
	{
		return true; // no Bhai in this level (test maps): the van is just the goal
	}
	return FVector::Dist2D(Bhai->GetActorLocation(), GetActorLocation()) <= UHVRaidEncounterTuning::Get(GetWorld())->BhaiVanRadius;
}

bool AHVGetawayVan::CanInteract_Implementation(APawn* Interactor) const
{
	// Prompt shows once the last zone is reached (blocked text while Bhai is far, so the player knows why).
	const AHVEncounterManager* Encounter = GetEncounter();
	return Encounter && Encounter->IsVanUnlocked();
}

FText AHVGetawayVan::GetPromptText_Implementation() const
{
	const UHVRaidEncounterTuning* T = UHVRaidEncounterTuning::Get(GetWorld());
	return IsBhaiClose() ? T->VanPromptText : T->VanBlockedText;
}

void AHVGetawayVan::Interact_Implementation(APawn* Interactor)
{
	AHVEncounterManager* Encounter = GetEncounter();
	if (Encounter && Encounter->IsVanUnlocked() && IsBhaiClose())
	{
		Encounter->HandleVanReached();
	}
}
