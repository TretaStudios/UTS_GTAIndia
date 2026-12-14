// On-screen thumbstick for touch. Drag inside it -> GetValue() returns X (right) / Y (up) in -1..1.
// Multi-touch safe: it captures only the finger that started on it, so buttons/look can be used at the same time.
// Editable: in a Widget Blueprint, set the colours/textures/size below in Details, or place two Images named
// "Base" and "Thumb" inside a Widget Blueprint child of this class to fully restyle it.
// BP equivalent: a Widget Blueprint with "On Touch Started/Moved/Ended" overrides.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVVirtualJoystick.generated.h"

class UImage;
class UTexture2D;

UCLASS()
class GTAINDIA_API UHVVirtualJoystick : public UUserWidget
{
	GENERATED_BODY()

public:
	/** -1..1 on each axis, X = right, Y = up. Zero inside the dead zone. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Touch")
	FVector2D GetValue() const { return Value; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Touch")
	bool IsHeld() const { return ActivePointer != INDEX_NONE; }

	/** Fraction of the radius ignored around the centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch", meta = (ClampMin = "0", ClampMax = "0.9"))
	float DeadZone = 0.12f;

	/** Thumb size as a fraction of the joystick size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch", meta = (ClampMin = "0.1", ClampMax = "0.9"))
	float ThumbSize = 0.42f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch|Look")
	FLinearColor BaseColor = FLinearColor(1.f, 1.f, 1.f, 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch|Look")
	FLinearColor ThumbColor = FLinearColor(1.f, 1.f, 1.f, 0.55f);

	/** Optional textures (round PNGs). Empty = flat circles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch|Look")
	TObjectPtr<UTexture2D> BaseTexture = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch|Look")
	TObjectPtr<UTexture2D> ThumbTexture = nullptr;

	/** Optional designer images (Widget Blueprint child). Built automatically when missing. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Base = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Thumb = nullptr;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
	virtual FReply NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
	virtual FReply NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
	virtual FReply NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;

private:
	void ApplyLook();
	void UpdateFromPointer(const FGeometry& Geometry, const FVector2D& ScreenPosition);
	void ResetStick();
	void HandleAppDeactivate();

	FDelegateHandle DeactivateHandle;

	FVector2D Value = FVector2D::ZeroVector;
	FVector2D ThumbOffset = FVector2D::ZeroVector; // local units from centre
	int32 ActivePointer = INDEX_NONE;
	FVector2D LastSize = FVector2D::ZeroVector;
};
