#include "Core/HVTypes.h"

float UHVTypesLibrary::MatchRatio(const FHVSuspectProfile& Profile, const FHVAppearance& Current)
{
	float Weight = 0.f;
	float Matched = 0.f;

	if (Profile.bShirtKnown)
	{
		Weight += 1.f;
		Matched += Profile.Seen.ShirtColor == Current.ShirtColor ? 1.f : 0.f;
	}
	if (Profile.bHeadgearKnown)
	{
		Weight += 1.f;
		Matched += Profile.Seen.Headgear == Current.Headgear ? 1.f : 0.f;
	}
	if (Profile.bFaceKnown)
	{
		// "Chehra dhaka tha" (face was covered) is weak evidence: half weight.
		const float FaceWeight = Profile.Seen.bFaceCovered ? 0.5f : 1.f;
		Weight += FaceWeight;
		Matched += Profile.Seen.bFaceCovered == Current.bFaceCovered ? FaceWeight : 0.f;
	}
	return Weight > 0.f ? Matched / Weight : 0.f;
}

FString UHVTypesLibrary::DebugDescribeAppearance(const FHVAppearance& Appearance)
{
	// UEnum::GetDisplayValueAsText = BP "Enum to String".
	return FString::Printf(TEXT("Shirt %s, Headgear %s, Face %s"),
		*UEnum::GetDisplayValueAsText(Appearance.ShirtColor).ToString(),
		*Appearance.Headgear.ToString(),
		Appearance.bFaceCovered ? TEXT("covered") : TEXT("open"));
}

