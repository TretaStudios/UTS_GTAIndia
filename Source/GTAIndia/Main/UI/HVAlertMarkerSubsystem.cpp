#include "UI/HVAlertMarkerSubsystem.h"

#include "GameFramework/Actor.h"

int32 UHVAlertMarkerSubsystem::AddAlert(AActor* Target, FName StyleId)
{
	if (!Target || StyleId.IsNone())
	{
		return 0;
	}
	for (const FHVAlertEntry& Entry : Alerts)
	{
		if (Entry.Target.Get() == Target && Entry.StyleId == StyleId)
		{
			return Entry.Handle;
		}
	}
	FHVAlertEntry& Entry = Alerts.AddDefaulted_GetRef();
	Entry.Handle = NextHandle++;
	Entry.Target = Target;
	Entry.StyleId = StyleId;
	Target->OnDestroyed.AddUniqueDynamic(this, &UHVAlertMarkerSubsystem::HandleTargetDestroyed);
	return Entry.Handle;
}

void UHVAlertMarkerSubsystem::RemoveAlert(int32 Handle)
{
	const int32 Index = Alerts.IndexOfByPredicate([Handle](const FHVAlertEntry& E) { return E.Handle == Handle; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	AActor* Target = Alerts[Index].Target.Get();
	Alerts.RemoveAt(Index);
	// Unbind when this was the target's last alert.
	if (Target && !Alerts.ContainsByPredicate([Target](const FHVAlertEntry& E) { return E.Target.Get() == Target; }))
	{
		Target->OnDestroyed.RemoveDynamic(this, &UHVAlertMarkerSubsystem::HandleTargetDestroyed);
	}
}

void UHVAlertMarkerSubsystem::RemoveAlertsFor(AActor* Target)
{
	if (!Target)
	{
		return;
	}
	Alerts.RemoveAll([Target](const FHVAlertEntry& E) { return E.Target.Get() == Target; });
	Target->OnDestroyed.RemoveDynamic(this, &UHVAlertMarkerSubsystem::HandleTargetDestroyed);
}

const TArray<FHVAlertEntry>& UHVAlertMarkerSubsystem::GetAlerts()
{
	Alerts.RemoveAll([](const FHVAlertEntry& E) { return !E.Target.IsValid(); });
	return Alerts;
}

void UHVAlertMarkerSubsystem::HandleTargetDestroyed(AActor* DestroyedActor)
{
	Alerts.RemoveAll([DestroyedActor](const FHVAlertEntry& E) { return !E.Target.IsValid() || E.Target.Get() == DestroyedActor; });
}
