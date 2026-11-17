// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/AssetTextService.h"
#include "Verification/TextExportCommon.h"
#include "Misc/PackageName.h"

class FMCPTool_AssetText : public FMCPToolBase
{
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("asset_text"); I.Description = TEXT("Export a top-level asset or level whose package is physically inside this project (/Game or a project plugin mount) to readable adjacent JSON, or inspect a loaded object's reflected properties. Engine and installed-plugin content is refused before loading. Explicit coverage limits: no lossless conversion of native/bulk data or unloaded World Partition cells. Does not save binary assets.");
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("export or properties"),true},{TEXT("object_path"),TEXT("string"),TEXT("Exact object path; export takes a top-level asset/world path and may load it, properties requires an already-loaded object (actor, component, subobject or asset)"),true}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Path; if (!P->TryGetStringField(TEXT("operation"), Op) || !P->TryGetStringField(TEXT("object_path"), Path) || Path.IsEmpty()) return FMCPToolResult::Error(TEXT("operation and object_path are required"));
		if (Op == TEXT("properties"))
		{
			UObject* Object = FindObject<UObject>(nullptr, *Path);
			if (!Object) return FMCPToolResult::Error(TEXT("Exact object path is not loaded; use a loaded actor/component/asset path"));
			return FMCPToolResult::Success(TEXT("Reflected properties; native unreflected values are outside coverage"), UnrealClaudeAssetText::DescribeObject(Object));
		}
		if (Op != TEXT("export")) return FMCPToolResult::Error(TEXT("Unknown operation; use export or properties"));
		// Same perimeter as the shared text service and manifest: mounted packages
		// physically inside the project. Checked before LoadObject so engine or
		// installed-plugin assets are neither loaded nor given a sidecar.
		if (!Path.StartsWith(TEXT("/")) || Path.Contains(TEXT(":"))) return FMCPToolResult::Error(TEXT("export requires a top-level asset object path such as /Game/Folder/Asset.Asset; use properties for actors and subobjects"));
		FString File, Relative, Error;
		if (!UnrealClaudeText::ProjectFile(FPackageName::ObjectPathToPackageName(Path), File, Relative, Error, true)) return FMCPToolResult::Error(Error);
		UObject* Object = LoadObject<UObject>(nullptr, *Path);
		if (Object && Object->GetOuter() != Object->GetOutermost()) return FMCPToolResult::Error(TEXT("export requires the package's top-level asset; use properties for subobjects"));
		auto Result = UnrealClaudeAssetText::Export(Object, Error);
		return Result ? FMCPToolResult::Success(TEXT("Readable asset snapshot written; see coverage field"), Result) : FMCPToolResult::Error(Error);
	}
};
