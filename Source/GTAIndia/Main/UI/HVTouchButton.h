// Button for touch HUDs: never takes keyboard focus (PC keys keep working) and fires on finger-down,
// so Pressed/Released map cleanly to "hold" actions (jump, sprint, aim).
// Use it in the Designer like a normal Button. BP equivalent: a Button with Touch Method "Down" and Is Focusable off.

#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "HVTouchButton.generated.h"

UCLASS()
class GTAINDIA_API UHVTouchButton : public UButton
{
	GENERATED_BODY()

public:
	UHVTouchButton(const FObjectInitializer& ObjectInitializer);
};
