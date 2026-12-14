// Fill out your copyright notice in the Description page of Project Settings.

#include "GTAIndia.h"
#include "Modules/ModuleManager.h"
#include "DevMenu/HVDevMenuEditorMenu.h"

/** Game module. In editor builds it also adds the "Dev Menu" entry to the menu bar (see HVDevMenuEditorMenu). */
class FGTAIndiaModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if WITH_EDITOR
		HVDevMenuEditorMenu::Register();
#endif
	}

	virtual void ShutdownModule() override
	{
#if WITH_EDITOR
		HVDevMenuEditorMenu::Unregister();
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE( FGTAIndiaModule, GTAIndia, "GTAIndia" );
