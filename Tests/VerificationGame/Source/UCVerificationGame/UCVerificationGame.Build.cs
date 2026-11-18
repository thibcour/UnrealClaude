// Copyright Natali Caggiano. MIT license; fork test fixture.
using UnrealBuildTool;
public class UCVerificationGame : ModuleRules
{
    public UCVerificationGame(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine","InputCore","EnhancedInput","UMG","Slate","SlateCore","UnrealClaudeTestRuntime"});
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] {"UnrealEd","MaterialEditor","AssetRegistry","BlueprintGraph","Kismet"});
    }
}
