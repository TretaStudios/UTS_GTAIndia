#include "Police/HVPhoneBooth.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AHVPhoneBooth::AHVPhoneBooth()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	// Blockout body: the engine cube, 90 x 90 x 220 cm, standing on the root. BP equivalent: Static Mesh in Details.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	Mesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 2.2f));
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	// Small prop against a wall: don't cut a hole in the NavMesh (no rebuild needed after placing it).
	Mesh->SetCanEverAffectNavigation(false);

	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 230.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetWorldSize(40.f);
	Sign->SetCastShadow(false);

	CallPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CallPoint"));
	CallPoint->SetupAttachment(Root);
	CallPoint->SetRelativeLocation(FVector(90.f, 0.f, 0.f)); // in front of the booth (+X)
}

FVector AHVPhoneBooth::GetCallLocation() const
{
	return CallPoint->GetComponentLocation();
}
