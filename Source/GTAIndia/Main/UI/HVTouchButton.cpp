#include "UI/HVTouchButton.h"

UHVTouchButton::UHVTouchButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InitIsFocusable(false);
	SetTouchMethod(EButtonTouchMethod::Down);
	SetBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.35f));
}
