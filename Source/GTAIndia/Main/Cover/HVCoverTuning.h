// Every cover number in one Data Asset (DA_CoverTuning, assigned on BP_HVGameMode -> Cover Tuning).
// Empty slot = these C++ defaults. Later steps (cop cover, covering fire, player snap, gang allies) add their
// sections here too.
// BP equivalent: a Primary Data Asset Blueprint with variables.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVCoverTuning.generated.h"

class UAnimSequenceBase;

UCLASS(BlueprintType)
class GTAINDIA_API UHVCoverTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- Search (Find Best Cover) ---

	/** How far from himself an NPC looks for cover (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "100"))
	float SearchRadius = 1500.f;

	/** Never pick cover closer to the threat than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "0"))
	float MinThreatDistance = 350.f;

	/** ...or further than this (out of pistol range) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "100"))
	float MaxThreatDistance = 2500.f;

	/** Best fighting distance from the threat (cm). Points near it score higher. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "0"))
	float IdealThreatDistance = 1200.f;

	/** A point protects from the threat when the threat lies within this angle of its arrow (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "10", ClampMax = "90"))
	float ProtectionAngle = 60.f;

	/** Score bonus for facing the threat straight on (scaled by how straight). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search")
	float WeightFacing = 600.f;

	/** Score lost per cm he has to run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search")
	float WeightRunDistance = 0.5f;

	/** Score lost per cm away from IdealThreatDistance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search")
	float WeightRangeError = 0.3f;

	/** Only the best few points get a line-of-fire trace (cost on the phone: one trace each). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "1", ClampMax = "8"))
	int32 LineOfFireChecks = 3;

	/** Cover searches allowed per frame in the whole world; the rest wait for the next frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Search", meta = (ClampMin = "1"))
	int32 MaxQueriesPerFrame = 2;

	// --- Using cover ---

	/** High cover: how far sideways he steps out to shoot (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "0"))
	float HighPeekOffset = 70.f;

	/** Eye height used for line-of-fire traces: crouched behind low cover is protected, standing shoots over (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "0"))
	float PeekEyeHeight = 150.f;

	/** Within this distance of a point he counts as "at" it (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "10"))
	float ArriveRadius = 60.f;

	/** Player snap: the nearest point within this distance is used (step 4) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "50"))
	float SnapRadius = 250.f;

	// --- NPC shooters in cover (cops now, gang allies in step 5) ---

	/** Pistol cops look for cover in a gunfight. Off = the old "stand in the open and shoot". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI")
	bool bCopsUseCover = true;

	/** Shooters of one team allowed out of cover at the same time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "1"))
	int32 PeekTokensPerTeam = 2;

	/** Seconds ducked behind cover between peeks (random in X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI")
	FVector2D HideTime = FVector2D(1.5f, 3.f);

	/** Seconds out of cover shooting per peek (random in X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI")
	FVector2D PeekTime = FVector2D(2.f, 3.5f);

	/** Peeks from one cover before he moves to another (keeps the fight moving). 0 = never moves on his own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "0"))
	int32 PeeksBeforeMove = 3;

	/** No usable cover found: try again after this many seconds (fights in the open meanwhile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "0.5"))
	float NoCoverRetryTime = 3.f;

	/** Running to a cover point takes longer than this = give it up (blocked path). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "1"))
	float MoveToCoverTimeout = 8.f;

	/** While fighting from cover he keeps tracking you this long without sight (ducked = can't see) before he searches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "1"))
	float CoverLoseSightTime = 12.f;

	/** Reload behind cover when the magazine is below this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float ReloadInCoverBelow = 0.5f;

	// --- Cover v2 step C: NPCs like the player ---

	/** NPC gunmen use the same cover pose as the player (crouch-cover anims, facing the cover, high-cover step out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI")
	bool bNPCCoverPose = true;

	/** Look for cover around the TARGET (the player), not around the NPC: he never picks cover far from the fight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI")
	bool bSearchAroundTarget = true;

	/** With the above: cover must be within this distance of the target (cm). Also capped by Max Threat Distance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "300"))
	float AICoverMaxFromTarget = 1500.f;

	/** With the above: he won't run further than this to reach it (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|AI", meta = (ClampMin = "100"))
	float AIMaxRunDistance = 2000.f;

	// --- Covering fire + suppression (Cover v2 step D) ---

	/** When a gunman runs to new cover, a teammate in cover fires at the enemy to keep his head down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire")
	bool bCoveringFire = true;

	/** Covering fire lasts at most this long (or until the mover reaches cover) (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire", meta = (ClampMin = "0.5"))
	float CoverFireMaxDuration = 4.f;

	/** Covering fire is aimed at where the enemy is, not at him: spread is multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire", meta = (ClampMin = "1"))
	float CoverFireSpreadScale = 2.5f;

	/** A shot passing this close to someone in cover suppresses him (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire", meta = (ClampMin = "0"))
	float SuppressRadius = 200.f;

	/** A suppressed NPC stays ducked this long after the last close shot (s). The player is not affected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire", meta = (ClampMin = "0"))
	float SuppressTime = 1.5f;

	/** The PLAYER's shots suppress too. Off (default): only NPC covering fire pins enemies down, so cops still shoot
	 *  back while you hold the trigger (on = they stay ducked as long as you keep firing near them). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire")
	bool bPlayerShotsSuppress = false;

	/** Even under constant fire, a suppressed NPC pops out again after this long ducked (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire", meta = (ClampMin = "0.5"))
	float MaxSuppressedTime = 3.f;

	/** A peeking NPC ducks when suppressed, but only after peeking at least this long (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|CoverFire", meta = (ClampMin = "0"))
	float MinPeekBeforeDuck = 0.6f;

	// --- Slide into cover (AI only) ---

	/** Chance (0..1) that a run to cover ends in a slide. Rolled once per run. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide", meta = (ClampMin = "0", ClampMax = "1"))
	float SlideChance = 0.35f;

	/** One NPC slides at most once per this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide", meta = (ClampMin = "0"))
	float SlideCooldown = 8.f;

	/** The slide starts when he is this close to the cover point (cm) ... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide", meta = (ClampMin = "100"))
	float SlideStartDistance = 320.f;

	/** ... and running at least this fast (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide", meta = (ClampMin = "0"))
	float SlideMinSpeed = 300.f;

	/** How long the slide glide takes (s). The body is moved by code (the anim has no root motion). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide", meta = (ClampMin = "0.2"))
	float SlideDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide", meta = (ClampMin = "0.1"))
	float SlidePlayRate = 1.2f;

	/** After a slide he pops up and shoots at once (if a peek token is free) instead of hiding first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide")
	bool bShootAfterSlide = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide")
	TObjectPtr<UAnimSequenceBase> SlideLeft = nullptr;

	/** Empty = Slide Left is used for both sides (until a mirrored copy exists). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Slide")
	TObjectPtr<UAnimSequenceBase> SlideRight = nullptr;

	// --- Cover pose animation (Cover v2 step B; player now, NPCs in step C) ---
	// Played as looping montages in ALS's "BaseLayer" slot: that slot sits BELOW the overlay layer, so the arms still
	// hold whatever is equipped (pistol, rifle, fists). Low cover only: high cover keeps the normal ALS standing pose.
	// Left / Right = which way along the cover he faces (the side he will lean out of). Empty slot = no pose change.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> LowIdleLeft = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> LowIdleRight = nullptr;

	/** Shuffling along the cover. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> LowMoveLeft = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> LowMoveRight = nullptr;

	/** At the cover's end, pushing the stick outward: looks round the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> LowLookLeft = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> LowLookRight = nullptr;

	/** High cover (walls): standing wall-hug idle (looking LEFT, or both sides when High Idle Right is empty).
	 *  Empty = the normal ALS standing pose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> HighIdle = nullptr;

	/** Optional: high-cover idle looking RIGHT. Empty = High Idle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> HighIdleRight = nullptr;

	/** Optional: sliding along a wall (standing). Empty = the idle (no step anim). E.g. from a stand-cover pack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> HighMoveLeft = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	TObjectPtr<UAnimSequenceBase> HighMoveRight = nullptr;

	/** Anim slot the pose plays in (must exist in the AnimBP). "BaseLayer" keeps the weapon overlay on top. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	FName PoseSlot = TEXT("BaseLayer");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim", meta = (ClampMin = "0"))
	float PoseBlendIn = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim", meta = (ClampMin = "0"))
	float PoseBlendOut = 0.25f;

	/** Speed along the cover above which the Move anim plays (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim", meta = (ClampMin = "0"))
	float PoseMoveMinSpeed = 25.f;

	/**
	 * Body yaw in cover = facing the cover + this. 180 = BACK to the wall (GTA style; how the cover anims are made:
	 * measured 2026-12-01, the "_Left" anims lean to the character's own left). Left/Right anims are picked from the
	 * character's own side after this turn, so they stay correct for any value.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	float PoseYawOffsetLeft = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim")
	float PoseYawOffsetRight = 180.f;

	/** How fast the body turns to the cover facing (higher = snappier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Anim", meta = (ClampMin = "1"))
	float PoseTurnSpeed = 10.f;

	// --- Moving along cover (shared by the player and NPCs) ---

	/** Knee-high probe toward the cover this far ahead of the body: no obstacle = the cover's end, he stops (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "10"))
	float EdgeProbeAhead = 45.f;

	/** How far the probe reaches toward the cover (stand-off + a margin) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "30"))
	float WallProbeDistance = 110.f;

	/** High cover: speed of the step out to shoot and back (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Use", meta = (ClampMin = "50"))
	float PeekStepSpeed = 450.f;

	// --- Player cover (COVER button) ---

	/** The COVER button lights up when a free point is within this distance in front of the camera (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "100"))
	float PlayerCoverRadius = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "100"))
	bool bPlayerCoverPose = true;

	/** Further than this = he runs to the cover, closer = he walks (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "0"))
	float RunToCoverDistance = 300.f;

	/** Getting to the cover takes longer than this = give up (blocked) (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "0.5"))
	float PlayerApproachTimeout = 3.f;

	/** Stick pushed away from the cover at least this much (0..1, dot) ... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "0", ClampMax = "1"))
	float LeaveInputDot = 0.7f;

	/** ... for this long = leave cover (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "0"))
	float LeaveInputTime = 0.2f;

	/** FIRE in cover without AIM: he pops out to shoot, and ducks back this long after the last shot (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "0"))
	float FirePeekReturnDelay = 0.5f;

	/** How often the COVER button checks for nearby cover (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Player", meta = (ClampMin = "0.05"))
	float ButtonCheckInterval = 0.2f;

	// --- Grid ---

	/** Size of one lookup cell (cm). Leave it unless a level has hundreds of points. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Grid", meta = (ClampMin = "100"))
	float CellSize = 400.f;
};
