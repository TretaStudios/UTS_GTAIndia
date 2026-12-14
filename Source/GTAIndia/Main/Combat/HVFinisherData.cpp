#include "Combat/HVFinisherData.h"

UHVFinisherDataAsset::UHVFinisherDataAsset()
{
	// Three default shots (God of War / Mortal Kombat style). The finisher traces each one and keeps the clearest.
	auto Shot = [](const TCHAR* Name, float Yaw, float Distance, float Height, float FOV, float Orbit, float Dolly, float Pref)
	{
		FHVFinisherShot S;
		S.Name = Name;
		S.Yaw = Yaw;
		S.Distance = Distance;
		S.Height = Height;
		S.FOV = FOV;
		S.OrbitDegrees = Orbit;
		S.DollyIn = Dolly;
		S.Preference = Pref;
		return S;
	};
	// Raised (Height = cm above the look-at point, which is LookAtHeight above the feet) and pulled back so both
	// bodies and the ~3 m flight stay in frame on a phone screen.
	Shots.Add(Shot(TEXT("SideRight"), 95.f, 470.f, 80.f, 55.f, 15.f, 40.f, 1.2f));
	Shots.Add(Shot(TEXT("SideLeft"), -95.f, 470.f, 80.f, 55.f, -15.f, 40.f, 1.1f));
	Shots.Add(Shot(TEXT("ThreeQuarterFront"), 125.f, 500.f, 100.f, 52.f, 12.f, 30.f, 1.0f));
	Shots.Add(Shot(TEXT("HighOverShoulder"), 30.f, 420.f, 120.f, 58.f, -10.f, 20.f, 0.8f));
}
