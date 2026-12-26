using UnrealBuildTool;

public class PEPPlus : ModuleRules
{
	public PEPPlus(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"DummyHeaders",
			"FactoryGame",
			"SML"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"AssetRegistry",
			"Projects"
		});
	}
}
