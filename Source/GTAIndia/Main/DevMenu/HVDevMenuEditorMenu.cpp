#include "DevMenu/HVDevMenuEditorMenu.h"

#if WITH_EDITOR
#include "Core/HVPlayerController.h"
#include "DevMenu/HVDevMenuSettings.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Commands/UIAction.h"
#include "ISettingsModule.h"
#include "Modules/ModuleManager.h"
#include "ToolMenus.h"

#define LOCTEXT_NAMESPACE "HVDevMenuEditorMenu"

namespace HVDevMenuEditorMenu
{
	static FDelegateHandle StartupHandle;
	static const FName OwnerName(TEXT("HVDevMenuEditorMenu"));

	/** Runs Func on every HV player controller in running Play-In-Editor sessions. */
	static void ForEachPlayController(TFunctionRef<void(AHVPlayerController*)> Func)
	{
		if (!GEngine)
		{
			return;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (Context.WorldType != EWorldType::PIE || !World)
			{
				continue;
			}
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (AHVPlayerController* Controller = Cast<AHVPlayerController>(It->Get()))
				{
					Func(Controller);
				}
			}
		}
	}

	/** Save + push the new settings into any running game. */
	static void Commit()
	{
		GetMutableDefault<UHVDevMenuSettings>()->SaveToDefaultConfig();
		ForEachPlayController([](AHVPlayerController* Controller) { Controller->ApplyDevMenuSettings(); });
	}

	static void FillDevMenu(UToolMenu* Menu)
	{
		// --- Access ---
		FToolMenuSection& Access = Menu->AddSection("HVDevMenuAccess", LOCTEXT("Access", "Dev Menu Access"));

		Access.AddMenuEntry("HVDevMenuEnabled",
			LOCTEXT("Enable", "Enable Dev Menu"),
			LOCTEXT("EnableTip", "Master switch for the in-game dev menu (all builds, Shipping included). Saved to Config/DefaultGame.ini."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([]()
				{
					UHVDevMenuSettings* Settings = GetMutableDefault<UHVDevMenuSettings>();
					Settings->bDevMenuEnabled = !Settings->bDevMenuEnabled;
					Commit();
				}),
				FCanExecuteAction(),
				FIsActionChecked::CreateLambda([]() { return GetDefault<UHVDevMenuSettings>()->bDevMenuEnabled; })),
			EUserInterfaceActionType::ToggleButton);

		Access.AddMenuEntry("HVDevMenuButton",
			LOCTEXT("Button", "Show DEV button (touch)"),
			LOCTEXT("ButtonTip", "The small on-screen DEV button in the top-right corner (phones have no keyboard)."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([]()
				{
					UHVDevMenuSettings* Settings = GetMutableDefault<UHVDevMenuSettings>();
					Settings->bShowDevButton = !Settings->bShowDevButton;
					Commit();
				}),
				FCanExecuteAction::CreateLambda([]() { return GetDefault<UHVDevMenuSettings>()->bDevMenuEnabled; }),
				FIsActionChecked::CreateLambda([]() { return GetDefault<UHVDevMenuSettings>()->bShowDevButton; })),
			EUserInterfaceActionType::ToggleButton);

		// --- Key ---
		Access.AddSubMenu("HVDevMenuKey",
			TAttribute<FText>::CreateLambda([]()
			{
				return FText::Format(LOCTEXT("KeyLabel", "Toggle Key: {0}"), GetDefault<UHVDevMenuSettings>()->ToggleKey.GetDisplayName());
			}),
			LOCTEXT("KeyTip", "Keyboard key that opens/closes the dev menu in game."),
			FNewToolMenuDelegate::CreateLambda([](UToolMenu* KeyMenu)
			{
				FToolMenuSection& Keys = KeyMenu->AddSection("HVDevMenuKeys", LOCTEXT("Keys", "Keyboard key"));
				const FKey Choices[] = { EKeys::Home, EKeys::End, EKeys::Insert, EKeys::PageUp, EKeys::PageDown,
					EKeys::F1, EKeys::F2, EKeys::F10, EKeys::F12 };
				for (const FKey& Key : Choices)
				{
					Keys.AddMenuEntry(Key.GetFName(), Key.GetDisplayName(), FText::GetEmpty(), FSlateIcon(),
						FUIAction(
							FExecuteAction::CreateLambda([Key]()
							{
								GetMutableDefault<UHVDevMenuSettings>()->ToggleKey = Key;
								Commit();
							}),
							FCanExecuteAction(),
							FIsActionChecked::CreateLambda([Key]() { return GetDefault<UHVDevMenuSettings>()->ToggleKey == Key; })),
						EUserInterfaceActionType::RadioButton);
				}
			}));

		Access.AddMenuEntry("HVDevMenuSettings",
			LOCTEXT("Settings", "Open Dev Menu Settings..."),
			LOCTEXT("SettingsTip", "Project Settings > Game > Hafta Dev Menu (pick any key, gamepad key)."),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateLambda([]()
			{
				// BP equivalent: none - opens the Project Settings window on our page.
				FModuleManager::LoadModuleChecked<ISettingsModule>("Settings").ShowViewer("Project", "Game", "HVDevMenuSettings");
			})));

		// --- Running game ---
		FToolMenuSection& Play = Menu->AddSection("HVDevMenuPlay", LOCTEXT("Play", "Play Session"));
		Play.AddMenuEntry("HVDevMenuToggleNow",
			LOCTEXT("ToggleNow", "Toggle Dev Menu in running game"),
			LOCTEXT("ToggleNowTip", "Opens/closes the dev menu in the current Play-In-Editor session."),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([]() { ForEachPlayController([](AHVPlayerController* Controller) { Controller->ToggleDevMenu(); }); }),
				FCanExecuteAction::CreateLambda([]() { return GEditor && GEditor->PlayWorld != nullptr; })));
	}

	static void RegisterMenus()
	{
		FToolMenuOwnerScoped OwnerScope(OwnerName);

		// Top-level entry in the menu bar, placed right after "Help".
		UToolMenu* MainMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu");
		FToolMenuSection& Section = MainMenu->FindOrAddSection(NAME_None);
		FToolMenuEntry& Entry = Section.AddSubMenu("HVDevMenu",
			LOCTEXT("DevMenu", "Dev Menu"),
			LOCTEXT("DevMenuTip", "Hafta in-game dev menu: enable/disable and key binding"),
			FNewToolMenuChoice());
		Entry.InsertPosition = FToolMenuInsert("Help", EToolMenuInsertType::After);

		// Contents of that submenu.
		UToolMenu* DevMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.HVDevMenu");
		FillDevMenu(DevMenu);
	}

	void Register()
	{
		// ToolMenus may not exist yet when game modules start; this runs as soon as it does.
		StartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterMenus));
	}

	void Unregister()
	{
		if (UObjectInitialized() && UToolMenus::TryGet())
		{
			UToolMenus::UnRegisterStartupCallback(StartupHandle);
			UToolMenus::UnregisterOwner(OwnerName);
		}
	}
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
