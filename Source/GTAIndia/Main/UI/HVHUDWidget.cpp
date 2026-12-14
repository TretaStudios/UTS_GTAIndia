#include "UI/HVHUDWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHealthComponent.h"
#include "Core/HVPlayerSettings.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Player/HVAimAssistComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Core/HVCharacterBase.h"
#include "Core/HVMissionSubsystem.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/HVGameMode.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "EngineUtils.h"
#include "Phase1/HVMarkerLookup.h"
#include "Phase1/HVMissionMarker.h"
#include "UI/HVAlertMarkerSubsystem.h"
#include "UI/HVScreenMarkerTypes.h"
#include "UI/HVScreenMarkerWidget.h"
#include "Player/HVInteractionComponent.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "Police/HVPoliceTuning.h"
#include "Police/HVWitnessComponent.h"
#include "Styling/CoreStyle.h"
#include "UI/HVWantedWidget.h"

TSharedRef<SWidget> UHVHUDWidget::RebuildWidget()
{
	// No Designer layout: build the tree the first time Slate asks. BP equivalent: Construct nodes.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

UTextBlock* UHVHUDWidget::MakeText(int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(1.f, 1.f));
	Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	Block->SetJustification(ETextJustify::Center);
	return Block;
}

void UHVHUDWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRoot"));
	WidgetTree->RootWidget = Root;

	// Player health bar: top-left corner, green (user request 2026-11-27). Padding / size / colours are tunable.
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));
	HealthBar->SetFillColorAndOpacity(HealthBarColor);
	FProgressBarStyle BarStyle = HealthBar->GetWidgetStyle();
	BarStyle.BackgroundImage.TintColor = FSlateColor(HealthBarBackColor);
	HealthBar->SetWidgetStyle(BarStyle);
	HealthBar->SetPercent(1.f);
	UCanvasPanelSlot* BarSlot = Root->AddChildToCanvas(HealthBar);
	BarSlot->SetAnchors(FAnchors(0.f, 0.f));
	BarSlot->SetAlignment(FVector2D(0.f, 0.f));
	BarSlot->SetPosition(HealthBarPadding);
	BarSlot->SetSize(HealthBarSize);

	// Objective: top-centre.
	ObjectiveText = MakeText(FontSize, FLinearColor(1.f, 0.85f, 0.3f), true);
	UCanvasPanelSlot* ObjectiveSlot = Root->AddChildToCanvas(ObjectiveText);
	ObjectiveSlot->SetAnchors(FAnchors(0.5f, 0.f));
	ObjectiveSlot->SetAlignment(FVector2D(0.5f, 0.f));
	ObjectiveSlot->SetPosition(FVector2D(0.f, 16.f));
	ObjectiveSlot->SetAutoSize(true);

	BuildCountdown(Root); // A1
	BuildEnemyBar(Root);
	BuildBossBar(Root);   // A2

	// Money: top-right, left of the DEV button (which sits at 16..126 px from the right edge).
	MoneyText = MakeText(FontSize + 2, FLinearColor(0.5f, 1.f, 0.5f), true);
	UCanvasPanelSlot* MoneySlot = Root->AddChildToCanvas(MoneyText);
	MoneySlot->SetAnchors(FAnchors(1.f, 0.f));
	MoneySlot->SetAlignment(FVector2D(1.f, 0.f));
	MoneySlot->SetPosition(FVector2D(-140.f, 22.f));
	MoneySlot->SetAutoSize(true);

	// Wanted block (RDR2 style): top-right under the money.
	const TSubclassOf<UHVWantedWidget> WantedType = WantedWidgetClass ? WantedWidgetClass : TSubclassOf<UHVWantedWidget>(UHVWantedWidget::StaticClass());
	Wanted = WidgetTree->ConstructWidget<UHVWantedWidget>(WantedType, TEXT("Wanted"));
	if (Wanted)
	{
		UCanvasPanelSlot* WantedSlot = Root->AddChildToCanvas(Wanted);
		WantedSlot->SetAnchors(FAnchors(1.f, 0.f));
		WantedSlot->SetAlignment(FVector2D(1.f, 0.f));
		WantedSlot->SetPosition(WantedOffset);
		WantedSlot->SetAutoSize(true);
	}

	// Arrest label + bar: top-right under the wanted block. Hidden until a cop starts arresting you.
	ArrestText = MakeText(FontSize - 2, FLinearColor(1.f, 0.3f, 0.25f), true);
	ArrestText->SetJustification(ETextJustify::Right);
	UCanvasPanelSlot* ArrestTextSlot = Root->AddChildToCanvas(ArrestText);
	ArrestTextSlot->SetAnchors(FAnchors(1.f, 0.f));
	ArrestTextSlot->SetAlignment(FVector2D(1.f, 0.f));
	ArrestTextSlot->SetPosition(ArrestOffset);
	ArrestTextSlot->SetAutoSize(true);
	ArrestText->SetVisibility(ESlateVisibility::Collapsed);
	ArrestBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ArrestBar"));
	ArrestBar->SetFillColorAndOpacity(ArrestBarColor);
	FProgressBarStyle ArrestStyle = ArrestBar->GetWidgetStyle();
	ArrestStyle.BackgroundImage.TintColor = FSlateColor(HealthBarBackColor);
	ArrestBar->SetWidgetStyle(ArrestStyle);
	UCanvasPanelSlot* ArrestBarSlot = Root->AddChildToCanvas(ArrestBar);
	ArrestBarSlot->SetAnchors(FAnchors(1.f, 0.f));
	ArrestBarSlot->SetAlignment(FVector2D(1.f, 0.f));
	ArrestBarSlot->SetPosition(ArrestOffset + FVector2D(0.f, ArrestBarGap));
	ArrestBarSlot->SetSize(ArrestBarSize);
	ArrestBar->SetVisibility(ESlateVisibility::Collapsed);

	// Interact prompt: bottom-centre, above the subtitle box.
	PromptText = MakeText(FontSize, FLinearColor::White, true);
	UCanvasPanelSlot* PromptSlot = Root->AddChildToCanvas(PromptText);
	PromptSlot->SetAnchors(FAnchors(0.5f, 1.f));
	PromptSlot->SetAlignment(FVector2D(0.5f, 1.f));
	PromptSlot->SetPosition(FVector2D(0.f, -230.f));
	PromptSlot->SetAutoSize(true);
	PromptText->SetVisibility(ESlateVisibility::Collapsed);

	// White aim dot, screen centre. Built from a rounded-box brush (no texture asset). Hidden until a gun is equipped.
	AimDot = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("AimDot"));
	FSlateBrush DotBrush;
	DotBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	DotBrush.TintColor = FSlateColor(FLinearColor::White);
	DotBrush.ImageSize = FVector2D(AimDotSize, AimDotSize);
	DotBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	DotBrush.OutlineSettings.Color = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.85f)); // thin dark rim so it reads on bright walls
	DotBrush.OutlineSettings.Width = 1.f;
	AimDot->SetBrush(DotBrush);
	AimDot->SetColorAndOpacity(AimDotColor);
	UCanvasPanelSlot* DotSlot = Root->AddChildToCanvas(AimDot);
	DotSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	DotSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	DotSlot->SetPosition(FVector2D::ZeroVector);
	DotSlot->SetSize(FVector2D(AimDotSize, AimDotSize));
	AimDot->SetVisibility(ESlateVisibility::Collapsed);

	// Ammo block: top-right, under the WEAPON button (which sits at y 110..174). "12 / 60" and the fire mode below it.
	AmmoText = MakeText(FontSize + 6, FLinearColor::White, true);
	AmmoText->SetJustification(ETextJustify::Right);
	UCanvasPanelSlot* AmmoSlot = Root->AddChildToCanvas(AmmoText);
	AmmoSlot->SetAnchors(FAnchors(1.f, 0.f));
	AmmoSlot->SetAlignment(FVector2D(1.f, 0.f));
	AmmoSlot->SetPosition(FVector2D(-20.f, 186.f));
	AmmoSlot->SetAutoSize(true);
	AmmoText->SetVisibility(ESlateVisibility::Collapsed);

	FireModeText = MakeText(FontSize - 4, FLinearColor(1.f, 0.85f, 0.3f), true);
	FireModeText->SetJustification(ETextJustify::Right);
	UCanvasPanelSlot* ModeSlot = Root->AddChildToCanvas(FireModeText);
	ModeSlot->SetAnchors(FAnchors(1.f, 0.f));
	ModeSlot->SetAlignment(FVector2D(1.f, 0.f));
	ModeSlot->SetPosition(FVector2D(-20.f, 222.f));
	ModeSlot->SetAutoSize(true);
	FireModeText->SetVisibility(ESlateVisibility::Collapsed);

	// Toast: upper third.
	ToastText = MakeText(FontSize + 6, FLinearColor::White, true);
	UCanvasPanelSlot* ToastSlot = Root->AddChildToCanvas(ToastText);
	ToastSlot->SetAnchors(FAnchors(0.5f, 0.3f));
	ToastSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ToastSlot->SetAutoSize(true);
	ToastText->SetVisibility(ESlateVisibility::Collapsed);

	// Witness call bar: moved over his head every frame while he is on the phone.
	CallBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("CallBar"));
	CallBar->SetFillColorAndOpacity(CallBarColor);
	UCanvasPanelSlot* CallSlot = Root->AddChildToCanvas(CallBar);
	CallSlot->SetAnchors(FAnchors(0.f, 0.f));
	CallSlot->SetAlignment(FVector2D(0.5f, 1.f));
	CallSlot->SetSize(CallBarSize);
	CallBar->SetVisibility(ESlateVisibility::Collapsed);
}

// ------------------------------------------------------------------ shared block builders

namespace
{
	/** Top-centre canvas slot. BP equivalent: Add Child To Canvas + Set Anchors / Alignment / Position. */
	UCanvasPanelSlot* AddTopCentre(UCanvasPanel* Root, UWidget* Widget, float Y)
	{
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
		CanvasSlot->SetAnchors(FAnchors(0.5f, 0.f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 0.f));
		CanvasSlot->SetPosition(FVector2D(0.f, Y));
		return CanvasSlot;
	}
}

void UHVHUDWidget::BuildCountdown(UCanvasPanel* Root)
{
	// A1: next-mission countdown in the objective slot (the objective hides while it shows). A dark plate (Border) behind
	// the text makes it read as a bar. BP equivalent: a Border with a Text child, Visibility bound to the wait time.
	CountdownPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CountdownPlate->SetBrushColor(CountdownBackColor);
	CountdownPlate->SetPadding(FMargin(16.f, 4.f));
	CountdownText = MakeText(FontSize, CountdownColor, true);
	CountdownPlate->SetContent(CountdownText);
	AddTopCentre(Root, CountdownPlate, 12.f)->SetAutoSize(true);
	CountdownPlate->SetVisibility(ESlateVisibility::Collapsed);
}

void UHVHUDWidget::BuildEnemyBar(UCanvasPanel* Root)
{
	// Name + bar for whoever you last hit / who hit you (shop goons, cops, Gupta when he isn't the step's boss).
	EnemyNameText = MakeText(FontSize - 4, EnemyNameColor, true);
	AddTopCentre(Root, EnemyNameText, EnemyBarTop)->SetAutoSize(true);
	EnemyBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	EnemyBar->SetFillColorAndOpacity(EnemyBarColor);
	FProgressBarStyle Style = EnemyBar->GetWidgetStyle();
	Style.BackgroundImage.TintColor = FSlateColor(HealthBarBackColor);
	EnemyBar->SetWidgetStyle(Style);
	AddTopCentre(Root, EnemyBar, EnemyBarTop + EnemyBarGap)->SetSize(EnemyBarSize);
	EnemyNameText->SetVisibility(ESlateVisibility::Collapsed);
	EnemyBar->SetVisibility(ESlateVisibility::Collapsed);
	bEnemyBarCodeBuilt = true;
}

void UHVHUDWidget::BuildBossBar(UCanvasPanel* Root)
{
	// A2: wide top-centre bar for the step's BossTargetId (Gupta, Bhai). Hidden until a step names one.
	BossNameText = MakeText(FontSize - 2, BossNameColor, true);
	AddTopCentre(Root, BossNameText, BossBarTop)->SetAutoSize(true);
	BossBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	FProgressBarStyle Style = BossBar->GetWidgetStyle();
	Style.BackgroundImage.TintColor = FSlateColor(HealthBarBackColor);
	BossBar->SetWidgetStyle(Style);
	AddTopCentre(Root, BossBar, BossBarTop + BossBarGap)->SetSize(BossBarSize);
	BossNameText->SetVisibility(ESlateVisibility::Collapsed);
	BossBar->SetVisibility(ESlateVisibility::Collapsed);
}

void UHVHUDWidget::AddMissingWidgets()
{
	// A Designer layout (WBP_HVHUD) may lack some slots. Fill each missing block with the code-built one so the countdown,
	// boss bar and enemy bar always work. A block is rebuilt whole when either half is missing (a lone half is hidden).
	if (!bAddMissingWidgets || !WidgetTree)
	{
		return;
	}
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	const bool bNeedCountdown = !CountdownText;
	const bool bNeedEnemy = !EnemyNameText || !EnemyBar;
	const bool bNeedBoss = !BossNameText || !BossBar;
	if (!bNeedCountdown && !bNeedEnemy && !bNeedBoss)
	{
		return;
	}
	if (!Root)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVHUDWidget: Designer root is not a Canvas Panel; can't add missing countdown/boss/enemy widgets. Add them in the WBP."));
		return;
	}
	// Hide a lone Designer half so it doesn't sit there empty next to the code-built pair.
	auto Retire = [](UWidget* W) { if (W) { W->SetVisibility(ESlateVisibility::Collapsed); } };
	if (bNeedCountdown)
	{
		BuildCountdown(Root);
		UE_LOG(LogTemp, Log, TEXT("HVHUDWidget: added code-built CountdownText (missing in the Designer layout)."));
	}
	if (bNeedEnemy)
	{
		Retire(EnemyNameText);
		Retire(EnemyBar);
		BuildEnemyBar(Root);
		UE_LOG(LogTemp, Log, TEXT("HVHUDWidget: added code-built EnemyNameText/EnemyBar (missing in the Designer layout)."));
	}
	if (bNeedBoss)
	{
		Retire(BossNameText);
		Retire(BossBar);
		BuildBossBar(Root);
		UE_LOG(LogTemp, Log, TEXT("HVHUDWidget: added code-built BossNameText/BossBar (missing in the Designer layout)."));
	}
}

void UHVHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible); // never eats touches
	AddMissingWidgets(); // before the step bind below, so the boss bar exists on the first update
	//EnsureHitMarker();
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->OnReportFiled.AddUniqueDynamic(this, &UHVHUDWidget::HandleReportFiled);
		Police->OnWitnessSilenced.AddUniqueDynamic(this, &UHVHUDWidget::HandleWitnessSilenced);
	}
	if (UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr)
	{
		Mission->OnStepChanged.AddUniqueDynamic(this, &UHVHUDWidget::HandleStepChanged);
		HandleStepChanged(Mission->GetCurrentStepId(), FText::GetEmpty()); // the mission may already be running
	}
	// Dev menu rows (A3/A4): screen markers on/off. BP equivalent: none (C++ dev menu registry).
	if (UHVDevMenuSubsystem* Dev = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr)
	{
		TWeakObjectPtr<UHVHUDWidget> WeakThis(this);
		Dev->AddToggle(this, TEXT("Mission"), TEXT("Markers"), TEXT("Screen destination marker"),
			[WeakThis]() { return WeakThis.IsValid() && WeakThis->bShowDestinationMarker; },
			[WeakThis]() { if (WeakThis.IsValid()) { WeakThis->bShowDestinationMarker = !WeakThis->bShowDestinationMarker; } });
		Dev->AddToggle(this, TEXT("Mission"), TEXT("Markers"), TEXT("Alert markers"),
			[WeakThis]() { return WeakThis.IsValid() && WeakThis->bShowAlertMarkers; },
			[WeakThis]() { if (WeakThis.IsValid()) { WeakThis->bShowAlertMarkers = !WeakThis->bShowAlertMarkers; } });
		Dev->AddInfo(this, TEXT("Mission"), TEXT("Markers"), TEXT("Markers drawn"),
			[WeakThis]() { return WeakThis.IsValid() ? FString::FromInt(WeakThis->MarkerPoolShown.FilterByPredicate([](bool b) { return b; }).Num()) : FString(); });
	}
}

void UHVHUDWidget::NativeDestruct()
{
	if (AHVWeaponBase* Gun = BoundGun.Get())
	{
		Gun->OnHitDelegate.RemoveAll(this);
	}
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->OnReportFiled.RemoveAll(this);
		Police->OnWitnessSilenced.RemoveAll(this);
	}
	if (UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr)
	{
		Mission->OnStepChanged.RemoveAll(this);
	}
	if (UHVDevMenuSubsystem* Dev = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr)
	{
		Dev->RemoveEntriesFor(this);
	}
	Super::NativeDestruct();
}

// ------------------------------------------------------------------ hit marker

void UHVHUDWidget::EnsureHitMarker()
{
	// A Designer layout may bring its own "HitMarker". Otherwise add a code-built X to the root canvas (the same idea as the
	// Wanted / ArrestBar fallbacks). BP equivalent: Construct Widget x4 (Image) inside a Canvas Panel, rotated +-45 degrees.
	UCanvasPanel* Root = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (HitMarker || !Root)
	{
		if (HitMarker)
		{
			HitMarker->SetRenderOpacity(0.f);
			HitMarker->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		return;
	}

	UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HitMarker"));
	const float Dist = (HitMarkerGap + HitMarkerSize * 0.5f) * 0.70710678f; // distance of each bar's centre along its diagonal, per axis
	for (int32 i = 0; i < 4; ++i)
	{
		const float DirX = (i & 1) ? 1.f : -1.f;
		const float DirY = (i & 2) ? 1.f : -1.f;
		UImage* Bar = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		Brush.ImageSize = FVector2D(HitMarkerSize, HitMarkerThickness);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.OutlineSettings.Color = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.85f)); // dark rim so white reads on bright walls
		Brush.OutlineSettings.Width = 1.f;
		Bar->SetBrush(Brush);
		Bar->SetColorAndOpacity(HitMarkerHitColor);
		UCanvasPanelSlot* BarSlot = Panel->AddChildToCanvas(Bar);
		BarSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		BarSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		BarSlot->SetPosition(FVector2D(DirX * Dist, DirY * Dist));
		BarSlot->SetSize(FVector2D(HitMarkerSize, HitMarkerThickness));
		Bar->SetRenderTransformAngle(DirX * DirY > 0.f ? 45.f : -45.f); // long axis along the diagonal
	}
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetPosition(FVector2D::ZeroVector);
	PanelSlot->SetSize(FVector2D::ZeroVector);
	Panel->SetVisibility(ESlateVisibility::HitTestInvisible);
	Panel->SetRenderOpacity(0.f);
	HitMarker = Panel;
}

void UHVHUDWidget::SetHitMarkerColor(const FLinearColor& Color)
{
	// Tint every Image inside the marker (works for the code-built X and for a Designer panel of images).
	if (UImage* Single = Cast<UImage>(HitMarker))
	{
		Single->SetColorAndOpacity(Color);
	}
	else if (const UPanelWidget* Panel = Cast<UPanelWidget>(HitMarker))
	{
		for (UWidget* Child : Panel->GetAllChildren())
		{
			if (UImage* Img = Cast<UImage>(Child))
			{
				Img->SetColorAndOpacity(Color);
			}
		}
	}
}

void UHVHUDWidget::ShowHitMarker(bool bKill, bool bHeadshot)
{
	if (!bShowHitMarker || !HitMarker)
	{
		return;
	}
	SetHitMarkerColor(bKill ? HitMarkerKillColor : HitMarkerHitColor);
	HitMarker->SetRenderScale(FVector2D(bHeadshot ? HeadshotScale : 1.f));
	HitMarker->SetRenderOpacity(1.f);
	HitMarkerTimeLeft = HitMarkerTime;
}

void UHVHUDWidget::HandleWeaponHit(const FHitResult& Hit, bool bHeadshot, bool bAllowImpactFX)
{
	// Only a hit on a character who is an enemy of the player counts: walls, allies and civilians show nothing.
	const AHVPlayerCharacter* Player = BoundPlayer.Get();
	const AHVCharacterBase* Victim = Cast<AHVCharacterBase>(Hit.GetActor());
	if (!Player || !UHVAimAssistComponent::IsEnemyOf(Player, Victim))
	{
		return;
	}
	// The damage was applied before this event, so a dead / downed victim means this shot killed him.
	ShowHitMarker(Victim->IsDead() || Victim->IsDowned(), bHeadshot);
}

// ------------------------------------------------------------------ getters

float UHVHUDWidget::GetHealthFraction() const
{
	const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwningPlayerPawn());
	return Player && Player->HealthComponent ? Player->HealthComponent->GetHealthFraction() : 0.f;
}

int32 UHVHUDWidget::GetMoney() const
{
	const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwningPlayerPawn());
	return Player ? Player->GetMoney() : 0;
}

FText UHVHUDWidget::GetObjective() const
{
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	return Mission ? Mission->GetObjectiveText() : FText::GetEmpty();
}

// ------------------------------------------------------------------ default event implementations

void UHVHUDWidget::OnHealthChanged_Implementation(float Fraction)
{
	if (HealthBar)
	{
		HealthBar->SetPercent(Fraction);
	}
}

void UHVHUDWidget::OnObjectiveChanged_Implementation(const FText& Objective)
{
	if (ObjectiveText)
	{
		ObjectiveText->SetText(Objective);
	}
}

void UHVHUDWidget::OnMoneyChanged_Implementation(int32 Money)
{
	if (MoneyText)
	{
		MoneyText->SetText(FText::FromString(MoneyPrefix + FString::FromInt(Money)));
	}
}

void UHVHUDWidget::OnPromptChanged_Implementation(const FText& Prompt, bool bVisible)
{
	if (PromptText)
	{
		PromptText->SetText(Prompt);
		PromptText->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UHVHUDWidget::OnToast_Implementation(const FText& Text, float Seconds)
{
	if (ToastText)
	{
		ToastText->SetText(Text);
		ToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UHVHUDWidget::OnEnemyChanged_Implementation(const FText& Name, float Fraction, bool bVisible)
{
	const ESlateVisibility Vis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (EnemyNameText)
	{
		EnemyNameText->SetText(Name);
		EnemyNameText->SetVisibility(Vis);
	}
	if (EnemyBar)
	{
		EnemyBar->SetPercent(Fraction);
		EnemyBar->SetVisibility(Vis);
	}
}

void UHVHUDWidget::OnCallProgress_Implementation(float Progress, FVector2D WidgetPosition, bool bVisible)
{
	if (!CallBar)
	{
		return;
	}
	CallBar->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bVisible)
	{
		return;
	}
	CallBar->SetPercent(Progress);
	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(CallBar->Slot))
	{
		CanvasSlot->SetPosition(WidgetPosition);
	}
}

void UHVHUDWidget::OnArrestProgress_Implementation(float Fraction, bool bVisible, bool bArrested)
{
	const ESlateVisibility Vis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	// Blink near full: render opacity pulses. BP equivalent: Set Render Opacity from a Sin of Game Time.
	float Opacity = 1.f;
	if (bVisible && !bArrested && Fraction >= ArrestBlinkFrom && ArrestBlinkRate > 0.f && GetWorld())
	{
		const float Wave = FMath::Sin(GetWorld()->GetRealTimeSeconds() * ArrestBlinkRate * 2.f * PI);
		Opacity = Wave > 0.f ? 1.f : 0.35f;
	}
	if (ArrestBar)
	{
		ArrestBar->SetVisibility(Vis);
		ArrestBar->SetPercent(Fraction);
		ArrestBar->SetRenderOpacity(Opacity);
	}
	if (ArrestText)
	{
		ArrestText->SetVisibility(Vis);
		ArrestText->SetRenderOpacity(Opacity);
		const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
		if (bVisible && Police && Police->GetTuning())
		{
			ArrestText->SetText(bArrested ? Police->GetTuning()->ArrestedLabel : Police->GetTuning()->ArrestLabel);
		}
	}
}

void UHVHUDWidget::OnNextMissionCountdown_Implementation(const FText& Text, bool bVisible)
{
	const ESlateVisibility Vis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (CountdownText)
	{
		CountdownText->SetText(Text);
		CountdownText->SetVisibility(Vis);
	}
	if (CountdownPlate)
	{
		CountdownPlate->SetVisibility(Vis);
	}
	// Same slot as the objective: hide it while the countdown shows (free play has no objective anyway).
	if (ObjectiveText)
	{
		ObjectiveText->SetVisibility(bVisible ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UHVHUDWidget::OnBossChanged_Implementation(const FText& Name, float Fraction, bool bAlly, bool bVisible)
{
	const ESlateVisibility Vis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (BossNameText)
	{
		BossNameText->SetText(Name);
		BossNameText->SetVisibility(Vis);
	}
	if (BossBar)
	{
		BossBar->SetPercent(Fraction);
		BossBar->SetFillColorAndOpacity(bAlly ? BossAllyColor : BossEnemyColor);
		BossBar->SetVisibility(Vis);
	}
}

// ------------------------------------------------------------------ boss bar (A2)

void UHVHUDWidget::HandleStepChanged(FName NewStepId, const FText& Objective)
{
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	const UHVMissionDataAsset* Data = Mission ? Mission->GetData() : nullptr;
	const FHVMissionStep* Step = Data ? Data->FindStep(NewStepId) : nullptr;
	BossTargetId = Step ? Step->BossTargetId : NAME_None;
	BossNameOverride = Step ? Step->BossNameOverride : FText::GetEmpty();
	BossTarget = nullptr;
	BossRetryLeft = 0.f; // resolve on the next poll
	LastBossFraction = -1.f;
}

void UHVHUDWidget::SetEnemyBarShift(float Shift)
{
	if (FMath::IsNearlyEqual(Shift, EnemyBarShift))
	{
		return;
	}
	EnemyBarShift = Shift;
	// Only the code-built bar is moved; a Designer layout places its own widgets. BP equivalent: Set Position (Canvas Slot).
	if (!bEnemyBarCodeBuilt)
	{
		return;
	}
	if (UCanvasPanelSlot* NameSlot = EnemyNameText ? Cast<UCanvasPanelSlot>(EnemyNameText->Slot) : nullptr)
	{
		NameSlot->SetPosition(FVector2D(0.f, EnemyBarTop + Shift));
	}
	if (UCanvasPanelSlot* BarSlot = EnemyBar ? Cast<UCanvasPanelSlot>(EnemyBar->Slot) : nullptr)
	{
		BarSlot->SetPosition(FVector2D(0.f, EnemyBarTop + EnemyBarGap + Shift));
	}
}

void UHVHUDWidget::UpdateBossBar(float DeltaTime)
{
	// Resolve the actor (a world scan) on the step change and then once per BossRetryInterval until found.
	if (!BossTargetId.IsNone() && !BossTarget.IsValid())
	{
		BossRetryLeft -= DeltaTime;
		if (BossRetryLeft <= 0.f)
		{
			BossRetryLeft = BossRetryInterval;
			BossTarget = UHVMarkerLookup::FindMarkerActor(this, BossTargetId, true);
		}
	}
	const AActor* Target = BossTargetId.IsNone() ? nullptr : BossTarget.Get();
	const UHVHealthComponent* Health = Target ? Target->FindComponentByClass<UHVHealthComponent>() : nullptr;
	const bool bShow = Health && !Health->IsDead() && !Health->IsDowned();
	const float Fraction = bShow ? Health->GetHealthFraction() : 0.f;
	if (bShow != bBossShown || (bShow && !FMath::IsNearlyEqual(Fraction, LastBossFraction)))
	{
		bBossShown = bShow;
		LastBossFraction = Fraction;
		const AHVCharacterBase* Char = Cast<AHVCharacterBase>(Target);
		const FText Name = !BossNameOverride.IsEmpty() ? BossNameOverride : (Char ? Char->DisplayName : FText::GetEmpty());
		const bool bAlly = Char && Char->Team == EHVTeam::Gang; // the player's side (Bhai, allies) = green
		OnBossChanged(Name, Fraction, bAlly, bShow);
		SetEnemyBarShift(bShow ? EnemyBarShiftUnderBoss : 0.f);
	}
}

// ------------------------------------------------------------------ screen markers (A3 / A4)

namespace
{
	/** One marker to draw this update. */
	struct FHVMarkerRequest
	{
		FVector World = FVector::ZeroVector; // target location + style offset
		FName StyleId;
		const FHVScreenMarkerStyle* Style = nullptr;
		float Distance = 0.f;
	};

	/**
	 * World point -> HUD position (DPI-scaled widget units). Off screen / behind the camera: clamped to the screen edge
	 * (when bClamp) with the arrow angle toward the target. False = hide.
	 * BP equivalent: "Project World Location to Widget Position" + clamp maths.
	 */
	bool ProjectMarker(APlayerController* PC, const FVector& World, const FVector2D& ViewPx, float ViewScale, float Margin,
		bool bClamp, FVector2D& OutPos, bool& bOutEdge, float& OutAngle)
	{
		bOutEdge = false;
		OutAngle = 0.f;
		if (!PC || !PC->PlayerCameraManager || ViewScale <= 0.f)
		{
			return false;
		}
		const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
		const FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
		const FVector Local = CamRot.UnrotateVector(World - CamLoc); // X forward, Y right, Z up
		FVector2D Px;
		const bool bProjected = Local.X > 1.f && PC->ProjectWorldLocationToScreen(World, Px, false);
		const FVector2D Size = ViewPx / ViewScale;
		if (bProjected)
		{
			const FVector2D Pos = Px / ViewScale;
			if (Pos.X >= Margin && Pos.Y >= Margin && Pos.X <= Size.X - Margin && Pos.Y <= Size.Y - Margin)
			{
				OutPos = Pos;
				return true; // on screen
			}
		}
		if (!bClamp)
		{
			return false;
		}
		// Direction on screen from the centre (behind the camera still gives the right side: left/right and up/down).
		FVector2D Dir(Local.Y, -Local.Z);
		if (Dir.IsNearlyZero())
		{
			Dir = FVector2D(0.f, 1.f); // straight behind: point down
		}
		Dir.Normalize();
		const FVector2D Centre = Size * 0.5f;
		const FVector2D Half(FMath::Max(1.f, Centre.X - Margin), FMath::Max(1.f, Centre.Y - Margin));
		const float T = FMath::Min(FMath::Abs(Dir.X) > KINDA_SMALL_NUMBER ? Half.X / FMath::Abs(Dir.X) : BIG_NUMBER,
			FMath::Abs(Dir.Y) > KINDA_SMALL_NUMBER ? Half.Y / FMath::Abs(Dir.Y) : BIG_NUMBER);
		OutPos = Centre + Dir * T;
		bOutEdge = true;
		OutAngle = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		return true;
	}
}

const UHVScreenMarkerStyleSet* UHVHUDWidget::GetMarkerStyles()
{
	if (!bMarkerStylesLooked && GetWorld())
	{
		bMarkerStylesLooked = true;
		if (const AHVGameMode* GM = GetWorld()->GetAuthGameMode<AHVGameMode>())
		{
			MarkerStyles = GM->MarkerStyles;
		}
	}
	return MarkerStyles;
}

UHVScreenMarkerWidget* UHVHUDWidget::GetPooledMarker(int32 Index)
{
	// The pool grows to the most markers ever shown at once (1 + MaxVisibleAlerts) and is reused after that.
	UCanvasPanel* Root = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	while (MarkerPool.Num() <= Index && Root)
	{
		UHVScreenMarkerWidget* Marker = CreateWidget<UHVScreenMarkerWidget>(this, UHVScreenMarkerWidget::StaticClass());
		if (!Marker)
		{
			return nullptr;
		}
		UCanvasPanelSlot* MarkerSlot = Root->AddChildToCanvas(Marker);
		MarkerSlot->SetAnchors(FAnchors(0.f, 0.f));
		MarkerSlot->SetAlignment(FVector2D::ZeroVector);
		MarkerSlot->SetPosition(FVector2D::ZeroVector); // moved with SetRenderTranslation only (no layout pass)
		MarkerSlot->SetSize(FVector2D::ZeroVector);
		Marker->SetVisibility(ESlateVisibility::Collapsed);
		MarkerPool.Add(Marker);
		MarkerPoolShown.Add(false);
	}
	return MarkerPool.IsValidIndex(Index) ? MarkerPool[Index].Get() : nullptr;
}

void UHVHUDWidget::UpdateScreenMarkers(float DeltaTime)
{
	const UHVScreenMarkerStyleSet* Styles = GetMarkerStyles();
	MarkerUpdateLeft -= DeltaTime;
	if (MarkerUpdateLeft > 0.f)
	{
		return; // 20-30 Hz is enough for markers (UpdateInterval)
	}
	MarkerUpdateLeft = Styles ? Styles->UpdateInterval : 0.04f;

	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = GetOwningPlayerPawn();
	static const FHVScreenMarkerStyle DefaultStyle; // placeholder look when DA_ScreenMarkers is not set
	TArray<FHVMarkerRequest, TInlineAllocator<8>> Requests;

	// A3: the mission destination (from the one AHVMissionMarker in the level; looked up once a second until found).
	if (bShowDestinationMarker && World && Pawn)
	{
		if (!MissionMarker.IsValid())
		{
			MissionMarkerSearchLeft -= MarkerUpdateLeft; // = the time until this runs again
			if (MissionMarkerSearchLeft <= 0.f)
			{
				MissionMarkerSearchLeft = 1.f;
				for (TActorIterator<AHVMissionMarker> It(World); It; ++It)
				{
					MissionMarker = *It;
					break;
				}
			}
		}
		FVector Dest;
		if (MissionMarker.IsValid() && MissionMarker->GetCurrentTarget(Dest))
		{
			FHVMarkerRequest& R = Requests.AddDefaulted_GetRef();
			R.StyleId = Styles ? Styles->DestinationStyleId : FName(TEXT("Destination"));
			R.Style = Styles ? Styles->FindStyle(R.StyleId) : nullptr;
			R.Style = R.Style ? R.Style : &DefaultStyle;
			R.World = Dest + R.Style->WorldOffset;
		}
	}

	// A4: alerts (nearest first, at most MaxVisibleAlerts).
	if (bShowAlertMarkers && World && Pawn)
	{
		if (UHVAlertMarkerSubsystem* Alerts = World->GetSubsystem<UHVAlertMarkerSubsystem>())
		{
			TArray<FHVMarkerRequest, TInlineAllocator<16>> AlertRequests;
			for (const FHVAlertEntry& Entry : Alerts->GetAlerts())
			{
				const AActor* Target = Entry.Target.Get();
				if (!Target)
				{
					continue;
				}
				FHVMarkerRequest R;
				R.StyleId = Entry.StyleId;
				R.Style = Styles ? Styles->FindStyle(Entry.StyleId) : nullptr;
				R.Style = R.Style ? R.Style : &DefaultStyle;
				R.World = Target->GetActorLocation() + R.Style->WorldOffset;
				R.Distance = FVector::Dist(Pawn->GetActorLocation(), R.World);
				AlertRequests.Add(R);
			}
			AlertRequests.Sort([](const FHVMarkerRequest& A, const FHVMarkerRequest& B) { return A.Distance < B.Distance; });
			const int32 MaxAlerts = Styles ? Styles->MaxVisibleAlerts : 6;
			for (int32 i = 0; i < AlertRequests.Num() && i < MaxAlerts; ++i)
			{
				Requests.Add(AlertRequests[i]);
			}
		}
	}

	// Draw: fill pool slots in order, hide the rest. Every change here is a render transform / opacity (paint only).
	const FVector2D ViewPx = UWidgetLayoutLibrary::GetViewportSize(this);
	const float ViewScale = UWidgetLayoutLibrary::GetViewportScale(this);
	const float Margin = Styles ? Styles->EdgeMargin : 48.f;
	const float Time = World ? World->GetRealTimeSeconds() : 0.f;
	int32 Used = 0;
	for (const FHVMarkerRequest& R : Requests)
	{
		const FHVScreenMarkerStyle& S = *R.Style;
		const float Dist = Pawn ? FVector::Dist(Pawn->GetActorLocation(), R.World) : 0.f;
		if (S.MaxDistance > 0.f && Dist > S.MaxDistance)
		{
			continue;
		}
		// Fade near: full at FadeNear, gone at half of it.
		float Alpha = 1.f;
		if (S.FadeNear > 0.f)
		{
			Alpha = FMath::Clamp((Dist - S.FadeNear * 0.5f) / (S.FadeNear * 0.5f), 0.f, 1.f);
		}
		FVector2D Pos;
		bool bEdge = false;
		float Angle = 0.f;
		if (Alpha <= 0.f || !ProjectMarker(PC, R.World, ViewPx, ViewScale, Margin, S.bClampToEdge, Pos, bEdge, Angle))
		{
			continue;
		}
		UHVScreenMarkerWidget* Marker = GetPooledMarker(Used);
		if (!Marker)
		{
			break;
		}
		Marker->ApplyStyle(R.StyleId, S);
		Marker->SetDistanceMeters(FMath::RoundToInt(Dist / 100.f));
		Marker->SetEdge(bEdge, Angle);
		Marker->SetIconScale(S.Pulse > 0.f ? 1.f + S.PulseScale * 0.5f * (1.f + FMath::Sin(Time * S.Pulse * 2.f * PI)) : 1.f);
		Marker->SetRenderTranslation(Pos); // BP equivalent: Set Render Translation
		Marker->SetRenderOpacity(Alpha);
		if (!MarkerPoolShown[Used])
		{
			MarkerPoolShown[Used] = true;
			Marker->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		++Used;
	}
	for (int32 i = Used; i < MarkerPool.Num(); ++i)
	{
		if (MarkerPoolShown[i])
		{
			MarkerPoolShown[i] = false;
			MarkerPool[i]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

// ------------------------------------------------------------------ events in

void UHVHUDWidget::ShowToast(const FText& Text, float Seconds)
{
	ToastTimeLeft = Seconds;
	OnToast(Text, Seconds);
}

void UHVHUDWidget::SetEnemyTarget(AActor* Target)
{
	EnemyTarget = Target;
	EnemyBarTimeLeft = EnemyBarSeconds;
}

void UHVHUDWidget::HandleMeleeHit(AActor* Victim, float Damage)
{
	SetEnemyTarget(Victim);
}

void UHVHUDWidget::HandleHitReceived(AActor* Attacker)
{
	SetEnemyTarget(Attacker);
}

void UHVHUDWidget::HandlePistolGiven()
{
	ShowToast(PistolToastText, 3.f);
}

void UHVHUDWidget::HandleWeaponStateChanged(FName WeaponId)
{
	RefreshWeaponUI();
}

void UHVHUDWidget::HandleAimChanged(bool bAiming)
{
	RefreshWeaponUI(); // dot on / off
}

void UHVHUDWidget::HandleReportFiled(const FHVSuspectProfile& Profile)
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	// Only for news: a witness's call to calm police. Not for a cop who heard or saw it, not when they already know.
	if (Police && !Police->IsRestoring() && Police->ShouldAnnounceReport())
	{
		ShowToast(Police->GetTuning()->ReportToast, 3.f);
	}
}

void UHVHUDWidget::HandleWitnessSilenced(UHVWitnessComponent* Witness)
{
	if (const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		ShowToast(Police->GetTuning()->SilencedToast, 2.5f);
	}
}

void UHVHUDWidget::RefreshWeaponUI()
{
	const AHVPlayerCharacter* Player = BoundPlayer.Get();
	AHVWeaponBase* Gun = (Player && Player->InventoryComponent) ? Player->InventoryComponent->GetEquippedWeapon() : nullptr;
	const bool bGun = Gun != nullptr && !Gun->IsActorBeingDestroyed();

	// Follow the equipped gun's hit event for the hit marker (rebinds when the weapon changes). BP equivalent: Bind Event to On Hit.
	if (AHVWeaponBase* Old = BoundGun.Get(); Old != (bGun ? Gun : nullptr))
	{
		if (Old)
		{
			Old->OnHitDelegate.RemoveAll(this);
		}
		BoundGun = bGun ? Gun : nullptr;
		if (bGun)
		{
			Gun->OnHitDelegate.AddUniqueDynamic(this, &UHVHUDWidget::HandleWeaponHit);
		}
	}

	// The white dot: the WEAPON data says if it has one (CrosshairType), the PLAYER setting says when (always / only aiming).
	// Fists have no weapon actor, so bGun is false. BP equivalent: "Set Visibility" from a Branch.
	const UHVGunDataAsset* GunData = bGun ? Gun->GetGunData() : nullptr;
	const bool bWeaponHasDot = GunData && GunData->CrosshairType == EHVCrosshairType::Dot;
	const bool bModeOk = UHVPlayerSettings::Get()->GetEffectiveAimDotMode() == EHVAimDotMode::WhileGunHeld || (Player && Player->IsAimHeld());
	const bool bDot = bShowAimDot && bWeaponHasDot && bModeOk;
	if (AimDot)
	{
		AimDot->SetVisibility(bDot ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	const ESlateVisibility AmmoVis = bGun ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (AmmoText) { AmmoText->SetVisibility(AmmoVis); }
	if (FireModeText) { FireModeText->SetVisibility(AmmoVis); }
	if (!bGun)
	{
		return;
	}

	const FHVWeaponState& S = Gun->GetState();
	if (AmmoText)
	{
		AmmoText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), S.AmmoInMag, S.AmmoReserve)));
		AmmoText->SetColorAndOpacity(FSlateColor(S.AmmoInMag <= 0 ? FLinearColor(1.f, 0.3f, 0.25f) : FLinearColor::White));
	}
	FString Mode = UEnum::GetDisplayValueAsText(S.FireMode).ToString().ToUpper();
	if (Gun->IsReloading())
	{
		Mode = TEXT("RELOADING");
	}
	else if (S.AmmoInMag <= 0 && S.AmmoReserve <= 0)
	{
		Mode = TEXT("EMPTY");
	}
	if (FireModeText)
	{
		FireModeText->SetText(FText::FromString(Mode));
	}
}

// ------------------------------------------------------------------ tick

void UHVHUDWidget::UpdateCallBar()
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	APlayerController* PC = GetOwningPlayer();
	const UHVWitnessComponent* Caller = nullptr;
	if (Police)
	{
		for (const UHVWitnessComponent* W : Police->GetWitnesses())
		{
			if (W->GetState() == EHVWitnessState::Calling)
			{
				Caller = W;
				break;
			}
		}
	}
	FVector2D ScreenPos = FVector2D::ZeroVector;
	// World -> HUD coordinates (DPI-scaled). BP equivalent: "Project World Location to Widget Position".
	const bool bOnScreen = Caller && PC && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC,
		Caller->GetOwner()->GetActorLocation() + Caller->BarOffset, ScreenPos, false);
	const bool bShow = Caller && bOnScreen;
	if (bShow || bCallShown)
	{
		bCallShown = bShow;
		OnCallProgress(bShow ? Caller->GetCallProgress() : 0.f, ScreenPos, bShow);
	}
}

void UHVHUDWidget::UpdateArrestBar(float DeltaTime)
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	bool bArrested = false;
	const float Target = Police ? Police->GetArrestProgress(bArrested) : 0.f;
	// Cops update at ~10 Hz: ease toward their value so the bar moves smoothly. BP equivalent: FInterp To.
	ArrestShown = bArrested ? 1.f : FMath::FInterpTo(ArrestShown, Target, DeltaTime, 12.f);
	const bool bShow = bArrested || ArrestShown > 0.01f;
	if (bShow || bArrestShown)
	{
		bArrestShown = bShow;
		OnArrestProgress(bShow ? ArrestShown : 0.f, bShow, bArrested);
	}
}

void UHVHUDWidget::UpdateCountdown()
{
	// Polled with the other values (10 Hz). The text only changes once a second, so the event fires once a second.
	UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	const float Left = Mission ? Mission->GetNextMissionWaitLeft() : -1.f;
	const UHVMissionDataAsset* Data = Mission ? Mission->GetData() : nullptr;
	const bool bShow = Left >= 0.f && Data && !Data->NextMissionCountdownFormat.IsEmpty();
	FText Line;
	if (bShow)
	{
		const int32 Secs = FMath::CeilToInt(Left);
		FFormatNamedArguments Args; // BP equivalent: Format Text with {Title} / {Time} pins
		Args.Add(TEXT("Title"), Mission->GetNextMissionPreviewTitle());
		Args.Add(TEXT("Time"), FText::FromString(FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60)));
		Line = FText::Format(Data->NextMissionCountdownFormat, Args);
	}
	const FString LineString = Line.ToString();
	if (bShow != bCountdownShown || !LineString.Equals(LastCountdown))
	{
		bCountdownShown = bShow;
		LastCountdown = LineString;
		OnNextMissionCountdown(Line, bShow);
	}
}

void UHVHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (ToastTimeLeft > 0.f)
	{
		ToastTimeLeft -= InDeltaTime;
		if (ToastTimeLeft <= 0.f && ToastText)
		{
			ToastText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// Enemy bar: follows the last fighter we hit / who hit us, then hides after EnemyBarSeconds.
	if (EnemyBarTimeLeft > 0.f || bEnemyShown)
	{
		EnemyBarTimeLeft -= InDeltaTime;
		const UHVHealthComponent* EnemyHealth = EnemyTarget.IsValid() ? EnemyTarget->FindComponentByClass<UHVHealthComponent>() : nullptr;
		// A2: the boss bar already shows this actor -> the small bar stays hidden.
		const bool bSameAsBoss = bBossShown && EnemyTarget.Get() == BossTarget.Get();
		const bool bShow = EnemyHealth && EnemyBarTimeLeft > 0.f && !bSameAsBoss;
		const AHVCharacterBase* NPC = Cast<AHVCharacterBase>(EnemyTarget.Get());
		bEnemyShown = bShow;
		OnEnemyChanged(NPC ? NPC->DisplayName : FText::GetEmpty(), EnemyHealth ? EnemyHealth->GetHealthFraction() : 0.f, bShow);
	}

	// Hit marker fade (per frame, only while it shows).
	/*if (HitMarkerTimeLeft > 0.f && HitMarker)
	{
		HitMarkerTimeLeft -= InDeltaTime;
		HitMarker->SetRenderOpacity(FMath::Clamp(HitMarkerTimeLeft / FMath::Max(0.05f, HitMarkerTime), 0.f, 1.f));
	}*/

	UpdateCallBar(); // per frame: the bar follows his head smoothly
	UpdateScreenMarkers(InDeltaTime); // A3/A4: gated to DA_ScreenMarkers.UpdateInterval inside
	UpdateArrestBar(InDeltaTime);

	PollTimer -= InDeltaTime;
	if (PollTimer > 0.f)
	{
		return;
	}
	PollTimer = PollInterval;

	AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwningPlayerPawn());
	if (Player && BoundPlayer.Get() != Player)
	{
		BoundPlayer = Player; // (re)bind after a respawn
		Player->OnPistolGiven.AddUniqueDynamic(this, &UHVHUDWidget::HandlePistolGiven);
		Player->CombatComponent->OnMeleeHit.AddUniqueDynamic(this, &UHVHUDWidget::HandleMeleeHit);
		Player->CombatComponent->OnHitReceived.AddUniqueDynamic(this, &UHVHUDWidget::HandleHitReceived);
		Player->InventoryComponent->OnWeaponStateChanged.AddUniqueDynamic(this, &UHVHUDWidget::HandleWeaponStateChanged);
		Player->OnAimChanged.AddUniqueDynamic(this, &UHVHUDWidget::HandleAimChanged);
		RefreshWeaponUI(); // gun already in hand when we bound (respawn, level start)
	}

	// Dev menu / settings screen changed "when the dot shows": redraw within one poll. BP equivalent: poll a variable.
	const int32 DotMode = static_cast<int32>(UHVPlayerSettings::Get()->GetEffectiveAimDotMode());
	if (DotMode != LastAimDotMode)
	{
		LastAimDotMode = DotMode;
		RefreshWeaponUI();
	}

	// Red dot over an enemy (from the aim assist scan; works with the assist itself off). Only on change.
	const bool bOverEnemy = Player && Player->AimAssistComponent && Player->AimAssistComponent->IsCrosshairOverEnemy();
	if (bOverEnemy != bLastOverEnemy)
	{
		bLastOverEnemy = bOverEnemy;
		if (AimDot)
		{
			AimDot->SetColorAndOpacity(bOverEnemy ? AimDotEnemyColor : AimDotColor);
		}
	}

	// The On... events fire on change only (cheap; a Blueprint override isn't called 10x a second for nothing).
	const FText Objective = GetObjective();
	if (!Objective.ToString().Equals(LastObjective))
	{
		LastObjective = Objective.ToString();
		OnObjectiveChanged(Objective);
	}
	UpdateCountdown();
	UpdateBossBar(PollInterval);
	if (Player)
	{
		const int32 Money = Player->GetMoney();
		if (Money != LastMoney)
		{
			LastMoney = Money;
			OnMoneyChanged(Money);
		}
		const float Health = Player->HealthComponent->GetHealthFraction();
		if (!FMath::IsNearlyEqual(Health, LastHealth))
		{
			LastHealth = Health;
			OnHealthChanged(Health);
		}
		const FText Prompt = Player->InteractionComponent->GetFocusPrompt();
		const bool bShowPrompt = Player->InteractionComponent->GetFocus() != nullptr && !Prompt.IsEmpty();
		if (bShowPrompt != bLastPromptVisible || !Prompt.ToString().Equals(LastPrompt))
		{
			bLastPromptVisible = bShowPrompt;
			LastPrompt = Prompt.ToString();
			OnPromptChanged(Prompt, bShowPrompt);
		}
	}
}
