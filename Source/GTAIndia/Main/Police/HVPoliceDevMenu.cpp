#include "Police/HVPoliceDevMenu.h"

#include "Combat/HVHealthComponent.h"
#include "Core/HVPlayerController.h"
#include "Core/HVSaveSubsystem.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVCop.h"
#include "Police/HVCopAIController.h"
#include "Police/HVPoliceActors.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "Police/HVPoliceTuning.h"
#include "Police/HVWitnessComponent.h"

void HVPoliceDevMenu::Register(AHVPlayerController* Controller)
{
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	UHVDevMenuSubsystem* Menu = World ? World->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	TWeakObjectPtr<AHVPlayerController> Weak(Controller);
	auto Police = [Weak]() -> UHVPoliceMemorySubsystem*
	{
		return Weak.IsValid() && Weak->GetWorld() ? Weak->GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	};
	auto Save = [Weak]() -> UHVSaveSubsystem*
	{
		UGameInstance* GI = Weak.IsValid() ? Weak->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UHVSaveSubsystem>() : nullptr;
	};
	auto Player = [Weak]() -> AHVPlayerCharacter*
	{
		return Weak.IsValid() ? Cast<AHVPlayerCharacter>(Weak->GetPawn()) : nullptr;
	};
	auto ForEachCop = [Police](TFunctionRef<void(AHVCopAIController*)> Fn)
	{
		if (UHVPoliceMemorySubsystem* P = Police())
		{
			for (AHVCop* Cop : P->GetCops())
			{
				if (AHVCopAIController* AI = Cop->GetCopController())
				{
					Fn(AI);
				}
			}
		}
	};
	const FString Tab = TEXT("Police");

	// --- Memory ---
	FString Section = TEXT("Police memory");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Report / heat"),
		[Police]()
		{
			const UHVPoliceMemorySubsystem* P = Police();
			return P ? FString::Printf(TEXT("%s, heat %d"), P->HasReport() ? TEXT("REPORTED") : TEXT("clean"), P->GetHeat()) : FString();
		});
	Menu->AddInfo(Controller, Tab, Section, TEXT("Profile"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P ? P->GetProfileText().ToString() : FString(); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Match ratio (current look)"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P ? FString::Printf(TEXT("%.2f"), P->GetPlayerMatchRatio()) : FString(); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Wanted state (HUD)"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P ? UEnum::GetDisplayValueAsText(P->GetWantedState()).ToString() : FString(); });

	auto ForceReport = [Police, Player](bool bHeadgear, bool bFace)
	{
		UHVPoliceMemorySubsystem* P = Police();
		const AHVPlayerCharacter* Pl = Player();
		if (!P || !Pl)
		{
			return;
		}
		FHVSuspectProfile Profile;
		Profile.Seen = Pl->GetAppearance();
		Profile.bShirtKnown = true;
		Profile.bHeadgearKnown = bHeadgear;
		Profile.bFaceKnown = bFace;
		Profile.LastSeenLocation = Pl->GetActorLocation();
		P->ReportCrime(Profile);
	};
	Menu->AddButton(Controller, Tab, Section, TEXT("Force report: close (< 8 m, all traits)"), TEXT("Report"),
		[ForceReport]() { ForceReport(true, true); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Force report: mid (shirt + headgear)"), TEXT("Report"),
		[ForceReport]() { ForceReport(true, false); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Force report: far (shirt only)"), TEXT("Report"),
		[ForceReport]() { ForceReport(false, false); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Clear report"), TEXT("Clear"),
		[Police]() { if (UHVPoliceMemorySubsystem* P = Police()) { P->ClearReport(); } });
	Menu->AddToggle(Controller, Tab, Section, TEXT("Police ignore the player"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P && P->bIgnorePlayer; },
		[Police]() { if (UHVPoliceMemorySubsystem* P = Police()) { P->bIgnorePlayer = !P->bIgnorePlayer; } });
	Menu->AddToggle(Controller, Tab, Section, TEXT("Draw sight cones (not in Shipping)"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P && P->bDebugDraw; },
		[Police]() { if (UHVPoliceMemorySubsystem* P = Police()) { P->bDebugDraw = !P->bDebugDraw; } });

	// --- Crime level (Police v2) ---
	Section = TEXT("Crime level (v2 ladder)");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Crime level (0-4, decays)"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P ? FString::FromInt(P->GetCrimeLevel()) : FString(); });
	for (int32 Level = 1; Level <= 3; ++Level)
	{
		Menu->AddButton(Controller, Tab, Section, FString::Printf(TEXT("Crime level %d at the player (cops who see react)"), Level),
			FString::Printf(TEXT("L%d"), Level),
			[Police, Level]() { if (UHVPoliceMemorySubsystem* P = Police()) { P->DebugCrimeAtPlayer(Level); } });
	}
	Menu->AddButton(Controller, Tab, Section, TEXT("Reset crime level"), TEXT("Reset"),
		[Police]() { if (UHVPoliceMemorySubsystem* P = Police()) { P->ResetCrimeLevel(); } });

	// --- Cops ---
	Section = TEXT("Cops (havaldar + guards)");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Cops alive"),
		[Police]() { const UHVPoliceMemorySubsystem* P = Police(); return P ? FString::FromInt(P->GetAliveCopCount()) : FString(); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Role / personality / state / BT action / strikes"),
		[ForEachCop]()
		{
			FString Out;
			ForEachCop([&Out](AHVCopAIController* AI)
			{
				const AHVCop* Cop = Cast<AHVCop>(AI->GetPawn());
				Out += FString::Printf(TEXT("%s%s%s %s: %s / %s (%d)"), Out.IsEmpty() ? TEXT("") : TEXT("\n"),
					Cop ? *UEnum::GetDisplayValueAsText(Cop->CopRole).ToString() : TEXT("?"),
					(Cop && Cop->bIsBackup) ? TEXT(" [backup]") : TEXT(""),
					Cop ? *UEnum::GetDisplayValueAsText(Cop->GetPersonality()).ToString() : TEXT("?"),
					*UEnum::GetDisplayValueAsText(AI->GetCopState()).ToString(),
					*UEnum::GetDisplayValueAsText(AI->GetCurrentAction()).ToString(), AI->GetStrikes());
			});
			return Out.IsEmpty() ? FString(TEXT("no cop")) : Out;
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Dispatch to the player (as a phone call)"), TEXT("Call"),
		[Police, Player]() { UHVPoliceMemorySubsystem* P = Police(); const AHVPlayerCharacter* Pl = Player(); if (P && Pl) { P->DispatchTo(Pl->GetActorLocation()); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Spawn a backup havaldar (cop cap applies)"), TEXT("Spawn"),
		[Police, Player]() { UHVPoliceMemorySubsystem* P = Police(); const AHVPlayerCharacter* Pl = Player(); if (P && Pl) { P->SpawnBackup(Pl->GetActorLocation()); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Respawn the havaldar at the spawner (if he is dead / missing)"), TEXT("Respawn"),
		[Weak]()
		{
			if (UWorld* W = Weak.IsValid() ? Weak->GetWorld() : nullptr)
			{
				for (TActorIterator<AHVPoliceSpawner> It(W); It; ++It)
				{
					if (It->SpawnHavaldar())
					{
						break;
					}
				}
			}
		});
	auto AddForce = [&](const TCHAR* Label, EHVCopState State)
	{
		Menu->AddButton(Controller, Tab, Section, Label, TEXT("Go"),
			[ForEachCop, State]() { ForEachCop([State](AHVCopAIController* AI) { AI->DebugForceState(State); }); });
	};
	AddForce(TEXT("Cop -> Patrol"), EHVCopState::Patrol);
	AddForce(TEXT("Cop -> Suspicious (Ae, idhar aa)"), EHVCopState::Suspicious);
	AddForce(TEXT("Cop -> Takedown chase"), EHVCopState::Chase);
	AddForce(TEXT("Cop -> Search (at player)"), EHVCopState::Search);
	AddForce(TEXT("Cop -> Combat (lathi / pistol)"), EHVCopState::Combat);
	AddForce(TEXT("Cop -> Back to chowki"), EHVCopState::AtChowki);
	AddForce(TEXT("Cop -> Guard post"), EHVCopState::Guarding);
	Menu->AddButton(Controller, Tab, Section, TEXT("Reset strikes"), TEXT("Reset"),
		[ForEachCop]() { ForEachCop([](AHVCopAIController* AI) { AI->ResetStrikes(); }); });

	// --- Witnesses ---
	Section = TEXT("Witnesses");
	Menu->AddInfo(Controller, Tab, Section, TEXT("States"),
		[Police]()
		{
			FString Out;
			if (const UHVPoliceMemorySubsystem* P = Police())
			{
				for (const UHVWitnessComponent* W : P->GetWitnesses())
				{
					Out += FString::Printf(TEXT("%s%s"), Out.IsEmpty() ? TEXT("") : TEXT(" | "), *UEnum::GetDisplayValueAsText(W->GetState()).ToString());
				}
			}
			return Out.IsEmpty() ? FString(TEXT("none")) : Out;
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Silence the runner"), TEXT("Silence"),
		[Police]()
		{
			if (UHVPoliceMemorySubsystem* P = Police())
			{
				for (UHVWitnessComponent* W : P->GetWitnesses())
				{
					W->ForceSilence();
				}
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Kill the caller (call fails, another witness retries)"), TEXT("Kill"),
		[Police, Player]()
		{
			if (UHVPoliceMemorySubsystem* P = Police())
			{
				for (UHVWitnessComponent* W : P->GetWitnesses())
				{
					if (W->IsRunner())
					{
						if (UHVHealthComponent* Health = W->GetOwner()->FindComponentByClass<UHVHealthComponent>())
						{
							Health->Kill(Player()); // counts as the player's kill (crime level 2)
						}
					}
				}
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Fake a crime at the player (melee)"), TEXT("Crime"),
		[Player]() { if (AHVPlayerCharacter* P = Player()) { P->FlagCrimeOfType(EHVCrimeType::Melee); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Fake a gunshot at the player"), TEXT("Bang"),
		[Player]() { if (AHVPlayerCharacter* P = Player()) { P->FlagCrimeOfType(EHVCrimeType::Gunshot); } });

	// --- Checkpoint ---
	Section = TEXT("Checkpoint (save)");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Saved checkpoint"),
		[Save]() { const UHVSaveSubsystem* S = Save(); return S ? S->DescribeSave() : FString(); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Save checkpoint now (here)"), TEXT("Save"),
		[Save, Weak]() { if (UHVSaveSubsystem* S = Save()) { S->SaveCheckpointNow(Weak.Get(), TEXT("Debug")); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Load checkpoint (reload level)"), TEXT("Load"),
		[Weak]() { if (Weak.IsValid()) { UGameplayStatics::OpenLevel(Weak.Get(), FName(*UGameplayStatics::GetCurrentLevelName(Weak.Get(), true))); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Clear save + restart from step 1"), TEXT("New game"),
		[Save, Weak]() { if (UHVSaveSubsystem* S = Save()) { S->ClearSaveAndRestart(Weak.Get()); } });
}
