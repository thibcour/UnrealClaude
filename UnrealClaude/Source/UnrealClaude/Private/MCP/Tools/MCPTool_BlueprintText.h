// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/BlueprintTextService.h"
#include "Verification/TextExportCommon.h"
#include "Engine/Blueprint.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"

class FMCPTool_BlueprintText : public FMCPToolBase
{
	TSharedRef<FBlueprintTextService> Service;
public:
	explicit FMCPTool_BlueprintText(TSharedRef<FBlueprintTextService> In) : Service(In) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("blueprint_text"); I.Description = TEXT("Export/read a deterministic adjacent Blueprint JSON, including unsaved source. No automatic binary save. manifest/export_all refresh the saved asset/map inventory in project content mounts. Level scripts use the level exporter.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("export, read, manifest, export_all"), true}, {TEXT("asset_path"), TEXT("string"), TEXT("Blueprint object path under /Game; required for export/read"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Path, Error; if (!P->TryGetStringField(TEXT("operation"), Op)) return FMCPToolResult::Error(TEXT("operation is required"));
		TSharedPtr<FJsonObject> O;
		if (Op == TEXT("manifest") || Op == TEXT("export_all")) O = Service->Manifest(Op == TEXT("export_all"), Error);
		else
		{
			if (!P->TryGetStringField(TEXT("asset_path"), Path) || !Path.StartsWith(TEXT("/"))) return FMCPToolResult::Error(TEXT("Provide a mounted Blueprint object path inside the project"));
			if (Op == TEXT("export")) O = Service->Export(LoadObject<UBlueprint>(nullptr, *Path), Error);
			else if (Op == TEXT("read"))
			{
				FString File, Relative;
				if (!UnrealClaudeText::ProjectFile(FPackageName::ObjectPathToPackageName(Path), File, Relative, Error, true)) return FMCPToolResult::Error(Error);
				File += TEXT(".json"); const int64 Size = IFileManager::Get().FileSize(*File);
				if (Size < 0 || Size > 16 * 1024 * 1024) return FMCPToolResult::Error(TEXT("Missing or oversized sidecar"));
				FString Text;
				if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O)) return FMCPToolResult::Error(TEXT("Invalid sidecar JSON"));
				FString Hash; const bool bBinaryExists=IFileManager::Get().FileExists(*File.LeftChop(5));
				if (bBinaryExists && !UnrealClaudeText::HashFile(File.LeftChop(5), Hash, Error)) return FMCPToolResult::Error(Error);
				const TSharedPtr<FJsonObject>* Asset = nullptr; FString Stored, State;
				const bool Bound = bBinaryExists && O->TryGetObjectField(TEXT("asset"), Asset) && (*Asset)->TryGetStringField(TEXT("hash"), Stored) && Stored == Hash;
				O->TryGetStringField(TEXT("snapshot_state"), State);
				auto Read = MakeShared<FJsonObject>(); Read->SetObjectField(TEXT("snapshot"), O); Read->SetBoolField(TEXT("matches_binary"), Bound); Read->SetBoolField(TEXT("saved_snapshot"), State == TEXT("saved")); O = Read;
			}
			else return FMCPToolResult::Error(TEXT("Unknown operation"));
		}
		return O ? FMCPToolResult::Success(TEXT("Blueprint text operation completed"), O) : FMCPToolResult::Error(Error);
	}
};
