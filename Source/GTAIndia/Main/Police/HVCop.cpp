#include "Police/HVCop.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Police/HVCopAIController.h"
#include "Police/HVPoliceMemorySubsystem.h"

AHVCop::AHVCop(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// BP equivalent: Class Defaults > Pawn > AI Controller Class.
	AIControllerClass = AHVCopAIController::StaticClass();
	Team = EHVTeam::Police;
	CombatStyle = EHVNPCCombatStyle::Melee;
	Bravery = 1.f;       // cops never run away (their controller handles being hit)
	BraveryJitter = 0.f;
	// Dies and stays down like any NPC, but the body is kept.
	CorpseLifeSeconds = 0.f;
	// NavMesh path following drives acceleration, so ALS animates the walk (same as Gupta's walk home).
	GetCharacterMovement()->GetNavMovementProperties()->bUseAccelerationForPaths = true;
}

void AHVCop::BeginPlay()
{
	Super::BeginPlay();
	ChowkiLocation = GetActorLocation();
	ChowkiRotation = GetActorRotation();
	SpawnTime = GetWorld()->GetTimeSeconds();
	RolledPersonality = Personality;
	if (RolledPersonality == EHVCopPersonality::Random)
	{
		// BP equivalent: "Random Integer in Range" -> byte to enum.
		RolledPersonality = static_cast<EHVCopPersonality>(FMath::RandRange(1, 3));
	}
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->RegisterCop(this);
	}
}

void AHVCop::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->UnregisterCop(this);
	}
	Super::EndPlay(EndPlayReason);
}

AHVCopAIController* AHVCop::GetCopController() const
{
	return Cast<AHVCopAIController>(GetController());
}
