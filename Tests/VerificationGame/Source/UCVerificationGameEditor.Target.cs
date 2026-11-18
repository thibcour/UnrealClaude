// Copyright Natali Caggiano. MIT license; fork test fixture.
using UnrealBuildTool;
public class UCVerificationGameEditorTarget : TargetRules
{
    public UCVerificationGameEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        // Latest = V6 / Unreal5_7 in UE 5.7 and V7 / Unreal5_8 in UE 5.8 (UnrealBuildTool TargetRules.cs):
        // one fixture source for both engines; 5.8 installed editors require their own defaults.
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("UCVerificationGame");
        // Lot 16: no adaptive unity, so a Live Coding build (compile_cpp) sees the same
        // unity files as the normal build and recompiles only what changed.
        bUseAdaptiveUnityBuild = false;
    }
}
