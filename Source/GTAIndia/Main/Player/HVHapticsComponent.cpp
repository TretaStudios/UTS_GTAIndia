#include "Player/HVHapticsComponent.h"

#include "Combat/HVCombatComponent.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVInventoryComponent.h"
#include "Core/HVCharacterBase.h"
#include "Core/HVPlayerSettings.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/ForceFeedbackEffect.h"
#include "GameFramework/ForceFeedbackParameters.h"
#include "GameFramework/PlayerController.h"
#include "Player/HVHapticsData.h"
#include "Player/HVPlayerCharacter.h"

namespace
{
	constexpr int32 NumHapticEvents = int32(EHVHapticEvent::Death) + 1;

	/** Multiplies every key (value + tangents) of every channel curve. Tangents too, so cubic curves keep their shape. */
	void ScaleChannels(TArray<FForceFeedbackChannelDetails>& Channels, float Scale)
	{
		for (FForceFeedbackChannelDetails& Channel : Channels)
		{
			// A curve that points at an external Curve Float asset: copy it in first, so the shared asset is untouched.
			if (Channel.Curve.ExternalCurve)
			{
				Channel.Curve.EditorCurveData = Channel.Curve.ExternalCurve->FloatCurve;
				Channel.Curve.ExternalCurve = nullptr;
			}
			for (FRichCurveKey& Key : Channel.Curve.EditorCurveData.Keys)
			{
				Key.Value *= Scale;
				Key.ArriveTangent *= Scale;
				Key.LeaveTangent *= Scale;
			}
		}
	}
}

UHVHapticsComponent::UHVHapticsComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // event-driven only: zero per-frame cost
	LastPlayTime.Init(-1000.0, NumHapticEvents);
	ScaledEffects.Init(nullptr, NumHapticEvents);
	ScaledFrom.Init(TPair<TWeakObjectPtr<UForceFeedbackEffect>, float>(nullptr, 1.f), NumHapticEvents);
}

void UHVHapticsComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplySettings();
}

void UHVHapticsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	BindToPawn(nullptr);
	Super::EndPlay(EndPlayReason);
}

void UHVHapticsComponent::ApplySettings()
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		return;
	}
	const UHVPlayerSettings* Settings = UHVPlayerSettings::Get();
	// The engine multiplies every rumble / vibration by ForceFeedbackScale, and plays nothing while
	// bForceFeedbackEnabled is false. BP equivalent: "Set Force Feedback Scale" + the "Force Feedback Enabled" variable.
	PC->bForceFeedbackEnabled = Settings->bVibrationEnabled;
	PC->ForceFeedbackScale = FMath::Clamp(Settings->VibrationStrength, 0.f, 1.f);
}

void UHVHapticsComponent::BindToPawn(APawn* NewPawn)
{
	if (BoundPawn.Get() == NewPawn)
	{
		return;
	}

	// Unbind from the old pawn first. BP equivalent: "Unbind Event from ..." nodes.
	if (AHVCharacterBase* Old = Cast<AHVCharacterBase>(BoundPawn.Get()))
	{
		if (Old->HealthComponent)
		{
			Old->HealthComponent->OnDied.RemoveDynamic(this, &UHVHapticsComponent::HandleDied);
			Old->HealthComponent->OnHealthChanged.RemoveDynamic(this, &UHVHapticsComponent::HandleHealthChanged);
		}
		if (Old->CombatComponent)
		{
			Old->CombatComponent->OnHitReceived.RemoveDynamic(this, &UHVHapticsComponent::HandleHitReceived);
		}
		if (AHVPlayerCharacter* OldPlayer = Cast<AHVPlayerCharacter>(Old); OldPlayer && OldPlayer->InventoryComponent)
		{
			OldPlayer->InventoryComponent->OnShotFired.RemoveDynamic(this, &UHVHapticsComponent::HandleShotFired);
		}
	}
	BoundPawn = NewPawn;

	// AddUniqueDynamic: safe even if something binds twice. BP equivalent: "Bind Event to ..." nodes.
	if (AHVCharacterBase* New = Cast<AHVCharacterBase>(NewPawn))
	{
		if (New->HealthComponent)
		{
			New->HealthComponent->OnDied.AddUniqueDynamic(this, &UHVHapticsComponent::HandleDied);
			New->HealthComponent->OnHealthChanged.AddUniqueDynamic(this, &UHVHapticsComponent::HandleHealthChanged);
		}
		if (New->CombatComponent)
		{
			New->CombatComponent->OnHitReceived.AddUniqueDynamic(this, &UHVHapticsComponent::HandleHitReceived);
		}
		if (AHVPlayerCharacter* NewPlayer = Cast<AHVPlayerCharacter>(New); NewPlayer && NewPlayer->InventoryComponent)
		{
			NewPlayer->InventoryComponent->OnShotFired.AddUniqueDynamic(this, &UHVHapticsComponent::HandleShotFired);
		}
	}
}

void UHVHapticsComponent::HandleShotFired()
{
	PlayEvent(EHVHapticEvent::Fire);
}

void UHVHapticsComponent::HandleHitReceived(AActor* Attacker)
{
	PlayEvent(EHVHapticEvent::MeleeHitTaken);
}

void UHVHapticsComponent::HandleHealthChanged(float NewHealth, float Delta, AActor* DamageCauser)
{
	if (Delta >= 0.f || NewHealth <= 0.f)
	{
		return; // heal / regen, or the killing blow (Death plays instead)
	}
	// A punch also lowers health: don't vibrate twice for it.
	const FHVHapticEvent* Melee = GetEventData(EHVHapticEvent::MeleeHitTaken);
	const double SinceMelee = FPlatformTime::Seconds() - LastPlayTime[int32(EHVHapticEvent::MeleeHitTaken)];
	if (Melee && Melee->Effect && SinceMelee < FMath::Max(Melee->MinInterval, 0.1f))
	{
		return;
	}
	PlayEvent(EHVHapticEvent::BulletHitTaken);
}

void UHVHapticsComponent::HandleDied(AActor* Victim, AActor* Killer)
{
	PlayEvent(EHVHapticEvent::Death);
}

const FHVHapticEvent* UHVHapticsComponent::GetEventData(EHVHapticEvent Event) const
{
	if (!HapticsData)
	{
		return nullptr;
	}
	switch (Event)
	{
	case EHVHapticEvent::Fire:           return &HapticsData->Fire;
	case EHVHapticEvent::MeleeHitTaken:  return &HapticsData->MeleeHitTaken;
	case EHVHapticEvent::BulletHitTaken: return &HapticsData->BulletHitTaken;
	case EHVHapticEvent::Death:          return &HapticsData->Death;
	}
	return nullptr;
}

UForceFeedbackEffect* UHVHapticsComponent::GetScaledEffect(EHVHapticEvent Event, const FHVHapticEvent& Data)
{
	if (FMath::IsNearlyEqual(Data.Scale, 1.f))
	{
		return Data.Effect;
	}
	const int32 Index = int32(Event);
	TPair<TWeakObjectPtr<UForceFeedbackEffect>, float>& From = ScaledFrom[Index];
	if (!ScaledEffects[Index] || From.Key.Get() != Data.Effect || !FMath::IsNearlyEqual(From.Value, Data.Scale))
	{
		// The engine has no per-play intensity for FFE assets, so bake the scale into a private copy once.
		// BP equivalent: none (C++ only); in BP you would make a second, weaker FFE asset.
		UForceFeedbackEffect* Copy = DuplicateObject<UForceFeedbackEffect>(Data.Effect, this);
		ScaleChannels(Copy->ChannelDetails, Data.Scale);
		for (TPair<FName, FForceFeedbackEffectOverridenChannelDetails>& Override : Copy->PerDeviceOverrides)
		{
			ScaleChannels(Override.Value.ChannelDetails, Data.Scale);
		}
		ScaledEffects[Index] = Copy;
		From = { Data.Effect, Data.Scale };
	}
	return ScaledEffects[Index];
}

void UHVHapticsComponent::SetEffectCurve(UForceFeedbackEffect* Effect, const TArray<FVector2D>& Keys, bool bSmooth)
{
	if (!Effect || Keys.Num() == 0)
	{
		return;
	}
	Effect->Modify(); // undo + "needs saving" in the editor
	Effect->ChannelDetails.Reset();
	FForceFeedbackChannelDetails& Channel = Effect->ChannelDetails.AddDefaulted_GetRef(); // all 4 motors on
	FRichCurve& Curve = Channel.Curve.EditorCurveData;
	float LastTime = 0.f;
	for (const FVector2D& Key : Keys)
	{
		const FKeyHandle Handle = Curve.AddKey(float(Key.X), float(Key.Y));
		Curve.SetKeyInterpMode(Handle, bSmooth ? RCIM_Cubic : RCIM_Linear);
		LastTime = FMath::Max(LastTime, float(Key.X));
	}
	Curve.AutoSetTangents();
	Effect->Duration = LastTime; // the Info field shown in the editor (the engine recomputes it from the curves)
}

void UHVHapticsComponent::PlayEvent(EHVHapticEvent Event)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	const FHVHapticEvent* Data = GetEventData(Event);
	if (!PC || !PC->IsLocalController() || !Data || !Data->Effect || Data->Scale <= 0.f || !PC->bForceFeedbackEnabled)
	{
		return;
	}

	// Rate limit in real time, so slow motion (weapon wheel) and hit-stop don't change it.
	const int32 Index = int32(Event);
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPlayTime[Index] < Data->MinInterval)
	{
		return;
	}
	LastPlayTime[Index] = Now;

	FForceFeedbackParameters Params;
	// One tag per event: a new shot replaces the previous shot's buzz instead of stacking on top of it.
	Params.Tag = *FString::Printf(TEXT("HV_Haptic_%d"), Index);
	Params.bLooping = false;
	Params.bIgnoreTimeDilation = true; // real-time length even during hit-stop / slow motion
	Params.bPlayWhilePaused = (Event == EHVHapticEvent::Death);
	// BP equivalent: "Client Play Force Feedback" (Force Feedback Effect, Tag, Looping, Ignore Time Dilation, Play While Paused).
	PC->ClientPlayForceFeedback(GetScaledEffect(Event, *Data), Params);
}
