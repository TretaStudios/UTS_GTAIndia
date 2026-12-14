#include "HVDevMenuMaps.h"
#include "HVDevMenuSettings.h"
#include "HVDevMenuSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

bool UHVDevMenuMaps::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && W->IsGameWorld(); // PIE / game only, not editor preview worlds
}

void UHVDevMenuMaps::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const UHVDevMenuSettings* Settings = GetDefault<UHVDevMenuSettings>();
	UHVDevMenuSubsystem* Menu = InWorld.GetSubsystem<UHVDevMenuSubsystem>();
	if (!Settings || !Settings->bDevMenuEnabled || !Menu)
	{
		return;
	}

	const FString Tab = TEXT("Maps");
	Menu->AddInfo(this, Tab, TEXT("Current"), TEXT("Map"),
		[W = TWeakObjectPtr<UWorld>(&InWorld)]() { return W.IsValid() ? W->GetMapName() : FString(); });

	const UDataTable* Table = Settings->MapTable.LoadSynchronous();
	if (!Table)
	{
		Menu->AddInfo(this, Tab, TEXT("Open map"), TEXT("Map Table"), []() { return FString(TEXT("not set (Project Settings > Hafta Dev Menu)")); });
		return;
	}

	TArray<const FHVDevMapRow*> Rows;
	Table->ForeachRow<FHVDevMapRow>(TEXT("HVDevMenuMaps"), [&Rows](const FName&, const FHVDevMapRow& Row)
	{
		if (Row.bEnabled && !Row.Map.IsNull()) { Rows.Add(&Row); }
	});
	Rows.StableSort([](const FHVDevMapRow& A, const FHVDevMapRow& B) { return A.SortOrder < B.SortOrder; });

	for (const FHVDevMapRow* Row : Rows)
	{
		const FString Label = Row->DisplayName.IsEmpty() ? FPackageName::GetShortName(Row->Map.GetLongPackageName()) : Row->DisplayName.ToString();
		const TSoftObjectPtr<UWorld> Map = Row->Map;
		const FString Options = Row->Options;
		Menu->AddButton(this, Tab, TEXT("Open map"), Label, TEXT("Open"),
			[this, Map, Options]() { UGameplayStatics::OpenLevelBySoftObjectPtr(this, Map, true, Options); });
	}
}

void UHVDevMenuMaps::Deinitialize()
{
	if (UWorld* W = GetWorld())
	{
		if (UHVDevMenuSubsystem* Menu = W->GetSubsystem<UHVDevMenuSubsystem>())
		{
			Menu->RemoveEntriesFor(this);
		}
	}
	Super::Deinitialize();
}
