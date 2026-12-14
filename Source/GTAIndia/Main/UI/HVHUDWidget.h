// In-game HUD: health bar (top-left, green), objective (top-centre), enemy bar (top-centre), money + wanted block
// (top-right), ammo, aim dot, interact prompt, toast, and the witness phone-call bar over his head.
// Values are polled ~10x per second, so it never goes stale after a respawn.
//
// Blueprint-friendly (Docs/Police/Plan_Widgets.md): make a Widget Blueprint child and name widgets like the
// BindWidgetOptional members below to use your own layout (all optional). Or keep the C++ layout and override the
// On... events (call Parent to keep the default behaviour). With no Designer layout the C++ builds the default one.
// BP equivalent: a HUD Widget Blueprint with Text/ProgressBar widgets bound to the player and the mission subsystem.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/HVTypes.h"
#include "HVHUDWidget.generated.h"

class UImage;
class UProgressBar;
class UTextBlock;
class UWidget;
class UHVWantedWidget;
class UHVWitnessComponent;
class AHVPlayerCharacter;

UCLASS()
class GTAINDIA_API UHVHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Hafta|HUD")
	void ShowToast(const FText& Text, float Seconds = 3.f);

	/** Text in front of the money number. The rupee sign; if the font shows a box, use "Rs". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	FString MoneyPrefix = TEXT("₹ ");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	FText PistolToastText = NSLOCTEXT("Hafta", "PistolToast", "Pistol received");

	/** Seconds the enemy health bar stays after the last hit given or taken. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	float EnemyBarSeconds = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	int32 FontSize = 22;

	/** Seconds between value refreshes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	float PollInterval = 0.1f;

	/**
	 * Master switch for the white aim dot (off = never, whatever the weapon or player setting says).
	 * Which weapons have a dot: DA_Weapon_* -> Crosshair Type. When it shows: UHVPlayerSettings::AimDotMode.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	bool bShowAimDot = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD", meta = (ClampMin = "2"))
	float AimDotSize = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	FLinearColor AimDotColor = FLinearColor::White;

	/** The aim dot's colour while the crosshair is over an enemy (aim assist scan). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD")
	FLinearColor AimDotEnemyColor = FLinearColor(1.f, 0.1f, 0.08f);

	// --- Hit marker (an X at the screen centre when your bullet hits an enemy) ---

	/** Master switch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker")
	bool bShowHitMarker = true;

	/** Length of each of the 4 bars (px). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker", meta = (ClampMin = "1"))
	float HitMarkerSize = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker", meta = (ClampMin = "1"))
	float HitMarkerThickness = 3.f;

	/** Empty space between the centre and the inner end of each bar (px). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker", meta = (ClampMin = "0"))
	float HitMarkerGap = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker")
	FLinearColor HitMarkerHitColor = FLinearColor::White;

	/** The shot killed or downed him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker")
	FLinearColor HitMarkerKillColor = FLinearColor(1.f, 0.1f, 0.08f);

	/** Seconds it stays, fading out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker", meta = (ClampMin = "0.05"))
	float HitMarkerTime = 0.25f;

	/** A headshot draws the X this many times bigger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|HUD|HitMarker", meta = (ClampMin = "1"))
	float HeadshotScale = 1.3f;

	// --- Player health bar (top-left) ---

	/** Distance from the top-left corner (px). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FVector2D HealthBarPadding = FVector2D(24.f, 24.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FVector2D HealthBarSize = FVector2D(320.f, 18.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor HealthBarColor = FLinearColor(0.15f, 0.8f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor HealthBarBackColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	// --- Wanted block (top-right) + witness call bar ---

	/** Class of the wanted block (eye + "Police ko pata hai"). Empty = the C++ UHVWantedWidget. Set by the controller. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	TSubclassOf<UHVWantedWidget> WantedWidgetClass;

	/** Offset of the wanted block from the top-right corner (px). It sits under the money. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FVector2D WantedOffset = FVector2D(-140.f, 64.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FVector2D CallBarSize = FVector2D(110.f, 10.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor CallBarColor = FLinearColor(1.f, 0.55f, 0.1f);

	// --- Arrest bar (top-right, under the wanted block) ---

	/** Offset of the arrest label from the top-right corner (px). The bar sits ArrestBarGap below it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Arrest")
	FVector2D ArrestOffset = FVector2D(-140.f, 132.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Arrest")
	float ArrestBarGap = 28.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Arrest")
	FVector2D ArrestBarSize = FVector2D(200.f, 12.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Arrest")
	FLinearColor ArrestBarColor = FLinearColor(0.9f, 0.1f, 0.08f);

	/** The bar and label blink once the bar is this full (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Arrest", meta = (ClampMin = "0", ClampMax = "1"))
	float ArrestBlinkFrom = 0.75f;

	/** Blinks per second near a full bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Arrest", meta = (ClampMin = "0"))
	float ArrestBlinkRate = 4.f;

	// --- Next-mission countdown (A1, top-centre in the objective slot during the free-play wait) ---

	/** Colour of the countdown text. The words come from the mission asset (NextMissionCountdownFormat). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Countdown")
	FLinearColor CountdownColor = FLinearColor(1.f, 0.85f, 0.3f);

	/** Dark plate behind the countdown text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Countdown")
	FLinearColor CountdownBackColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	// --- Boss bar (A2, wide top bar for the step's FHVMissionStep::BossTargetId) ---

	/** Y of the boss name (px from the top); the bar sits BossBarGap below it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	float BossBarTop = 52.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	float BossBarGap = 28.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	FVector2D BossBarSize = FVector2D(520.f, 16.f);

	/** Fill colour for an enemy boss (Gupta). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	FLinearColor BossEnemyColor = FLinearColor(0.9f, 0.12f, 0.08f);

	/** Fill colour for someone on your side (Bhai on the escort). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	FLinearColor BossAllyColor = FLinearColor(0.15f, 0.8f, 0.2f);

	/** While the boss bar shows, the small enemy bar moves down by this much (px) so they don't overlap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	float EnemyBarShiftUnderBoss = 50.f;

	/** Seconds between retries when the step's boss actor isn't found yet (spawned later). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar", meta = (ClampMin = "0.1"))
	float BossRetryInterval = 1.f;

	// --- Missing-widget safety net ---

	/**
	 * A Designer layout (WBP_HVHUD) that lacks CountdownText, BossNameText/BossBar or EnemyNameText/EnemyBar gets the
	 * code-built ones added to its root Canvas Panel at construct, so a bar never silently disappears.
	 * Off = only what the Designer has. BP equivalent: Is Valid -> Construct Widget -> Add Child To Canvas.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	bool bAddMissingWidgets = true;

	// --- Enemy bar (small top bar for whoever you last hit / who hit you). Same build as the boss bar. ---

	/** Y of the enemy name (px from the top); the bar sits EnemyBarGap below it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|EnemyBar")
	float EnemyBarTop = 54.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|EnemyBar")
	float EnemyBarGap = 28.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|EnemyBar")
	FVector2D EnemyBarSize = FVector2D(260.f, 12.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|EnemyBar")
	FLinearColor EnemyBarColor = FLinearColor(0.95f, 0.5f, 0.1f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|EnemyBar")
	FLinearColor EnemyNameColor = FLinearColor(1.f, 0.6f, 0.4f);

	/** Boss name text colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|BossBar")
	FLinearColor BossNameColor = FLinearColor::White;

	// --- Screen markers (A3 destination, A4 alerts). Looks: DA_ScreenMarkers on BP_HVGameMode -> Marker Styles ---

	/** Show the on-screen destination marker (hexagon + "19 M"). The 3D circle is AHVMissionMarker::bShowWorldMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Markers")
	bool bShowDestinationMarker = true;

	/** Show alert markers (UHVAlertMarkerSubsystem: witnesses calling the police ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI|Markers")
	bool bShowAlertMarkers = true;

	/** The actor the boss bar follows right now (null = hidden). */
	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	AActor* GetBossTarget() const { return bBossShown ? BossTarget.Get() : nullptr; }

	/** Redraws the ammo block + dot from the equipped gun. Called on every weapon state event. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|HUD")
	void RefreshWeaponUI();

	// --- Getters (BP) ---

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	float GetHealthFraction() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	int32 GetMoney() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	FText GetObjective() const;

	// --- Designer slots (Widget Blueprint child: name a widget like this to use it; all optional) ---

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthBar = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ObjectiveText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MoneyText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ToastText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EnemyNameText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> EnemyBar = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AmmoText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FireModeText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> AimDot = nullptr;

	/** Hit marker X. Optional: name any widget "HitMarker" (a panel of Images works best). Without one the C++ adds a code-built X. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HitMarker = nullptr;

	/** The wanted block. In a Designer layout, add a UHVWantedWidget (or a child WBP) named "Wanted". */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UHVWantedWidget> Wanted = nullptr;

	/** Witness call progress bar; must sit in a Canvas Panel so the HUD can move it over his head. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> CallBar = nullptr;

	/** Arrest bar: fills while a cop is close enough to arrest you. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ArrestBar = nullptr;

	/** Label over the arrest bar (DA_PoliceTuning -> Arrest Label / Arrested Label). */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ArrestText = nullptr;

	/** Next-mission countdown ("{Title} - 1:23 mein"). Shown in the objective slot; the objective hides meanwhile. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountdownText = nullptr;

	/** Boss bar name + bar (A2). */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossNameText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> BossBar = nullptr;

	// --- Blueprint hooks (BlueprintNativeEvent: override; call Parent to keep the default) ---

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnHealthChanged(float Fraction);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnObjectiveChanged(const FText& Objective);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnMoneyChanged(int32 Money);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnPromptChanged(const FText& Prompt, bool bVisible);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnToast(const FText& Text, float Seconds);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnEnemyChanged(const FText& Name, float Fraction, bool bVisible);

	/** Witness on the phone: Progress 0..1 and his head's position in the HUD's coordinates. bVisible false = hide. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnCallProgress(float Progress, FVector2D WidgetPosition, bool bVisible);

	/** A cop is arresting you: Fraction 0..1 (smoothed), bArrested = full (hands up). bVisible false = hide.
	 *  Called every frame while shown (the default blinks near full), once when it hides. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnArrestProgress(float Fraction, bool bVisible, bool bArrested);

	/** Free-play wait before the next mission: the formatted line, or bVisible false = hide. Fires on change only. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnNextMissionCountdown(const FText& Text, bool bVisible);

	/** Boss bar: name, health 0..1, bAlly (green) or enemy (red). bVisible false = hide (dead, downed, no boss step). */
	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnBossChanged(const FText& Name, float Fraction, bool bAlly, bool bVisible);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildLayout();
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bBold = false);

	// One builder per block, shared by BuildLayout (no Designer) and AddMissingWidgets (Designer lacks it).
	void BuildCountdown(class UCanvasPanel* Root);
	void BuildEnemyBar(class UCanvasPanel* Root);
	void BuildBossBar(class UCanvasPanel* Root);
	void AddMissingWidgets();

	/** True when the enemy bar is code-built (its slot may be moved under the boss bar). Designer bars stay put. */
	bool bEnemyBarCodeBuilt = false;
	void UpdateCallBar();
	void UpdateArrestBar(float DeltaTime);
	void UpdateCountdown();
	void UpdateBossBar(float DeltaTime);
	void SetEnemyBarShift(float Shift);

	/** A3/A4: projects the destination + alerts and moves the pooled marker widgets (every UpdateInterval). */
	void UpdateScreenMarkers(float DeltaTime);
	class UHVScreenMarkerWidget* GetPooledMarker(int32 Index);
	const class UHVScreenMarkerStyleSet* GetMarkerStyles();

	/** Mission OnStepChanged: read the new step's BossTargetId. BP equivalent: Bind Event to On Step Changed. */
	UFUNCTION()
	void HandleStepChanged(FName NewStepId, const FText& Objective);

	UFUNCTION()
	void HandlePistolGiven();

	UFUNCTION()
	void HandleMeleeHit(AActor* Victim, float Damage);

	UFUNCTION()
	void HandleHitReceived(AActor* Attacker);

	UFUNCTION()
	void HandleWeaponStateChanged(FName WeaponId);

	UFUNCTION()
	void HandleAimChanged(bool bAiming);

	UFUNCTION()
	void HandleReportFiled(const FHVSuspectProfile& Profile);

	UFUNCTION()
	void HandleWitnessSilenced(UHVWitnessComponent* Witness);

	void SetEnemyTarget(AActor* Target);

	/** The equipped gun hit something (bound in RefreshWeaponUI). Shows the X when it was an enemy character. */
	UFUNCTION()
	void HandleWeaponHit(const FHitResult& Hit, bool bHeadshot, bool bAllowImpactFX);

	void EnsureHitMarker();
	void ShowHitMarker(bool bKill, bool bHeadshot);
	void SetHitMarkerColor(const FLinearColor& Color);

	TWeakObjectPtr<class AHVWeaponBase> BoundGun;
	float HitMarkerTimeLeft = 0.f;
	bool bLastOverEnemy = false;

	TWeakObjectPtr<AActor> EnemyTarget;
	float EnemyBarTimeLeft = 0.f;

	TWeakObjectPtr<AHVPlayerCharacter> BoundPlayer;
	float PollTimer = 0.f;
	float ToastTimeLeft = 0.f;

	// Last values sent to the On... events (they fire on change only).
	float LastHealth = -1.f;
	int32 LastMoney = MIN_int32;
	int32 LastAimDotMode = -1; // last UHVPlayerSettings::AimDotMode seen, so a setting change redraws the dot
	FString LastObjective;
	FString LastPrompt;
	bool bLastPromptVisible = false;
	bool bEnemyShown = false;
	bool bCallShown = false;
	bool bArrestShown = false;
	float ArrestShown = 0.f; // smoothed bar value (cops update at ~10 Hz)

	// A1 countdown (the plate is the C++ layout's dark background; a Designer layout brings its own)
	UPROPERTY(Transient)
	TObjectPtr<class UBorder> CountdownPlate = nullptr;
	FString LastCountdown;
	bool bCountdownShown = false;

	// A2 boss bar
	FName BossTargetId;
	FText BossNameOverride;
	TWeakObjectPtr<AActor> BossTarget;
	float BossRetryLeft = 0.f;
	float LastBossFraction = -1.f;
	bool bBossShown = false;
	float EnemyBarShift = 0.f;

	// A3/A4 screen markers
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UHVScreenMarkerWidget>> MarkerPool;
	TArray<bool> MarkerPoolShown;
	UPROPERTY(Transient)
	TObjectPtr<class UHVScreenMarkerStyleSet> MarkerStyles = nullptr;
	bool bMarkerStylesLooked = false;
	TWeakObjectPtr<class AHVMissionMarker> MissionMarker;
	float MissionMarkerSearchLeft = 0.f;
	float MarkerUpdateLeft = 0.f;
};
