// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/TextExportCommon.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Base64.h"
#include "Misc/Paths.h"
class FMCPTool_ImportModel : public FMCPToolBase
{
	TSharedRef<IMCPTool> ScriptTool;
public:
	explicit FMCPTool_ImportModel(TSharedRef<IMCPTool> In) : ScriptTool(In) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("import_model"); I.Description = TEXT("Queue a Python GLB/FBX static-mesh recipe through the existing script permission dialog. Never enables automatic approval. Validates measured size, LODs, collisions and material overrides; explicit save/replace flags. Poll task_status/task_result for actual script outcome. Requires Python Editor Script Plugin.");
		I.Parameters = {{TEXT("recipe"),TEXT("object"),TEXT("source, destination, scale_multiplier, expected_size_cm, lod_percentages, collision, materials, save=false, replace_existing=false"),true}};
		I.Annotations = FMCPToolAnnotations::Destructive(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		const TSharedPtr<FJsonObject>* R = nullptr; if (!P->TryGetObjectField(TEXT("recipe"), R)) return FMCPToolResult::Error(TEXT("recipe object required"));
		const FString Json = UnrealClaudeText::Canonical((*R).ToSharedRef()); if (Json.Len() > 65536) return FMCPToolResult::Error(TEXT("Recipe exceeds 64 Ki characters"));
		auto Plugin = IPluginManager::Get().FindPlugin(TEXT("UnrealClaude")); FString Code;
		if (!Plugin || !FFileHelper::LoadFileToString(Code, *(Plugin->GetBaseDir() / TEXT("Resources/Python/import_model.py")))) return FMCPToolResult::Error(TEXT("Import recipe script is missing from the plugin Resources directory"));
		FTCHARToUTF8 Bytes(*Json); const FString Encoded = FBase64::Encode(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length());
		// Include the complete reviewed script in the permission request, not a hidden
		// run_path indirection. User input is data encoded as UTF-8 JSON, never code.
		Code += TEXT("\nimport base64\nrun_recipe(json.loads(base64.b64decode('") + Encoded + TEXT("').decode('utf-8')))\n");
		auto Params = MakeShared<FJsonObject>(); Params->SetStringField(TEXT("script_type"),TEXT("python")); Params->SetStringField(TEXT("script_content"),Code);
		Params->SetStringField(TEXT("description"),TEXT("Import and verify one model using the supplied recipe; inspect save/replace_existing before approval"));
		return ScriptTool->Execute(Params);
	}
};
