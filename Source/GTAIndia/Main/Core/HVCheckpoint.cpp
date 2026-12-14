#include "Core/HVCheckpoint.h"

#include "Components/ArrowComponent.h"
#include "EngineUtils.h"

AHVCheckpoint::AHVCheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
#if WITH_EDITORONLY_DATA
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(GetRootComponent());
		Arrow->ArrowColor = FColor(80, 220, 80);
		Arrow->ArrowSize = 1.5f;
	}
#endif
}

AHVCheckpoint* AHVCheckpoint::Find(const UWorld* World, FName Id)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AHVCheckpoint> It(World); It; ++It)
	{
		if (It->CheckpointId == Id)
		{
			return *It;
		}
	}
	return nullptr;
}
