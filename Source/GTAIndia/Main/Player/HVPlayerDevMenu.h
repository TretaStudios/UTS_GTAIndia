// "Player" tab of the dev menu: our player features (appearance, money, crime) plus ALS movement and ALS debug.
// Kept out of the character class so later tabs follow the same pattern: one small Register() per system.
// BP equivalent: a function in a Blueprint Function Library that the character calls on BeginPlay.

#pragma once

#include "CoreMinimal.h"

class AHVPlayerCharacter;

namespace HVPlayerDevMenu
{
	/** Adds the Player tab rows. Called from AHVPlayerCharacter::BeginPlay; rows are removed in EndPlay. */
	void Register(AHVPlayerCharacter* Player);
}
