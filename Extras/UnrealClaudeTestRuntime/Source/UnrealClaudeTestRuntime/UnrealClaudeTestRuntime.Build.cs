// Copyright Natali Caggiano. MIT license; fork additions.
using UnrealBuildTool;
public class UnrealClaudeTestRuntime : ModuleRules
{
    public UnrealClaudeTestRuntime(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine"});
        PrivateDependencyModuleNames.AddRange(new[] {"Json"});
    }
}
