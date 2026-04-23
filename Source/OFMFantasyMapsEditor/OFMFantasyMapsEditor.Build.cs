using UnrealBuildTool;

public class OFMFantasyMapsEditor : ModuleRules
{
	public OFMFantasyMapsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[]
		{
			System.IO.Path.Combine(ModuleDirectory, "Public")
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			System.IO.Path.Combine(ModuleDirectory, "Private")
		});

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"OFMFantasyMaps"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"UnrealEd",
			"EditorStyle",
			"EditorSubsystem",
			"ToolMenus",
			"PropertyEditor",
			"InputCore",
			"WorkspaceMenuStructure",
			"Projects"
		});
	}
}
