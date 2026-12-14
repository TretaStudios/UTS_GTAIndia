#include "Gangwar/HVZoneTrigger.h"

#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "Gangwar/HVEncounterManager.h"
#include "GameFramework/Pawn.h"

AHVZoneTrigger::AHVZoneTrigger()
{
	PrimaryActorTick.bCanEverTick = false; // overlap events only, no tick

	// Only the player's capsule (Pawn) matters; everything else is ignored, and it never affects the NavMesh.
	// BP equivalent: Box Collision with the "Trigger" preset.
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(200.f, 1200.f, 300.f)); // 4 m deep along the road, 24 m across (the script resizes it)
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionObjectType(ECC_WorldDynamic);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->SetGenerateOverlapEvents(true);
	Box->SetCanEverAffectNavigation(false);
	Box->SetHiddenInGame(true);
	RootComponent = Box;
}

void AHVZoneTrigger::BeginPlay()
{
	Super::BeginPlay();
	Box->OnComponentBeginOverlap.AddDynamic(this, &AHVZoneTrigger::HandleBeginOverlap); // BP: On Component Begin Overlap
}

void AHVZoneTrigger::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}
	// One manager per level; a handful of actors, only on an overlap. BP equivalent: Get Actor Of Class.
	for (TActorIterator<AHVEncounterManager> It(GetWorld()); It; ++It)
	{
		It->HandleZoneTriggered(ZoneIndex);
	}
}
