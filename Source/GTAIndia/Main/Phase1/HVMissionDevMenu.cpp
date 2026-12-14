#include "Phase1/HVMissionDevMenu.h"

#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Core/HVPlayerController.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Phase1/HVShopkeeper.h"
#include "Player/HVPlayerCharacter.h"

void HVMissionDevMenu::Register(AHVPlayerController* Controller)
{
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	UHVDevMenuSubsystem* Menu = World ? World->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	// Weak pointers only: rows must never keep a destroyed controller alive. World is looked up on demand.
	TWeakObjectPtr<AHVPlayerController> Weak(Controller);
	auto Mission = [Weak]() -> UHVMissionSubsystem*
	{
		return Weak.IsValid() && Weak->GetWorld() ? Weak->GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	};
	auto Player = [Weak]() -> AHVPlayerCharacter*
	{
		return Weak.IsValid() ? Cast<AHVPlayerCharacter>(Weak->GetPawn()) : nullptr;
	};
	const FString Tab = TEXT("Mission");

	// --- Flow ---
	FString Section = TEXT("Flow");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Current step"),
		[Mission]() { const UHVMissionSubsystem* M = Mission(); return M ? M->GetCurrentStepId().ToString() : FString(); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Objective"),
		[Mission]() { const UHVMissionSubsystem* M = Mission(); return M ? M->GetObjectiveText().ToString() : FString(); });
	Menu->AddCycle(Controller, Tab, Section, TEXT("Jump to step"),
		[Mission]() { const UHVMissionSubsystem* M = Mission(); return M ? M->GetCurrentStepId().ToString() : FString(); },
		[Mission](int32 Dir)
		{
			UHVMissionSubsystem* M = Mission();
			if (!M)
			{
				return;
			}
			const TArray<FName> Ids = M->GetStepIds();
			if (Ids.Num() == 0)
			{
				return;
			}
			int32 Index = Ids.IndexOfByKey(M->GetCurrentStepId());
			Index = (Index == INDEX_NONE ? 0 : Index + Dir + Ids.Num()) % Ids.Num();
			M->JumpToStep(Ids[Index]);
		});

	// --- Chain: MISSION PASSED card -> free play -> next mission (Plan_Mission1End_BhaiRoute_Chain C) ---
	Section = TEXT("Chain");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Mission"),
		[Mission]() { const UHVMissionSubsystem* M = Mission(); return M && M->GetData() ? M->GetData()->GetName() : FString(TEXT("-")); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Next mission in (s)"),
		[Mission]()
		{
			const UHVMissionSubsystem* M = Mission();
			const float Left = M ? M->GetNextMissionWaitLeft() : -1.f;
			return Left < 0.f ? FString(TEXT("-")) : FString::Printf(TEXT("%.0f"), Left);
		});
	Menu->AddInfo(Controller, Tab, Section, TEXT("Clean gate"),
		[Mission]() { const UHVMissionSubsystem* M = Mission(); return M && M->IsStepBlockedByWanted() ? FString(TEXT("BLOCKED (police on you)")) : FString(TEXT("free")); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Complete mission now (card)"), TEXT("Complete"),
		[Mission]() { if (UHVMissionSubsystem* M = Mission()) { M->CompleteMission(); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Skip the wait (start the transition)"), TEXT("Skip wait"),
		[Mission]() { if (UHVMissionSubsystem* M = Mission()) { M->SkipNextMissionWait(); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Start the next mission now"), TEXT("Start next"),
		[Mission]() { if (UHVMissionSubsystem* M = Mission()) { M->StartNextMissionNow(); } });

	// --- Events: post any of them (completes the step that waits for it, plus built-in rewards) ---
	Section = TEXT("Post event");
	auto AddEvent = [&](const TCHAR* Label, FName Event)
	{
		Menu->AddButton(Controller, Tab, Section, Label, TEXT("Post"), [Mission, Event]() { if (UHVMissionSubsystem* M = Mission()) { M->PostEvent(Event); } });
	};
	AddEvent(TEXT("Mission_AcceptHafta"), HVMissionEvents::AcceptHafta());
	AddEvent(TEXT("Shop_Refused"), HVMissionEvents::ShopRefused());
	AddEvent(TEXT("Hafta_Collected (+hafta money)"), HVMissionEvents::HaftaCollected());
	AddEvent(TEXT("Mission_HaftaComplete (pistol)"), HVMissionEvents::HaftaComplete());
	AddEvent(TEXT("Raid_Start"), HVMissionEvents::RaidStart());

	// --- Shortcuts ---
	Section = TEXT("Shortcuts");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Money"),
		[Mission]() { const UHVMissionSubsystem* M = Mission(); return M ? FString::FromInt(M->GetMoney()) : FString(); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Add money"), TEXT("+500"),
		[Mission]() { if (UHVMissionSubsystem* M = Mission()) { M->AddMoney(500); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Make the shopkeeper surrender"), TEXT("Surrender"),
		[Weak]()
		{
			if (Weak.IsValid() && Weak->GetWorld())
			{
				for (TActorIterator<AHVShopkeeper> It(Weak->GetWorld()); It; ++It)
				{
					It->ForceSurrender();
				}
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Give pistol (flag + overlay)"), TEXT("Give"),
		[Player]() { if (AHVPlayerCharacter* P = Player()) { P->GivePistol(); } },
		[Player]() { const AHVPlayerCharacter* P = Player(); return P && P->HasPistol() ? FString(TEXT("has pistol")) : FString(TEXT("no pistol")); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Fail mission (end screen)"), TEXT("Fail"),
		[Mission]() { if (UHVMissionSubsystem* M = Mission()) { M->FailMission(); } });
}
