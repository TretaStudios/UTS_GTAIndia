#include "Police/HVPoliceTuning.h"

FText UHVPoliceTuning::DescribeProfile(const FHVSuspectProfile& Profile) const
{
	TArray<FText> Parts;
	if (Profile.bShirtKnown)
	{
		const FText* Shirt = ShirtTexts.Find(Profile.Seen.ShirtColor);
		Parts.Add(Shirt ? *Shirt : UEnum::GetDisplayValueAsText(Profile.Seen.ShirtColor));
	}
	if (Profile.bHeadgearKnown)
	{
		const FText* Hat = HeadgearTexts.Find(Profile.Seen.Headgear);
		Parts.Add(Hat ? *Hat : FText::FromName(Profile.Seen.Headgear));
	}
	if (Profile.bFaceKnown)
	{
		Parts.Add(Profile.Seen.bFaceCovered ? FaceCoveredText : FaceOpenText);
	}
	if (Parts.Num() == 0)
	{
		return UnknownLookText;
	}
	// BP equivalent: "Join String Array" with the separator.
	return FText::Join(Separator, Parts);
}
