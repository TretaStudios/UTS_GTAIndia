#include "AI/HVNPCDevMenu.h"

#include "AI/HVNPCCharacter.h"
#include "AIController.h"
#include "Core/HVPlayerController.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace
{
	const FName TestTag(TEXT("HVTestNPC"));

	// Dev-menu A/B switches applied to every NPC (placed or spawned).
	bool GThrottleAll = true;
	bool GShadowsAll = false;

	TArray<AHVNPCCharacter*> GetTestNPCs(UWorld* World)
	{
		TArray<AHVNPCCharacter*> Result;
		// BP equivalent: "Get All Actors Of Class With Tag".
		for (TActorIterator<AHVNPCCharacter> It(World); It; ++It)
		{
			if (It->ActorHasTag(TestTag))
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	void SpawnTestNPCs(AHVPlayerController* Controller, int32 Count)
	{
		UWorld* World = Controller->GetWorld();
		APawn* PlayerPawn = Controller->GetPawn();
		UClass* NPCClass = Controller->TestNPCClass ? Controller->TestNPCClass.Get() : AHVNPCCharacter::StaticClass();
		if (!World || !PlayerPawn)
		{
			return;
		}
		const int32 Existing = GetTestNPCs(World).Num();
		const FVector Forward = PlayerPawn->GetActorForwardVector();
		const FVector Right = PlayerPawn->GetActorRightVector();
		for (int32 i = 0; i < Count; ++i)
		{
			const int32 Slot = Existing + i;
			// Grid in front of the player: 5 per row, 1.5 m apart, starting 4 m ahead.
			const FVector Location = PlayerPawn->GetActorLocation() + Forward * (400.f + (Slot / 5) * 150.f)
				+ Right * ((Slot % 5) - 2) * 150.f + FVector(0.f, 0.f, 50.f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			if (AHVNPCCharacter* NPC = World->SpawnActor<AHVNPCCharacter>(NPCClass, Location, (-Forward).Rotation(), Params))
			{
				NPC->Tags.Add(TestTag);
				NPC->SetCombatStyle(Controller->TestNPCStyle);
				NPC->SetThrottleByDistance(GThrottleAll);
				NPC->SetCastShadow(GShadowsAll);
			}
		}
	}

	TArray<AHVNPCCharacter*> GetAllNPCs(UWorld* World)
	{
		TArray<AHVNPCCharacter*> Result;
		for (TActorIterator<AHVNPCCharacter> It(World); It; ++It)
		{
			Result.Add(*It);
		}
		return Result;
	}

	void WanderTick(TWeakObjectPtr<AHVPlayerController> Weak)
	{
		if (!Weak.IsValid())
		{
			return;
		}
		UWorld* World = Weak->GetWorld();
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		if (!Nav)
		{
			return;
		}
		for (AHVNPCCharacter* NPC : GetTestNPCs(World))
		{
			AAIController* AI = Cast<AAIController>(NPC->GetController());
			FNavLocation Target;
			// BP equivalent: "Get Random Reachable Point In Radius" + "AI Move To".
			if (AI && Nav->GetRandomReachablePointInRadius(NPC->GetActorLocation(), 1200.f, Target))
			{
				AI->MoveToLocation(Target.Location, 50.f);
			}
		}
	}
}

void HVNPCDevMenu::Register(AHVPlayerController* Controller)
{
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	UHVDevMenuSubsystem* Menu = World ? World->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	TWeakObjectPtr<AHVPlayerController> Weak(Controller);
	const FString Tab = TEXT("AI");

	FString Section = TEXT("Performance (all NPCs in the level)");
	Menu->AddInfo(Controller, Tab, Section, TEXT("NPCs: total | full | mid | far | off-screen"),
		[Weak]()
		{
			if (!Weak.IsValid())
			{
				return FString();
			}
			int32 Full = 0, Mid = 0, Far = 0, Off = 0;
			const TArray<AHVNPCCharacter*> All = GetAllNPCs(Weak->GetWorld());
			for (const AHVNPCCharacter* NPC : All)
			{
				const float Interval = NPC->GetCurrentTickInterval();
				if (Interval <= 0.f) { ++Full; }
				else if (Interval >= NPC->OffscreenTickInterval) { ++Off; }
				else if (Interval >= NPC->FarTickInterval) { ++Far; }
				else { ++Mid; }
			}
			return FString::Printf(TEXT("%d | %d | %d | %d | %d"), All.Num(), Full, Mid, Far, Off);
		});
	Menu->AddToggle(Controller, Tab, Section, TEXT("Distance / visibility throttling"),
		[]() { return GThrottleAll; },
		[Weak]()
		{
			GThrottleAll = !GThrottleAll;
			if (Weak.IsValid())
			{
				for (AHVNPCCharacter* NPC : GetAllNPCs(Weak->GetWorld())) { NPC->SetThrottleByDistance(GThrottleAll); }
			}
		});
	Menu->AddToggle(Controller, Tab, Section, TEXT("NPC shadows"),
		[]() { return GShadowsAll; },
		[Weak]()
		{
			GShadowsAll = !GShadowsAll;
			if (Weak.IsValid())
			{
				for (AHVNPCCharacter* NPC : GetAllNPCs(Weak->GetWorld())) { NPC->SetCastShadow(GShadowsAll); }
			}
		});

	Section = TEXT("Test NPCs (phone stress test)");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Test NPCs alive"),
		[Weak]() { return Weak.IsValid() ? FString::FromInt(GetTestNPCs(Weak->GetWorld()).Num()) : FString(); });
	Menu->AddButton(Controller, Tab, Section, TEXT("Spawn in front of player"), TEXT("+1"),
		[Weak]() { if (Weak.IsValid()) { SpawnTestNPCs(Weak.Get(), 1); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Spawn in front of player"), TEXT("+5"),
		[Weak]() { if (Weak.IsValid()) { SpawnTestNPCs(Weak.Get(), 5); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Remove all test NPCs"), TEXT("Remove"),
		[Weak]()
		{
			if (Weak.IsValid())
			{
				for (AHVNPCCharacter* NPC : GetTestNPCs(Weak->GetWorld()))
				{
					NPC->Destroy();
				}
			}
		});
	Menu->AddCycle(Controller, Tab, Section, TEXT("Weapon pose"),
		[Weak]() { return Weak.IsValid() ? UEnum::GetDisplayValueAsText(Weak->TestNPCStyle).ToString() : FString(); },
		[Weak](int32 Dir)
		{
			if (!Weak.IsValid())
			{
				return;
			}
			const int32 Count = StaticEnum<EHVNPCCombatStyle>()->NumEnums() - 1;
			Weak->TestNPCStyle = static_cast<EHVNPCCombatStyle>((static_cast<int32>(Weak->TestNPCStyle) + (Dir < 0 ? Count - 1 : 1)) % Count);
			for (AHVNPCCharacter* NPC : GetTestNPCs(Weak->GetWorld()))
			{
				NPC->SetCombatStyle(Weak->TestNPCStyle);
			}
		});
	Menu->AddToggle(Controller, Tab, Section, TEXT("Wander on NavMesh (realistic cost)"),
		[Weak]() { return Weak.IsValid() && Weak->GetWorldTimerManager().IsTimerActive(Weak->TestNPCWanderTimer); },
		[Weak]()
		{
			if (!Weak.IsValid())
			{
				return;
			}
			FTimerManager& Timers = Weak->GetWorldTimerManager();
			if (Timers.IsTimerActive(Weak->TestNPCWanderTimer))
			{
				Timers.ClearTimer(Weak->TestNPCWanderTimer);
			}
			else
			{
				// New destination every 4 s. BP equivalent: "Set Timer by Event" (looping).
				Timers.SetTimer(Weak->TestNPCWanderTimer, FTimerDelegate::CreateLambda([Weak]() { WanderTick(Weak); }), 4.f, true, 0.f);
			}
		});
}
