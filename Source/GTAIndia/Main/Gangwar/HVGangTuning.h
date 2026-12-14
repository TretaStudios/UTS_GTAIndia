// Every gang-ally number in one Data Asset (DA_GangTuning, assigned on BP_HVGameMode -> Gang Tuning).
// Empty slot = these C++ defaults. Cover v2 step D (allies); step F adds the grudge section.
// BP equivalent: a Primary Data Asset Blueprint with variables.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVGangTuning.generated.h"

class UDataTable;
class UWorld;
class APawn;

/** How a downed follower looks until he is back (M5 gaps addendum). */
UENUM(BlueprintType)
enum class EHVGangDownStyle : uint8
{
	Respawn,        // ragdolls like a kill, hides, then the same actor reappears behind the player at full health
	CrouchInjured   // stays on the spot crouched in the ALS Injured pose, then gets up
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVGangTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** DA_GangTuning from the game mode, else the C++ defaults. Never null. */
	static const UHVGangTuning* Get(const UWorld* World);

	// --- Following the player ---

	/** He walks after you when you are further than this (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Follow", meta = (ClampMin = "100"))
	float FollowDistance = 350.f;

	/** ... and runs when further than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Follow", meta = (ClampMin = "100"))
	float FollowRunDistance = 800.f;

	/** In a fight, he drops it and comes back to you when you are further than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Follow", meta = (ClampMin = "300"))
	float FollowLeash = 1800.f;

	/** Allies only start following once you come this close the first time (cm). 0 = follow from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Follow", meta = (ClampMin = "0"))
	float RecruitRadius = 0.f;

	// --- Fighting ---

	/** He shoots cops that are in a fight (chasing / shooting) within this distance (cm). Calm cops are left alone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat", meta = (ClampMin = "500"))
	float EngageRange = 2500.f;

	/** How often he picks his target again (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat", meta = (ClampMin = "0.1"))
	float TargetRecheckInterval = 0.5f;

	/** Cover is searched around YOU (not around the enemy) within this radius (cm): allies stay at your side. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat", meta = (ClampMin = "200"))
	float CoverNearPlayerRadius = 900.f;

	/** Shots per burst (random X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat")
	FIntPoint BurstShots = FIntPoint(2, 4);

	/** Pause between bursts (s, random X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat")
	FVector2D BurstPause = FVector2D(0.8f, 1.6f);

	/** Delay before the first shot after he draws (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat", meta = (ClampMin = "0"))
	float FirstShotDelay = 0.6f;

	/** He holds fire when YOU are this close to his line of fire (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat", meta = (ClampMin = "0"))
	float LineOfFireRadius = 70.f;

	/** No usable cover: he keeps this distance band from his target while shooting in the open (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Combat")
	FVector2D OpenFightDistance = FVector2D(600.f, 1500.f);

	// --- Down / revive + damage (M5 gaps; followers only, guards still die) ---

	/** A follower at 0 HP goes down (crouched, no gun) instead of dying, and gets up again by himself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down")
	bool bFollowersCanBeDowned = true;

	/** Seconds a downed follower stays down before he gets up (user: adjustable, default 10). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down", meta = (ClampMin = "1"))
	float ReviveTime = 10.f;

	/** While a follower hunts the player (grudge / Bhai war) he deals FULL damage; FollowerDamageScale only applies in normal fights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge")
	bool bGrudgeFullDamage = true;

	/** Respawn = ragdoll, hide, come back behind you. CrouchInjured = the old crouch pose on the spot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down")
	EHVGangDownStyle DownStyle = EHVGangDownStyle::Respawn;

	/** Respawn style: the ragdoll body is hidden this many seconds after going down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down", meta = (ClampMin = "0"))
	float DownHideDelay = 3.f;

	/** Respawn style: he reappears this far behind the player (cm, random X..Y), off camera, on the NavMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down")
	FVector2D RespawnDistance = FVector2D(800.f, 1500.f);

	/** Respawn style: health he comes back with (fraction of max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down", meta = (ClampMin = "0.05", ClampMax = "1"))
	float RespawnHealthFraction = 1.f;

	/** Respawn style: how many random spots are tried before falling back to his original spawn spot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down", meta = (ClampMin = "1"))
	int32 RespawnTries = 8;

	/** CrouchInjured style: health he gets up with (fraction of max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down", meta = (ClampMin = "0.05", ClampMax = "1"))
	float ReviveHealthFraction = 0.5f;

	/** Followers' gun and fist damage is multiplied by this (AHVCharacterBase::OutgoingDamageScale): allies help, you get the kills. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Down", meta = (ClampMin = "0"))
	float FollowerDamageScale = 0.5f;

	// --- Covering fire for the player ---

	/** An ally in cover gives YOU covering fire when you reload, run to cover, or are low on health. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|CoverFire")
	bool bCoverThePlayer = true;

	/** "Low on health" for the above (fraction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|CoverFire", meta = (ClampMin = "0", ClampMax = "1"))
	float PlayerLowHealth = 0.35f;

	/** How long one covering-fire order for you lasts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|CoverFire", meta = (ClampMin = "0.5"))
	float PlayerCoverFireDuration = 3.f;

	/** At most one order for you per this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|CoverFire", meta = (ClampMin = "0"))
	float PlayerCoverFireCooldown = 6.f;

	// --- Guards (Bhai's bodyguards, GangRole = Guard; step F) ---

	/** A guard fights cops who are in a fight (chase / combat) within this distance of his POST (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Guard", meta = (ClampMin = "300"))
	float GuardEngageRange = 2000.f;

	/** A guard's cover is searched around his post within this radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Guard", meta = (ClampMin = "200"))
	float GuardCoverRadius = 900.f;

	/** Back at the post when this close (cm); then he turns to face the way he was placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Guard", meta = (ClampMin = "20"))
	float GuardPostAcceptance = 60.f;

	// --- Escort (guards walk behind Bhai, then take spots around where he stops; Docs/Mission/Plan_Mission1End_BhaiRoute_Chain.md D) ---

	/** Escort slot: how far behind the leader a guard walks (cm, X..Y; the guards are spread over this range). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort")
	FVector2D EscortSlotDistance = FVector2D(200.f, 400.f);

	/** Escort slot: how far to the side of the leader's line (cm). Never less than EscortLaneHalfWidth. Guards alternate sides. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "0"))
	float EscortSlotSide = 120.f;

	/** Each guard starts walking this many seconds (random X..Y) after the one before him, so nobody walks in front of Bhai. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort")
	FVector2D EscortStagger = FVector2D(0.5f, 1.5f);

	/** Bhai's lane: slots closer than this to his line (cm) are shifted sideways. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "0"))
	float EscortLaneHalfWidth = 80.f;

	/** A guard runs when he is further than this from his slot (cm); closer he walks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "100"))
	float EscortRunDistance = 700.f;

	/** At his slot when this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "20"))
	float EscortSlotAcceptance = 100.f;

	/** Spot around the destination: distance from it (cm, X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort")
	FVector2D EscortFitRadius = FVector2D(150.f, 500.f);

	/** Spot around the destination: at least this far from the other guards and from Bhai (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "0"))
	float EscortFitSpacing = 120.f;

	/** Spot around the destination: random tries before the nearest reachable point is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "1"))
	int32 EscortFitTries = 12;

	/** Spot around the destination: not inside this half-angle (deg) of the line the destination faces (the doorway). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "0", ClampMax = "90"))
	float EscortDoorwayHalfAngle = 25.f;

	/** The spot must be within this height (cm) of the destination (same floor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Escort", meta = (ClampMin = "50"))
	float EscortFitHeightTolerance = 150.f;

	// --- Grudge (you hit a gang member; step F) ---

	/** He forgets you this many seconds after your last hit on him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge", meta = (ClampMin = "1"))
	float GrudgeForgetTime = 20.f;

	/** ... or as soon as you are further than this from him (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge", meta = (ClampMin = "500"))
	float GrudgeBreakDistance = 3000.f;

	/** A FOLLOWER who is angry with you uses his fists (user's pick). Off = his gun, like a guard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge")
	bool bFollowerGrudgeUsesFists = true;

	/** Seconds between his punches in a fist grudge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge", meta = (ClampMin = "0.2"))
	float GrudgePunchInterval = 1.2f;

	/** You hit Bhai: the whole gang hunts you. They give up this many seconds after your last hit on any of them. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge", meta = (ClampMin = "0"))
	float BhaiWarForgetTime = 0.f;

	/** Bhai (GangRole Boss) takes no damage from you (a story NPC). The hit still starts the war. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Grudge")
	bool bBossInvulnerable = true;

	// --- Lines (DT_Barks_Gang rows; missing row = silent) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Lines")
	TObjectPtr<UDataTable> BarkTable = nullptr;

	/** Said by the ally who starts covering fire ("Cover de raha hoon!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Lines")
	FName BarkCoverFire = TEXT("Gang_CoverFire");

	/** Said by a gang member you hit ("Haath kaise lagaya be?!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Lines")
	FName BarkGrudge = TEXT("Gang_Grudge");

	/** Said by the gang when you hit Bhai ("Bhai pe haath?! Khatam karo isko!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Lines")
	FName BarkBhaiAttacked = TEXT("Gang_BhaiAttacked");

	/** Said when he lets you go ("Chal nikal... agli baar nahi chhodunga."). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Lines")
	FName BarkForget = TEXT("Gang_Forget");

	/** The same ally says it at most once per this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Lines", meta = (ClampMin = "0"))
	float BarkCooldown = 8.f;

	// --- Raid lines (Phase 2, appended; said by the ally or Bhai through AHVEncounterManager) ---

	/** Ally: a zone has no cops left ("Saaf hai, aage chalo!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkZoneClear = TEXT("Gang_ZoneClear");

	/** Ally: he starts a reload ("Goli bhar raha hoon, cover de!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkReloading = TEXT("Gang_Reloading");

	/** Ally (Bhai if the ally is down): a cop went down ("Ek gaya!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkCopDown = TEXT("Gang_CopDown");

	/** Ally: queued cops arrive ("Aur aa rahe hain!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkReinforcements = TEXT("Gang_Reinforcements");

	/** Bhai: he got shot ("Arre, mujhe lagi! Dhyan rakh!"). Has its own cooldown (BhaiHitBarkCooldown). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkBhaiHit = TEXT("Bhai_Hit");

	/** Bhai: below the low-health share of DA_RaidEncounter, once per life ("Jaldi kar, zyada der nahi tikunga!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkBhaiLowHealth = TEXT("Bhai_LowHealth");

	/** Bhai: close to the van, once ("Van aa gayi, chal baith!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines")
	FName BarkBhaiNearVan = TEXT("Bhai_NearVan");

	/** Raid lines share ONE cooldown (s), so the ally and Bhai never talk over each other. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines", meta = (ClampMin = "0"))
	float RaidBarkCooldown = 4.f;

	/** Bhai's "I'm hit" line at most once per this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|RaidLines", meta = (ClampMin = "0"))
	float BhaiHitBarkCooldown = 12.f;

	// --- Dev menu ---

	/** What the dev menu's "Spawn gang ally" button spawns (BP_Gang_Ally). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|Dev")
	TSoftClassPtr<APawn> AllyClass;

	// --- Friendly fire (improvements A5, appended 2026-12-03) ---

	/** Your hits on gang members / Bhai do damage. Off (default) = they only flinch and complain.
	 *  Only YOUR hits: cops still hurt and down them. A member hunting you (grudge / war) always takes your damage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire")
	bool bFriendlyFireDamage = false;

	/** A hit on a gang member (not Bhai) starts his personal grudge (the old step F behaviour). Off = he only complains. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire")
	bool bPersonalGrudgeOnFriendlyFire = false;

	/** Seconds before the same NPC complains again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire", meta = (ClampMin = "0"))
	float FriendlyFireBarkCooldown = 4.f;

	/** A gang member you hit says one of these (random; DT_Barks_Gang rows). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire")
	TArray<FName> FriendlyFireBarkRows = { TEXT("Gang_FriendlyFire_1"), TEXT("Gang_FriendlyFire_2"), TEXT("Gang_FriendlyFire_3") };

	/** Bhai's line when you hit him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire")
	FName BhaiFriendlyFireBarkRow = TEXT("Bhai_FriendlyFire");

	/** Bhai's last warning (one hit before the war). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire")
	FName BhaiWarningBarkRow = TEXT("Bhai_FFWarning");

	/** Hits on Bhai inside BhaiWarHitWindow that start the Bhai war. 1 = the first hit (old behaviour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire", meta = (ClampMin = "1"))
	int32 BhaiWarHitCount = 4;

	/** Seconds a hit on Bhai is remembered for BhaiWarHitCount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang|FriendlyFire", meta = (ClampMin = "0.1"))
	float BhaiWarHitWindow = 6.f;
};
