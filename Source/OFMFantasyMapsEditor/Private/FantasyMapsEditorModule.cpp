#include "FantasyMapsEditorModule.h"

#include "SFantasyMapsBuildWidget.h"

#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "OFMFantasyMapsEditor"

const FName FOFMFantasyMapsEditorModule::BuildTabName(TEXT("OFMFantasyMapsBuild"));

void FOFMFantasyMapsEditorModule::StartupModule()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		BuildTabName,
		FOnSpawnTab::CreateRaw(this, &FOFMFantasyMapsEditorModule::SpawnBuildTab))
		.SetDisplayName(LOCTEXT("BuildTabTitle", "Fantasy Maps"))
		.SetTooltipText(LOCTEXT("BuildTabTooltip", "Build a scene from an Open Fantasy Maps style"))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetDeveloperToolsMiscCategory());

	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FOFMFantasyMapsEditorModule::RegisterMenus));
}

void FOFMFantasyMapsEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(BuildTabName);
	}
}

void FOFMFantasyMapsEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenu* WindowMenu = UToolMenus::Get()->ExtendMenu("MainFrame.MainMenu.Window");
	if (!WindowMenu) return;

	FToolMenuSection& Section = WindowMenu->FindOrAddSection("OFM", LOCTEXT("OFMSection", "OFM"));
	Section.AddMenuEntry(
		"OFMFantasyMapsBuild",
		LOCTEXT("OpenBuildTab", "Fantasy Maps"),
		LOCTEXT("OpenBuildTabTooltip", "Build a scene from an Open Fantasy Maps style"),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateLambda([]()
		{
			FGlobalTabmanager::Get()->TryInvokeTab(BuildTabName);
		})));
}

TSharedRef<SDockTab> FOFMFantasyMapsEditorModule::SpawnBuildTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SFantasyMapsBuildWidget)
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FOFMFantasyMapsEditorModule, OFMFantasyMapsEditor)
