// Copyright:       Copyright (C) 2022 DoÄŸa Can YanÄ±koÄŸlu
// Source Code:     https://github.com/dyanikoglu/ALS-Community


#include "Character/Animation/Notify/ALSAnimNotifyGroundedEntryState.h"
// ALS_UE56_FIX: no longer transitively included in UE 5.5+
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"

#include "Character/ALSBaseCharacter.h"
#include "Character/Animation/ALSCharacterAnimInstance.h"

void UALSAnimNotifyGroundedEntryState::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(MeshComp->GetOwner());
	if (Character)
	{
		Character->SetGroundedEntryState(GroundedEntryState);
	}
}

FString UALSAnimNotifyGroundedEntryState::GetNotifyName_Implementation() const
{
	FString Name(TEXT("Grounded Entry State: "));
	Name.Append(GetEnumerationToString(GroundedEntryState));
	return Name;
}
