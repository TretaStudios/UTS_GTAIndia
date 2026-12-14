#include "Phase1/HVDialogueSubsystem.h"

#include "Core/HVMissionSubsystem.h"
#include "Core/HVPlayerController.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

bool UHVDialogueSubsystem::StartDialogue(UDataTable* InTable, FName StartRow)
{
	if (bActive || !InTable || !InTable->FindRow<FHVDialogueLine>(StartRow, TEXT("HVDialogue"), false))
	{
		return false;
	}
	Table = InTable;
	bActive = true;
	LockPlayerInput(true);
	ShowRow(StartRow);
	return true;
}

void UHVDialogueSubsystem::ShowRow(FName Row)
{
	const FHVDialogueLine* Found = Table ? Table->FindRow<FHVDialogueLine>(Row, TEXT("HVDialogue"), false) : nullptr;
	if (!Found)
	{
		EndDialogue();
		return;
	}
	CurrentLine = *Found; // copy: the event below may change the world, the row stays valid for the widget
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimer);

	StopVoice(DialogueVoice); // tapping on cuts the previous line's voice
	StopVoice(BarkVoice);     // a conversation always wins over a bark: never two voices at once
	DialogueVoice = PlayVoice(CurrentLine, nullptr);

	OnLineShown.Broadcast(CurrentLine);

	if (!CurrentLine.EventTag.IsNone())
	{
		if (UHVMissionSubsystem* Mission = GetWorld()->GetSubsystem<UHVMissionSubsystem>())
		{
			Mission->PostEvent(CurrentLine.EventTag);
		}
	}

	if (CurrentLine.Duration > 0.f && CurrentLine.Choices.Num() == 0)
	{
		GetWorld()->GetTimerManager().SetTimer(AutoAdvanceTimer, this, &UHVDialogueSubsystem::Advance,
			LineSeconds(CurrentLine.Duration, DialogueVoice), false);
	}
}

void UHVDialogueSubsystem::Advance()
{
	if (!bActive || CurrentLine.Choices.Num() > 0)
	{
		return;
	}
	if (CurrentLine.NextRow.IsNone())
	{
		EndDialogue();
	}
	else
	{
		ShowRow(CurrentLine.NextRow);
	}
}

void UHVDialogueSubsystem::Choose(int32 ChoiceIndex)
{
	if (!bActive || !CurrentLine.Choices.IsValidIndex(ChoiceIndex))
	{
		return;
	}
	ShowRow(CurrentLine.Choices[ChoiceIndex].NextRow);
}

void UHVDialogueSubsystem::EndDialogue()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	GetWorld()->GetTimerManager().ClearTimer(AutoAdvanceTimer);
	StopVoice(DialogueVoice);
	LockPlayerInput(false);
	OnDialogueEnded.Broadcast(); // listeners (e.g. the shopkeeper) may start the next dialogue straight away
}

void UHVDialogueSubsystem::LockPlayerInput(bool bLock)
{
	// BP equivalent: Player Controller > "Set Ignore Move Input" / "Set Ignore Look Input". ALS moves and turns the
	// camera through AddMovementInput / AddControllerYawInput, which both honour these flags.
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetIgnoreMoveInput(bLock);
		PC->SetIgnoreLookInput(bLock);
		if (AHVPlayerController* HVPC = Cast<AHVPlayerController>(PC))
		{
			HVPC->SetMissionUIMode(bLock); // cursor + UI clicks on PC
		}
	}
}

bool UHVDialogueSubsystem::PlayBark(UDataTable* InTable, FName Row, AActor* Speaker)
{
	const FHVDialogueLine* Found = InTable ? InTable->FindRow<FHVDialogueLine>(Row, TEXT("HVBark"), false) : nullptr;
	if (!Found)
	{
		return false;
	}
	bBarkActive = true;
	StopVoice(BarkVoice); // the newest bark wins, audio too (only one bark voice ever plays)
	// While a conversation is open its voice has the floor: the bark shows as a subtitle only.
	BarkVoice = bActive ? nullptr : PlayVoice(*Found, Speaker);
	const float Seconds = LineSeconds(Found->Duration > 0.f ? Found->Duration : DefaultBarkDuration, BarkVoice);
	// BP equivalent: "Set Timer by Event" - restarted by every new bark, so the newest line always gets its full time.
	GetWorld()->GetTimerManager().SetTimer(BarkTimer, this, &UHVDialogueSubsystem::EndBark, Seconds, false);
	OnBarkShown.Broadcast(*Found, Speaker);
	return true;
}

void UHVDialogueSubsystem::EndBark()
{
	bBarkActive = false;
	OnBarkEnded.Broadcast();
}

UAudioComponent* UHVDialogueSubsystem::PlayVoice(const FHVDialogueLine& Line, AActor* Speaker)
{
	if (Line.Voice.IsNull())
	{
		return nullptr;
	}
	// Short clips, so a synchronous load is fine. BP equivalent: "Load Asset Blocking" on a soft reference.
	USoundBase* Sound = Line.Voice.LoadSynchronous();
	if (!Sound)
	{
		return nullptr;
	}
	if (Speaker && Speaker->GetRootComponent())
	{
		// BP equivalent: "Spawn Sound Attached" - follows the speaker; 3D falloff comes from the sound's attenuation.
		return UGameplayStatics::SpawnSoundAttached(Sound, Speaker->GetRootComponent(), NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ true, VoiceVolume);
	}
	// BP equivalent: "Spawn Sound 2D" (not "Play Sound 2D") so we keep the component and can stop it.
	return UGameplayStatics::SpawnSound2D(this, Sound, VoiceVolume);
}

void UHVDialogueSubsystem::StopVoice(TObjectPtr<UAudioComponent>& Voice)
{
	if (IsValid(Voice))
	{
		Voice->Stop(); // auto-destroys itself once stopped
	}
	Voice = nullptr;
}

float UHVDialogueSubsystem::LineSeconds(float Duration, const UAudioComponent* Voice) const
{
	if (bTimedLinesWaitForVoice && IsValid(Voice) && Voice->Sound)
	{
		return FMath::Max(Duration, Voice->Sound->GetDuration() + VoiceTailSeconds);
	}
	return Duration;
}

void UHVDialogueSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoAdvanceTimer);
		World->GetTimerManager().ClearTimer(BarkTimer);
	}
	StopVoice(DialogueVoice);
	StopVoice(BarkVoice);
	Super::Deinitialize();
}
