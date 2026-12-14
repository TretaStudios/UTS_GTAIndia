#include "Cover/HVCoverPoint.h"

#include "Components/ArrowComponent.h"
#include "Cover/HVCoverSubsystem.h"
#include "Engine/World.h"

AHVCoverPoint::AHVCoverPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

#if WITH_EDITORONLY_DATA
	// Editor-only arrows: they don't exist in a packaged game (zero cost on the phone).
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(RootComponent);
		Arrow->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
		Arrow->ArrowSize = 0.8f;
	}
	PeekLeftArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("PeekLeft"));
	if (PeekLeftArrow)
	{
		PeekLeftArrow->SetupAttachment(RootComponent);
		PeekLeftArrow->SetRelativeLocationAndRotation(FVector(0.f, 0.f, 40.f), FRotator(0.f, -90.f, 0.f));
		PeekLeftArrow->ArrowSize = 0.4f;
		PeekLeftArrow->ArrowColor = FColor(80, 200, 255);
	}
	PeekRightArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("PeekRight"));
	if (PeekRightArrow)
	{
		PeekRightArrow->SetupAttachment(RootComponent);
		PeekRightArrow->SetRelativeLocationAndRotation(FVector(0.f, 0.f, 40.f), FRotator(0.f, 90.f, 0.f));
		PeekRightArrow->ArrowSize = 0.4f;
		PeekRightArrow->ArrowColor = FColor(80, 200, 255);
	}
#endif
}

void AHVCoverPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
#if WITH_EDITORONLY_DATA
	// Colour by height, show only the open peek sides. BP equivalent: Construction Script -> Set Arrow Color / Visibility.
	const bool bHigh = Height == EHVCoverHeight::High;
	if (Arrow)
	{
		Arrow->SetArrowColor(!bEnabled ? FLinearColor::Gray : bHigh ? FLinearColor(1.f, 0.45f, 0.05f) : FLinearColor(1.f, 0.9f, 0.1f));
	}
	if (PeekLeftArrow)
	{
		PeekLeftArrow->SetVisibility(bHigh && bPeekLeft);
	}
	if (PeekRightArrow)
	{
		PeekRightArrow->SetVisibility(bHigh && bPeekRight);
	}
#endif
}

void AHVCoverPoint::BeginPlay()
{
	Super::BeginPlay();
	if (UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>())
	{
		Cover->RegisterPoint(this);
	}
}

void AHVCoverPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHVCoverSubsystem* Cover = GetWorld() ? GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr)
	{
		Cover->UnregisterPoint(this);
	}
	Super::EndPlay(EndPlayReason);
}

FVector AHVCoverPoint::GetCoverDirection() const
{
	return GetActorForwardVector().GetSafeNormal2D();
}

bool AHVCoverPoint::ProtectsFrom(const FVector& ThreatLocation, float ProtectionAngleDeg) const
{
	const FVector ToThreat = (ThreatLocation - GetActorLocation()).GetSafeNormal2D();
	if (ToThreat.IsNearlyZero())
	{
		return false;
	}
	// Dot product = cosine of the angle between the arrow and the threat. BP equivalent: "Dot Product" > cos(angle).
	return FVector::DotProduct(ToThreat, GetCoverDirection()) >= FMath::Cos(FMath::DegreesToRadians(ProtectionAngleDeg));
}

bool AHVCoverPoint::GetDefaultPeekSide(bool& bOutRight) const
{
	bOutRight = bPeekRight || !bPeekLeft;
	return Height == EHVCoverHeight::Low || bPeekLeft || bPeekRight;
}

FVector AHVCoverPoint::GetPeekLocation(bool bRightSide, float HighPeekOffset) const
{
	if (Height == EHVCoverHeight::Low)
	{
		return GetActorLocation();
	}
	const FVector Right = GetActorRightVector().GetSafeNormal2D();
	return GetActorLocation() + Right * (bRightSide ? HighPeekOffset : -HighPeekOffset);
}

bool AHVCoverPoint::AllowsTeam(EHVTeam Team) const
{
	switch (Side)
	{
	case EHVCoverSide::Gang: return Team == EHVTeam::Gang;
	case EHVCoverSide::Police: return Team == EHVTeam::Police;
	default: return true;
	}
}
