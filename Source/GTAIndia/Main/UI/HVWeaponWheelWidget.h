// GTA-style weapon wheel: a ring of slots around the screen centre, one per OWNED weapon (fists first, then the
// collected ones in data-asset order). The slot under your aim direction lights up; the centre shows its name.
// Direction comes from: mouse movement (a virtual cursor, like GTA IV), the gamepad right stick, or a finger on the
// wheel (touch). The player controller opens/closes it (hold Tab / LB; touch: WEAPON button, then tap a slot) and
// equips the highlighted weapon on release.
//
// Built in C++ like UHVHUDWidget (no Designer layout). Needs NO art: slots are text boxes; a weapon's optional Icon
// texture (in DA_Weapons) is drawn above its name when set. Restyle later by making a Widget Blueprint child.
// BP equivalent: a Widget Blueprint with a Canvas Panel; slots are Borders placed on a circle with sin/cos in Construct.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVWeaponWheelWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UHVInventoryComponent;

UCLASS()
class GTAINDIA_API UHVWeaponWheelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Build the slots from the inventory and show the wheel. bTouchMode: the wheel takes touches (tap a slot). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|WeaponWheel")
	void OpenWheel(UHVInventoryComponent* Inventory, bool bTouchMode);

	UFUNCTION(BlueprintCallable, Category = "Hafta|WeaponWheel")
	void CloseWheel();

	UFUNCTION(BlueprintPure, Category = "Hafta|WeaponWheel")
	bool IsOpen() const { return bOpen; }

	/** true once the gamepad stick was pushed: pressing LB again then equips the highlighted weapon. */
	UFUNCTION(BlueprintPure, Category = "Hafta|WeaponWheel")
	bool WasStickUsed() const { return bStickUsed; }

	/** Weapon id under the current highlight (the equipped one until you aim at another). NAME_None on an empty slot. */
	UFUNCTION(BlueprintPure, Category = "Hafta|WeaponWheel")
	FName GetHighlightedId() const { return SlotIds.IsValidIndex(HighlightIndex) && SlotOwned.IsValidIndex(HighlightIndex) && SlotOwned[HighlightIndex] ? SlotIds[HighlightIndex] : NAME_None; }

	// --- Tuning (all editable; also on a Widget Blueprint child) ---

	/** Distance from the screen centre to each slot centre (pixels). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	float RingRadius = 210.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FVector2D SlotSize = FVector2D(170.f, 96.f);

	/** Cursor length (0..1) below which nothing changes: aim past this to pick a slot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float DeadZone = 0.3f;

	/** Size (pixels) of the close (X) button at the top-left. Big, so a thumb can hit it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	float CloseButtonSize = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	int32 FontSize = 20;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FLinearColor BackdropColor = FLinearColor(0.f, 0.f, 0.f, 0.45f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FLinearColor SlotColor = FLinearColor(0.12f, 0.12f, 0.12f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FLinearColor SlotHighlightColor = FLinearColor(0.95f, 0.75f, 0.15f, 0.95f);

	/**
	 * The ring always has at least this many slots (GTA V style): one fixed slot per weapon row in DA_Weapons, empty until
	 * collected, plus spare empty slots up to this number for weapons you add later.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel", meta = (ClampMin = "1", ClampMax = "12"))
	int32 MinSlots = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FLinearColor EmptySlotColor = FLinearColor(0.08f, 0.08f, 0.08f, 0.35f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FText EmptySlotText = NSLOCTEXT("Hafta", "WheelEmpty", "+");

	/** Touch: ring and slots are drawn this much bigger so thumbs hit them easily. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel", meta = (ClampMin = "1.0"))
	float TouchScale = 1.3f;

	/** Touch: a tap further out than ring radius x this closes the wheel without changing anything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	float TapOutsideCloses = 1.8f;

	/** Small line at the bottom of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FText HintText = NSLOCTEXT("Hafta", "WheelHint", "Tap a weapon to equip");

	/** Shown in the centre when the inventory has no name for a weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	FText UnknownWeaponText = NSLOCTEXT("Hafta", "WheelUnknown", "?");

	// --- Designer slots (Widget Blueprint child: name a widget like this and it is used; all optional).
	// With no Designer layout the C++ builds them. Slot boxes are always code-built (their count changes). ---

	/** Canvas Panel (full screen) the slot boxes are placed on. Without it no slots are drawn. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> SlotLayer = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CenterName = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CenterAmmo = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Hint = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CloseButton = nullptr;

	// --- Blueprint hooks (BP: override the event; nothing to call for the default behaviour) ---

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnWheelOpened(bool bTouchMode);

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnWheelClosed();

	/** WeaponId None = an empty slot. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnHighlightChanged(FName WeaponId);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
	virtual FReply NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
	virtual FReply NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;

private:
	void BuildLayout();
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bBold);
	void RebuildSlots();
	void SetHighlight(int32 Index);
	/** Tap / click result: owned slot = equip + close; middle or far outside = close; empty slot = nothing. */
	void ConfirmPointer();

	UFUNCTION()
	void HandleCloseClicked();
	/** Cursor (screen axes: +X right, +Y down, length <= 1) -> highlighted slot. */
	void UpdateHighlightFromCursor();
	FVector2D TouchToCursor(const FGeometry& Geometry, const FPointerEvent& Event) const;

	bool bStickUsed = false;
	bool bTouchBegan = false; // true once a finger went DOWN on the wheel after it opened
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> SlotBorders;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> SlotNames; // updated for the centre text
	UPROPERTY(Transient) TObjectPtr<UHVInventoryComponent> Inv = nullptr;

	TArray<FName> SlotIds;   // NAME_None = spare empty slot
	TArray<bool> SlotOwned;
	int32 HighlightIndex = 0;
	float RadiusNow = 210.f;
	FVector2D SlotSizeNow = FVector2D(170.f, 96.f);
	float LastRawTouchLength = 0.f;
	FVector2D Cursor = FVector2D::ZeroVector;
	bool bOpen = false;
	bool bTouch = false;
};
