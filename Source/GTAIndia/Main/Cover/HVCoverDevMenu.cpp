#include "Cover/HVCoverDevMenu.h"

#include "AI/HVNPCAIController.h"
#include "Components/CapsuleComponent.h"
#include "Cover/HVShooterBrainComponent.h"
#include "Cover/HVSquadSubsystem.h"
#include "EngineUtils.h"
#include "Gangwar/HVGangAIController.h"
#include "Gangwar/HVGangTuning.h"
#include "Gangwar/HVRaidCopAIController.h"
#include "Gangwar/HVRaidTuning.h"
#include "AI/HVNPCCharacter.h"
#include "Combat/HVHealthComponent.h"
#include "Core/HVPlayerController.h"
#include "Cover/HVCoverPoint.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Cover/HVCoverUserComponent.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "Engine/World.h"
#include "Player/HVPlayerCharacter.h"

void HVCoverDevMenu::Register(AHVPlayerController* Controller)
{
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	UHVDevMenuSubsystem* Menu = World ? World->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	TWeakObjectPtr<AHVPlayerController> Weak(Controller);
	auto Cover = [Weak]() -> UHVCoverSubsystem*
	{
		return Weak.IsValid() && Weak->GetWorld() ? Weak->GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr;
	};
	auto Player = [Weak]() -> AHVPlayerCharacter*
	{
		return Weak.IsValid() ? Cast<AHVPlayerCharacter>(Weak->GetPawn()) : nullptr;
	};
	TSharedRef<FString> LastSearch = MakeShared<FString>(TEXT("-"));
	const FString Tab = TEXT("Cover");

	// --- Points ---
	FString Section = TEXT("Cover points");
	Menu->AddToggle(Controller, Tab, Section, TEXT("Draw cover points (PC only)"),
		[]() { return UHVCoverSubsystem::bDebugDraw; },
		[]() { UHVCoverSubsystem::bDebugDraw = !UHVCoverSubsystem::bDebugDraw; });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Points / held"),
		[Cover]() { const UHVCoverSubsystem* C = Cover(); return C ? FString::Printf(TEXT("%d / %d"), C->GetPointCount(), C->GetHeldCount()) : FString(); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Searches per second (deferred)"),
		[Cover]() { const UHVCoverSubsystem* C = Cover(); return C ? FString::Printf(TEXT("%d (%d)"), C->GetQueriesPerSecond(), C->GetDeferredPerSecond()) : FString(); });
	Menu->AddInfo(Controller, Tab, Section, TEXT("Colours"),
		[]() { return FString(TEXT("yellow low, orange high, red held, green last search, cyan peek")); });

	// --- NPC gunfights ---
	Section = TEXT("NPC cover fight");
	Menu->AddToggle(Controller, Tab, Section, TEXT("Pistol cops use cover"),
		[Cover]() { const UHVCoverSubsystem* C = Cover(); return C && C->GetTuning()->bCopsUseCover; },
		[Cover]()
		{
			// Dev switch on the live tuning object (DA_CoverTuning in memory; not saved to the asset).
			if (UHVCoverSubsystem* C = Cover())
			{
				UHVCoverTuning* T = const_cast<UHVCoverTuning*>(C->GetTuning());
				T->bCopsUseCover = !T->bCopsUseCover;
			}
		});
	Menu->AddInfo(Controller, Tab, Section, TEXT("Peek tokens (police / gang)"),
		[Weak]()
		{
			const UHVSquadSubsystem* S = Weak.IsValid() && Weak->GetWorld() ? Weak->GetWorld()->GetSubsystem<UHVSquadSubsystem>() : nullptr;
			return S ? FString::Printf(TEXT("%d / %d"), S->GetPeekCount(EHVTeam::Police), S->GetPeekCount(EHVTeam::Gang)) : FString();
		});
	Menu->AddInfo(Controller, Tab, Section, TEXT("Gunmen"),
		[Weak]()
		{
			FString Out;
			UWorld* W = Weak.IsValid() ? Weak->GetWorld() : nullptr;
			if (!W)
			{
				return Out;
			}
			for (TActorIterator<AHVNPCAIController> It(W); It; ++It)
			{
				const UHVShooterBrainComponent* Brain = It->ShooterBrain;
				if (Brain && Brain->GetShooterState() != EHVShooterState::None && It->GetPawn())
				{
					Out += FString::Printf(TEXT("%s%s: %s"), Out.IsEmpty() ? TEXT("") : TEXT(", "), *It->GetPawn()->GetName(),
						*UEnum::GetDisplayValueAsText(Brain->GetShooterState()).ToString());
				}
			}
			return Out.IsEmpty() ? FString(TEXT("none in a cover fight")) : Out;
		});

	// --- Step D: covering fire + gang allies ---
	Section = TEXT("Covering fire + gang allies");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Covering fire (police / gang)"),
		[Weak]()
		{
			const UHVSquadSubsystem* S = Weak.IsValid() && Weak->GetWorld() ? Weak->GetWorld()->GetSubsystem<UHVSquadSubsystem>() : nullptr;
			return S ? S->DescribeCoverFire(EHVTeam::Police) + TEXT("  |  ") + S->DescribeCoverFire(EHVTeam::Gang) : FString();
		});
	Menu->AddInfo(Controller, Tab, Section, TEXT("Gang allies"),
		[Weak]()
		{
			FString Out;
			UWorld* W = Weak.IsValid() ? Weak->GetWorld() : nullptr;
			if (!W)
			{
				return Out;
			}
			for (TActorIterator<AHVGangAIController> It(W); It; ++It)
			{
				if (It->GetPawn())
				{
					Out += FString::Printf(TEXT("%s%s: %s%s"), Out.IsEmpty() ? TEXT("") : TEXT(", "), *It->GetPawn()->GetName(),
						*(UEnum::GetDisplayValueAsText(It->GetGangState()).ToString()
							+ (It->GetGangState() == EHVGangState::Down ? FString::Printf(TEXT(" %.0fs"), It->GetReviveTimeLeft()) : FString())), // seconds until he gets up
						It->GetFightTarget() ? *(FString(TEXT(" -> ")) + It->GetFightTarget()->GetName()) : TEXT(""));
				}
			}
			return Out.IsEmpty() ? FString(TEXT("none")) : Out;
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Spawn a gang ally next to you (DA_GangTuning -> Ally Class)"), TEXT("SPAWN"),
		[Player]()
		{
			AHVPlayerCharacter* P = Player();
			UClass* AllyClass = P ? UHVGangTuning::Get(P->GetWorld())->AllyClass.LoadSynchronous() : nullptr;
			if (!AllyClass)
			{
				return;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			const FVector Loc = P->GetActorLocation() - P->GetActorForwardVector() * 200.f + P->GetActorRightVector() * 100.f;
			if (APawn* Ally = P->GetWorld()->SpawnActor<APawn>(AllyClass, Loc, P->GetActorRotation(), Params))
			{
				if (!Ally->GetController())
				{
					Ally->SpawnDefaultController(); // BP equivalent: "Spawn AI From Class" does this for you
				}
			}
		});

	// --- M5 gaps: ally down / revive + Phase 2 raid cops ---
	Section = TEXT("Gang / Raid");
	Menu->AddButton(Controller, Tab, Section, TEXT("Spawn a raid cop 15 m ahead (DA_RaidTuning -> Raid Cop Class), active"), TEXT("SPAWN"),
		[Player]()
		{
			AHVPlayerCharacter* P = Player();
			UClass* CopClass = P ? UHVRaidTuning::Get(P->GetWorld())->RaidCopClass.LoadSynchronous() : nullptr;
			if (!CopClass)
			{
				return;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			const FVector Loc = P->GetActorLocation() + P->GetActorForwardVector() * 1500.f;
			if (APawn* Cop = P->GetWorld()->SpawnActor<APawn>(CopClass, Loc, (-P->GetActorForwardVector()).Rotation(), Params))
			{
				if (!Cop->GetController())
				{
					Cop->SpawnDefaultController();
				}
				if (AHVRaidCopAIController* AI = Cast<AHVRaidCopAIController>(Cop->GetController()))
				{
					AI->Activate(); // BP equivalent: call the Activate event on the controller
				}
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Down the nearest ally (he gets up after Revive Time)"), TEXT("DOWN"),
		[Player]()
		{
			AHVPlayerCharacter* P = Player();
			if (!P)
			{
				return;
			}
			AHVNPCCharacter* Nearest = nullptr;
			float BestDist = TNumericLimits<float>::Max();
			for (TActorIterator<AHVGangAIController> It(P->GetWorld()); It; ++It)
			{
				AHVNPCCharacter* Ally = Cast<AHVNPCCharacter>(It->GetPawn());
				if (Ally && !Ally->IsDead() && !Ally->IsDowned() && Ally->HealthComponent->bCanBeDowned)
				{
					const float Dist = FVector::Dist(Ally->GetActorLocation(), P->GetActorLocation());
					if (Dist < BestDist)
					{
						BestDist = Dist;
						Nearest = Ally;
					}
				}
			}
			if (Nearest)
			{
				Nearest->HealthComponent->ForceDown(P);
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Revive all downed allies now"), TEXT("REVIVE"),
		[Weak]()
		{
			UWorld* W = Weak.IsValid() ? Weak->GetWorld() : nullptr;
			for (TActorIterator<AHVGangAIController> It(W); W && It; ++It)
			{
				It->ReviveNow();
			}
		});
	Menu->AddInfo(Controller, Tab, Section, TEXT("Raid cops (state -> target)"),
		[Weak]()
		{
			FString Out;
			UWorld* W = Weak.IsValid() ? Weak->GetWorld() : nullptr;
			for (TActorIterator<AHVRaidCopAIController> It(W); W && It; ++It)
			{
				if (It->GetPawn())
				{
					Out += FString::Printf(TEXT("%s%s: %s%s"), Out.IsEmpty() ? TEXT("") : TEXT(", "), *It->GetPawn()->GetName(),
						It->IsActive() ? *UEnum::GetDisplayValueAsText(It->GetRaidState()).ToString() : TEXT("dormant"),
						It->GetTargetActor() ? *(FString(TEXT(" -> ")) + It->GetTargetActor()->GetName()) : TEXT(""));
				}
			}
			return Out.IsEmpty() ? FString(TEXT("none")) : Out;
		});

	// --- Player test (the real component, before the snap controls exist) ---
	Section = TEXT("Test on the player");
	Menu->AddInfo(Controller, Tab, Section, TEXT("Player cover"),
		[Player]()
		{
			const AHVPlayerCharacter* P = Player();
			const UHVCoverUserComponent* C = P ? P->CoverComponent.Get() : nullptr;
			if (!C || !C->IsInCover())
			{
				return FString(TEXT("not in cover"));
			}
			return FString::Printf(TEXT("%s %s%s"), *C->GetCover()->GetName(), // GetActorLabel is editor-only
				C->GetCover()->Height == EHVCoverHeight::High ? TEXT("(high)") : TEXT("(low)"),
				C->IsPeeking() ? (C->IsPeekingRight() ? TEXT(", peeking right") : TEXT(", peeking left")) : TEXT(", ducked"));
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Take the nearest cover in front"), TEXT("SNAP"),
		[Player, Cover]()
		{
			AHVPlayerCharacter* P = Player();
			UHVCoverSubsystem* C = Cover();
			if (!P || !C)
			{
				return;
			}
			AHVCoverPoint* Point = C->FindNearestCover(P->GetActorLocation(), P->GetActorForwardVector(), C->GetTuning()->SnapRadius * 2.f, P);
			if (Point && P->CoverComponent->EnterCover(Point))
			{
				// Test only: teleport onto the point facing the cover (step 4 moves you there properly).
				const float HalfHeight = P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				P->SetActorLocationAndRotation(Point->GetActorLocation() + FVector(0.f, 0.f, HalfHeight + 2.f), Point->GetCoverDirection().Rotation());
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Peek / duck"), TEXT("PEEK"),
		[Player]()
		{
			if (AHVPlayerCharacter* P = Player())
			{
				UHVCoverUserComponent* C = P->CoverComponent;
				C->SetPeeking(!C->IsPeeking(), C->IsPeekingRight());
			}
		});
	Menu->AddButton(Controller, Tab, Section, TEXT("Leave cover"), TEXT("LEAVE"),
		[Player]() { if (AHVPlayerCharacter* P = Player()) { P->CoverComponent->LeaveCover(); } });
	Menu->AddButton(Controller, Tab, Section, TEXT("Search: cover from a threat 15 m ahead"), TEXT("SEARCH"),
		[Player, Cover, LastSearch]()
		{
			AHVPlayerCharacter* P = Player();
			UHVCoverSubsystem* C = Cover();
			if (!P || !C)
			{
				return;
			}
			FHVCoverQuery Query;
			Query.From = P->GetActorLocation();
			Query.Threat = P->GetActorLocation() + P->GetActorForwardVector() * 1500.f;
			Query.Team = P->Team;
			Query.Asker = P;
			bool bDeferred = false;
			const AHVCoverPoint* Found = C->FindBestCover(Query, bDeferred);
			*LastSearch = bDeferred ? TEXT("deferred (budget), press again") : Found ? Found->GetName() + TEXT(" (green)") : TEXT("none found");
		},
		[LastSearch]() { return *LastSearch; });
}
