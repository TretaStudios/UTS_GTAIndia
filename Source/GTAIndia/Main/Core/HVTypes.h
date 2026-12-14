// Shared game types for Hafta Vasooli (HAFTA_POC_PLAN_v4.md sections 6.1 and 6.10).
// BP equivalent: a Blueprint Enum / Blueprint Struct asset plus a Blueprint Function Library.
// Rule: no Hindi/Hinglish text here - player-facing descriptions come from DataTables later.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HVTypes.generated.h"

/** Which side a character fights for. Gang <-> Police are hostile; nobody targets Civilians. */
UENUM(BlueprintType)
enum class EHVTeam : uint8
{
	Gang,
	Police,
	Civilian
};

UENUM(BlueprintType)
enum class EHVShirtColor : uint8
{
	Red,
	Blue,
	White,
	Green,
	Yellow
};

/** What the HUD wanted block shows (RDR2-style): the "hottest" state among all cops. */
UENUM(BlueprintType)
enum class EHVWantedState : uint8
{
	None,       // no report: block hidden
	Reported,   // police have a description, nobody is onto you right now (grey eye)
	Suspicious, // a cop is calling / questioning you (yellow eye)
	Chase,      // takedown chase (red eye)
	Searching   // a cop lost you and searches the last-seen spot (blinking red eye)
};

/** What kind of crime the player committed (witnesses see a beating; a gunshot can also be heard). */
UENUM(BlueprintType)
enum class EHVCrimeType : uint8
{
	Melee,
	Gunshot
};

/** What the player currently looks like - the only "identity" the police ever get (section 6.10). */
USTRUCT(BlueprintType)
struct FHVAppearance
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	EHVShirtColor ShirtColor = EHVShirtColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	/** Id of the worn headgear (an item of the player's UHVHeadgearSet). None = bare head. */
	FName Headgear = NAME_None;

	/** Gamchha (face cloth) worn over the face. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	bool bFaceCovered = false;
};

/** What a witness reported. Only traits flagged as known count when a cop compares (section 6.10). */
USTRUCT(BlueprintType)
struct FHVSuspectProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	FHVAppearance Seen;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	bool bShirtKnown = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	bool bHeadgearKnown = false;

	/** The witness saw the face area (open, or covered by a gamchha). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	bool bFaceKnown = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	FVector LastSeenLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	float ReportTime = 0.f;
};

/** Static helpers. BP equivalent: Blueprint Function Library. */
UCLASS()
class GTAINDIA_API UHVTypesLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * 0..1: share of KNOWN traits that match the current look. A known covered face weighs 0.5 (a gamchha is easy to
	 * take off). Returns 0 when nothing is known.
	 */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	static float MatchRatio(const FHVSuspectProfile& Profile, const FHVAppearance& Current);

	/** Debug-only English summary ("Shirt Red, Headgear None, Face open"). Player-facing text comes from data. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Appearance")
	static FString DebugDescribeAppearance(const FHVAppearance& Appearance);
};

