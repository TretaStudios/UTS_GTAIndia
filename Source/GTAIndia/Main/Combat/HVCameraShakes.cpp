#include "Combat/HVCameraShakes.h"

#include "Shakes/WaveOscillatorCameraShakePattern.h"

namespace
{
	/** Builds the one oscillator pattern all three shakes use. Degrees for rotation, cm for location. */
	UWaveOscillatorCameraShakePattern* MakePattern(UCameraShakeBase* Shake, float Duration, float BlendOut,
		float PitchAmp, float YawAmp, float RollAmp, float LocAmp, float Frequency)
	{
		UWaveOscillatorCameraShakePattern* Pattern = Shake->CreateDefaultSubobject<UWaveOscillatorCameraShakePattern>(TEXT("Pattern"));
		Pattern->Duration = Duration;
		Pattern->BlendInTime = 0.02f;
		Pattern->BlendOutTime = BlendOut;
		Pattern->Pitch.Amplitude = PitchAmp;
		Pattern->Pitch.Frequency = Frequency;
		Pattern->Yaw.Amplitude = YawAmp;
		Pattern->Yaw.Frequency = Frequency * 0.8f;
		Pattern->Roll.Amplitude = RollAmp;
		Pattern->Roll.Frequency = Frequency * 0.9f;
		Pattern->Z.Amplitude = LocAmp;
		Pattern->Z.Frequency = Frequency;
		Shake->SetRootShakePattern(Pattern);
		return Pattern;
	}
}

UHVCameraShake_Light::UHVCameraShake_Light(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true; // a new swing restarts the shake instead of stacking
	MakePattern(this, 0.18f, 0.12f, 0.5f, 0.4f, 0.f, 0.f, 22.f);
}

UHVCameraShake_Medium::UHVCameraShake_Medium(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true;
	MakePattern(this, 0.24f, 0.15f, 1.2f, 0.9f, 0.4f, 0.4f, 24.f);
}

UHVCameraShake_GunFire::UHVCameraShake_GunFire(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true; // each shot restarts it (auto fire doesn't stack into a blur)
	MakePattern(this, 0.12f, 0.08f, 0.9f, 0.35f, 0.25f, 0.f, 30.f);
}

UHVCameraShake_Heavy::UHVCameraShake_Heavy(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true;
	MakePattern(this, 0.32f, 0.2f, 2.2f, 1.8f, 1.2f, 0.8f, 20.f);
}
