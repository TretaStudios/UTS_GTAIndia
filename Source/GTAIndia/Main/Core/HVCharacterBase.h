// Common base for the player and every NPC (cops, allies, goons, Bhai, Gupta): the things ANY character needs -
// team, health, melee/gun combat, AI sight visibility, shirt tint, a name for the HUD, and a death hook.
// Class tree:  AALSCharacter -> AHVCharacterBase -> AHVPlayerCharacter
//                                                -> AHVNPCCharacter -> AHVShopkeeper (and Blueprint children: cops, allies...)
// BP equivalent: a parent Character Blueprint "BP_HVCharacterBase" holding the shared components + variables;
// BP_Player and BP_NPC are its children. Component names (HealthComponent, CombatComponent, StimuliSource) are
// unchanged from before the refactor so saved Blueprint values survive.

#pragma once

#include "CoreMinimal.h"
#include "Character/ALSCharacter.h"
#include "GenericTeamAgentInterface.h"
#include "Combat/HVAimProvider.h"
#include "Core/HVTypes.h"
#include "HVCharacterBase.generated.h"

class UAIPerceptionStimuliSourceComponent;
class UHVCombatComponent;
class UHVHealthComponent;
class UMaterialInstanceDynamic;

UCLASS(Abstract)
class GTAINDIA_API AHVCharacterBase : public AALSCharacter, public IGenericTeamAgentInterface, public IHVAimProvider
{
	GENERATED_BODY()

public:
	AHVCharacterBase(const FObjectInitializer& ObjectInitializer);

	// IHVAimProvider: any character can hold a gun (AHVWeaponBase asks where to shoot). Base = eyes along the control
	// rotation; the player overrides it with the camera, NPCs with their AI focus target. BP equivalent: none (C++ interface).
	virtual bool GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const override;

	// IGenericTeamAgentInterface - AI perception tells friend from foe by this. BP equivalent: none (C++ only).
	virtual FGenericTeamId GetGenericTeamId() const override { return FGenericTeamId(static_cast<uint8>(Team)); }

	/** Gang <-> Police hostile, same team friendly, Civilians neutral to everyone (plan v4 section 6.1). */
	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

	/** Tints every shirt material slot. BP equivalent: "Set Vector Parameter Value" on the dynamic materials. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Appearance")
	void SetShirtTint(const FLinearColor& Color);

	// --- Tuning ---

	/** Default is set in each subclass constructor (Player Gang, NPC Police, Shopkeeper Civilian). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Team")
	EHVTeam Team = EHVTeam::Civilian;

	/** Name over the enemy health bar (set a Hinglish name in the Blueprint). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Character")
	FText DisplayName = NSLOCTEXT("Hafta", "NPCName", "Enemy");

	/** Mesh material slots that count as "the shirt". Defaults match the ALS mannequin (AnimMan). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	TArray<FName> ShirtMaterialSlots;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Appearance")
	FName ShirtColorParameter = TEXT("BaseColor");

	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UHVHealthComponent> HealthComponent = nullptr;

	/** Melee combo (and the pistol later). Assign a UHVMeleeDataAsset; empty = this character can't attack. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UHVCombatComponent> CombatComponent = nullptr;

	/** Procedural hit flinch of the hit body part when no hit-react montage is assigned (player, gang, cops, civilians). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<class UHVHitReactComponent> HitReactComponent = nullptr;

	/** Cover state (which cover point, crouched/peeking). Player snap and NPC brains drive it (Docs/Combat/Plan_Cover.md). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<class UHVCoverUserComponent> CoverComponent = nullptr;

	/** Makes the character visible to AI sight (cops, witnesses, allies). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UAIPerceptionStimuliSourceComponent> StimuliSource = nullptr;

	// --- Death (shared by player and every NPC; data-driven so cops/allies/goons need no extra C++) ---

	UFUNCTION(BlueprintPure, Category = "Hafta|Death")
	bool IsDead() const;

	/** Alive but at 0 HP, waiting for a revive (gang allies; HealthComponent->bCanBeDowned). Not a target for anyone. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Death")
	bool IsDowned() const;

	/**
	 * Is this character deliberately hunting Victim (a grudge / the Bhai war)? Same-team hits normally do no damage;
	 * a hunter's hits on his target do (UHVHealthComponent::CanBeDamagedBy). Base: never. NPCs ask their gang AI.
	 */
	virtual bool IsHuntingActor(const AActor* Victim) const { return false; }

	/**
	 * Multiplies every point of damage this character deals (gun and fists). 1 = normal. Gang followers get
	 * DA_GangTuning.FollowerDamageScale (0.5) so allies help but you get the kills.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Combat", meta = (ClampMin = "0"))
	float OutgoingDamageScale = 1.f;

	/**
	 * The player's cinematic finisher may be used on him (goons, cops, gang enemies: on). Story NPCs that must
	 * surrender or stay alive turn it off (Gupta in C++; Bhai is excluded by his Boss gang role).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Combat")
	bool bCanBeFinished = true;

	/** bCanBeFinished, alive and not downed. NPCs add their own rules (no Boss). BP equivalent: a pure function. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	virtual bool CanBeFinished() const { return bCanBeFinished && !IsDead() && !IsDowned(); }

	/** true: the body goes ragdoll on death (NPCs). The player ragdolls itself in its own HandleDeath, so it keeps this off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Death")
	bool bRagdollOnDeath = false;

	/** Seconds the body stays before it is destroyed (frees an animated-character slot on mobile). 0 = stays forever. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Death", meta = (ClampMin = "0"))
	float CorpseLifeSeconds = 0.f;

	/** Dead bodies stop blocking shots and sight traces, so you can shoot the next enemy standing behind one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Death")
	bool bCorpseIgnoresBullets = true;

	/**
	 * NPC corpses: once the ragdoll has come to rest (pelvis slower than RagdollRestSpeed), the bodies are put to sleep
	 * and animation + ALS ragdoll ticking stop, so a pile of corpses costs ~nothing on mobile. First check this many
	 * seconds after death, then once a second. 0 = never freeze.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Death", meta = (ClampMin = "0"))
	float RagdollFreezeCheckDelay = 3.f;

	/** cm/s. Below this the ragdoll counts as settled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Death", meta = (ClampMin = "0"))
	float RagdollRestSpeed = 15.f;

	/** Freeze anyway after this many seconds even if it still jitters (stuck on a ledge...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Death", meta = (ClampMin = "0"))
	float RagdollMaxSimSeconds = 8.f;

	/**
	 * Push the ragdoll (the gun calls this for the killing shot). VelChange = ignore body mass (cm/s).
	 * BP equivalent: Mesh -> "Add Impulse" with Bone Name.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Death")
	void AddRagdollImpulse(FVector Impulse, FName BoneName, bool bVelChange = true);

	/** Blueprint callback on death: play a sound/FX, drop loot, spawn a pickup... Killer = whoever dealt the last hit (may be null). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Death", meta = (DisplayName = "On Character Died"))
	void OnCharacterDied(AActor* Killer);

protected:
	virtual void BeginPlay() override;

	/** One dynamic material per ShirtMaterialSlots entry. Players always call it; NPCs only when they tint. */
	void CreateShirtMaterials();

	/** Runs when HealthComponent->OnDied fires. Base: stop attacking. Player adds ragdoll + fail mission. */
	virtual void HandleDeath(AActor* Killer);

	/** "Who hit me": runs on every damage taken (alive). Base: nothing. NPCs hand it to their AI (self-defense, cops). */
	virtual void HandleDamaged(AActor* Attacker, float Damage) {}

	/** Sets the Weapon-channel responses: capsule ignores bullets, mesh (physics asset) blocks them. Runs in BeginPlay. */
	void ApplyWeaponCollision();

	/** Checks whether the corpse ragdoll has settled; if so, freezes it (see RagdollFreezeCheckDelay). */
	void CheckRagdollRest();

	/** Puts the ragdoll to sleep and stops animation/ALS ticking. Virtual so NPCs can also drop their controller. */
	virtual void FreezeRagdoll();

	double DeathTime = 0.0;
	FTimerHandle RagdollRestTimer;

private:
	UFUNCTION()
	void HandleDied(AActor* Victim, AActor* Killer);

	UFUNCTION()
	void HandleDamageTaken(float NewHealth, float Delta, AActor* DamageCauser);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ShirtMaterials;
};
