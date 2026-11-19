// Copyright Natali Caggiano. MIT license; fork additions.
using UnrealBuildTool;
public class UnrealClaudeTestRuntime : ModuleRules
{
    public UnrealClaudeTestRuntime(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine"});
        PrivateDependencyModuleNames.AddRange(new[] {"Json", "RHI", "RenderCore", "ApplicationCore", "Slate", "SlateCore", "InputCore", "EnhancedInput", "ImageWrapper"});
        // Lot 15: shared performance core (Private/UCPerfCore.h, same file as in the
        // UnrealClaude editor plugin); a module-specific namespace keeps the copies apart.
        PrivateDefinitions.Add("UCPERF_NAMESPACE=UCPerfGame");
        if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.Add("dxgi.lib");
    }
}
