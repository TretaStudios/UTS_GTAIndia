#include "DevMenu/HVDevMenuSubsystem.h"

void UHVDevMenuSubsystem::Add(FHVDevEntry&& Entry)
{
	Entries.Add(MoveTemp(Entry));
	++Version;
}

void UHVDevMenuSubsystem::AddButton(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
	const FString& ButtonText, TFunction<void()> OnPressed, TFunction<FString()> GetValue)
{
	FHVDevEntry Entry;
	Entry.Tab = Tab;
	Entry.Section = Section;
	Entry.Label = Label;
	Entry.Type = EHVDevEntryType::Button;
	Entry.ButtonText = ButtonText.IsEmpty() ? TEXT("Run") : ButtonText;
	Entry.OnPressed = MoveTemp(OnPressed);
	Entry.GetValue = MoveTemp(GetValue);
	Entry.Owner = Owner;
	Add(MoveTemp(Entry));
}

void UHVDevMenuSubsystem::AddToggle(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
	TFunction<bool()> IsOn, TFunction<void()> Toggle)
{
	FHVDevEntry Entry;
	Entry.Tab = Tab;
	Entry.Section = Section;
	Entry.Label = Label;
	Entry.Type = EHVDevEntryType::Toggle;
	Entry.OnPressed = MoveTemp(Toggle);
	Entry.GetValue = [IsOn = MoveTemp(IsOn)]() { return IsOn && IsOn() ? FString(TEXT("ON")) : FString(TEXT("OFF")); };
	Entry.Owner = Owner;
	Add(MoveTemp(Entry));
}

void UHVDevMenuSubsystem::AddCycle(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
	TFunction<FString()> GetValue, TFunction<void(int32)> OnCycle)
{
	FHVDevEntry Entry;
	Entry.Tab = Tab;
	Entry.Section = Section;
	Entry.Label = Label;
	Entry.Type = EHVDevEntryType::Cycle;
	Entry.GetValue = MoveTemp(GetValue);
	Entry.OnCycle = MoveTemp(OnCycle);
	Entry.Owner = Owner;
	Add(MoveTemp(Entry));
}

void UHVDevMenuSubsystem::AddInfo(const UObject* Owner, const FString& Tab, const FString& Section, const FString& Label,
	TFunction<FString()> GetValue)
{
	FHVDevEntry Entry;
	Entry.Tab = Tab;
	Entry.Section = Section;
	Entry.Label = Label;
	Entry.Type = EHVDevEntryType::Info;
	Entry.GetValue = MoveTemp(GetValue);
	Entry.Owner = Owner;
	Add(MoveTemp(Entry));
}

void UHVDevMenuSubsystem::RemoveEntriesFor(const UObject* Owner)
{
	// BP equivalent: "Remove" on array elements whose Owner matches (or is already destroyed).
	const int32 Removed = Entries.RemoveAll([Owner](const FHVDevEntry& Entry) { return !Entry.IsAlive() || Entry.Owner.Get() == Owner; });
	if (Removed > 0)
	{
		++Version;
	}
}

TArray<FString> UHVDevMenuSubsystem::GetTabs() const
{
	TArray<FString> Tabs;
	for (const FHVDevEntry& Entry : Entries)
	{
		if (Entry.IsAlive())
		{
			Tabs.AddUnique(Entry.Tab);
		}
	}
	// Keep "Player" first so the menu always opens on it.
	if (Tabs.Remove(TEXT("Player")) > 0)
	{
		Tabs.Insert(TEXT("Player"), 0);
	}
	return Tabs;
}

TArray<FHVDevEntry> UHVDevMenuSubsystem::GetEntries(const FString& Tab) const
{
	TArray<FHVDevEntry> Result;
	for (const FHVDevEntry& Entry : Entries)
	{
		if (Entry.IsAlive() && Entry.Tab == Tab)
		{
			Result.Add(Entry);
		}
	}
	return Result;
}
