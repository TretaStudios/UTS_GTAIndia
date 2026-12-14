// Dev menu registry: any system adds rows to a named tab ("Player", "System", later "Combat", "AI", "Police"...).
// The dev menu widget only reads this list, so new tabs need no UI work - just call Add*() from the new system.
// Works in every build configuration, Shipping included (switch it off with AHVPlayerController::bDevMenuEnabled).
//
// BP equivalent: a World Subsystem acting as a shared "dev commands" list - like a Blueprint with an array of
// structs holding Event Dispatchers, but C++ lambdas let each row carry its own code.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVDevMenuSubsystem.generated.h"

enum class EHVDevEntryType : uint8
{
	Button, // one action button
	Toggle, // shows ON/OFF, button flips it
	Cycle,  // shows a value, < and > buttons step through options
	Info    // read-only value
};

/** One row in the dev menu. Plain C++ struct (lambdas can't be UPROPERTYs). */
struct FHVDevEntry
{
	FString Tab;
	FString Section;
	FString Label;
	EHVDevEntryType Type = EHVDevEntryType::Button;
	TFunction<void()> OnPressed;            // Button / Toggle
	TFunction<void(int32)> OnCycle;         // Cycle: +1 / -1
	TFunction<FString()> GetValue;          // value column (optional for Button)
	FString ButtonText;                     // Button: caption (default "Run")
	TWeakObjectPtr<const UObject> Owner;    // rows vanish when the owner is destroyed

	bool IsAlive() const { return Owner.IsValid(); }
};

UCLASS()
class GTAINDIA_API UHVDevMenuSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void AddButton(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
		const FString& ButtonText, TFunction<void()> OnPressed, TFunction<FString()> GetValue = nullptr);

	void AddToggle(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
		TFunction<bool()> IsOn, TFunction<void()> Toggle);

	void AddCycle(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
		TFunction<FString()> GetValue, TFunction<void(int32)> OnCycle);

	void AddInfo(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
		TFunction<FString()> GetValue);

	/** Call from the owner's EndPlay. */
	void RemoveEntriesFor(const UObject* Owner);

	/** Tabs in the order they were first registered ("Player" is always first when present). */
	TArray<FString> GetTabs() const;

	/** Live rows of one tab, in registration order (grouped by section by the widget). */
	TArray<FHVDevEntry> GetEntries(const FString& Tab) const;

	/** Bumps on every add/remove so the widget knows when to rebuild. */
	uint32 GetVersion() const { return Version; }

private:
	void Add(FHVDevEntry&& Entry);

	TArray<FHVDevEntry> Entries;
	uint32 Version = 0;
};
