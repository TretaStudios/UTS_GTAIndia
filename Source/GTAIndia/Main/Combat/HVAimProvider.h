// "Where is this shooter aiming?" - implemented by whoever owns a gun, so AHVWeaponBase never cares if the
// shooter is the player (camera centre) or an NPC (target + distance spread, M5).
// BP equivalent: a Blueprint Interface with three functions (kept C++-only: it is called every shot).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "HVAimProvider.generated.h"

UINTERFACE(MinimalAPI)
class UHVAimProvider : public UInterface
{
	GENERATED_BODY()
};

class GTAINDIA_API IHVAimProvider
{
	GENERATED_BODY()

public:
	/**
	 * The aim ray. bOriginIsCamera true = a third-person camera ray: the weapon first traces it to find the aim point,
	 * then shoots from the muzzle to that point. false = the ray already starts at the shooter (NPCs): used as is.
	 */
	virtual bool GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const = 0;

	/** Aim-down-sights (tight spread) or hip fire. */
	virtual bool IsAiming() const { return false; }

	/** Multiplies the weapon's spread (NPCs: grows with distance, first-shot grace sets it to 0). */
	virtual float GetSpreadScale() const { return 1.f; }
};
