// Dialogue rows (DataTable, imported from UTF-8 JSON). Rule 7: no Hindi/Hinglish text in C++ - it all lives in the table.
// BP equivalent: a Struct asset used as a DataTable row type.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "HVDialogueTypes.generated.h"

class USoundBase;

USTRUCT(BlueprintType)
struct FHVDialogueChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FText Text;

	/** Row shown when this choice is picked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FName NextRow;
};

USTRUCT(BlueprintType)
struct FHVDialogueLine : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FText Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FText Line;

	/** Seconds before the line auto-advances. 0 = wait for a tap. Ignored when the row has choices. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	float Duration = 0.f;

	/** Row after this one. None = dialogue ends. Ignored when the row has choices. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FName NextRow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	TArray<FHVDialogueChoice> Choices;

	/** Posted to the mission subsystem the moment this line is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	FName EventTag;

	/** Optional voice line. Played by UHVDialogueSubsystem (2D for dialogue, attached to the speaker for barks). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	TSoftObjectPtr<USoundBase> Voice;
};
