// In-game dev menu: a small always-visible "DEV" button (touch) / F1 (keyboard) opens a panel with one tab per
// system. Rows come from UHVDevMenuSubsystem, so the layout is built here in C++ - no Widget Blueprint needed.
// Also draws an optional performance overlay (FPS / frame / game / render / GPU ms) usable on the phone.
//
// BP equivalent: a Widget Blueprint whose Designer tree is created at runtime with "Construct Object" nodes.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "HVDevMenuWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UHorizontalBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;

/** Button that never takes keyboard focus (so WASD keeps driving the game) and runs a C++ lambda on click. */
UCLASS()
class GTAINDIA_API UHVDevButton : public UButton
{
	GENERATED_BODY()

public:
	UHVDevButton(const FObjectInitializer& ObjectInitializer);

	TFunction<void()> Action;

	UFUNCTION()
	void HandleClicked();
};

UCLASS()
class GTAINDIA_API UHVDevMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Hafta|DevMenu")
	void ToggleMenu() { SetMenuOpen(!bMenuOpen); }

	UFUNCTION(BlueprintCallable, Category = "Hafta|DevMenu")
	void SetMenuOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "Hafta|DevMenu")
	bool IsMenuOpen() const { return bMenuOpen; }

	UFUNCTION(BlueprintCallable, Category = "Hafta|DevMenu")
	void SetPerfOverlayVisible(bool bVisible);

	UFUNCTION(BlueprintPure, Category = "Hafta|DevMenu")
	bool IsPerfOverlayVisible() const { return bPerfOverlay; }

	/** Hide the small DEV button (F1 still works). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|DevMenu")
	void SetDevButtonVisible(bool bVisible);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|DevMenu")
	int32 FontSize = 18;

	/** Seconds between value refreshes while open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|DevMenu")
	float RefreshInterval = 0.2f;

	/** BP hook: the panel opened / closed (rows are code-built from the dev menu registry, so no Designer slots). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnMenuToggled(bool bOpen);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildLayout();
	void RebuildTabs();
	void RebuildRows();
	void RefreshValues();
	void UpdateStats();

	UTextBlock* MakeText(const FString& Text, int32 Size, const FLinearColor& Color = FLinearColor::White);
	UHVDevButton* MakeButton(const FString& Caption, TFunction<void()> Action, int32 Size = 0);
	class UHVDevMenuSubsystem* GetMenuSubsystem() const;

	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Root = nullptr;
	UPROPERTY(Transient) TObjectPtr<UHVDevButton> DevButton = nullptr;
	UPROPERTY(Transient) TObjectPtr<UBorder> Panel = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderStats = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PerfText = nullptr;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> TabBar = nullptr;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> RowList = nullptr;

	struct FValueCell
	{
		TFunction<FString()> GetValue;
		TWeakObjectPtr<UTextBlock> Text;
	};
	TArray<FValueCell> ValueCells;

	FString ActiveTab;
	uint32 BuiltVersion = MAX_uint32;
	bool bMenuOpen = false;
	bool bPerfOverlay = false;
	float RefreshTimer = 0.f;
	float SmoothedDelta = 1.f / 30.f;
};
