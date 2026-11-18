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
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("export or properties"),true},{TEXT("object_path"),TEXT("string"),TEXT("Exact object path; export takes a top-level asset/world path and may load it, properties requires an already-loaded object (actor, component, subobject or asset)"),true},
			{TEXT("detail"),TEXT("string"),TEXT("court (default: changed properties / file path and counts) or complet"),false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Path; if (!P->TryGetStringField(TEXT("operation"), Op) || !P->TryGetStringField(TEXT("object_path"), Path) || Path.IsEmpty()) return FMCPToolResult::Error(TEXT("operation and object_path are required"));
		FString Detail = TEXT("court"); P->TryGetStringField(TEXT("detail"), Detail);
		const bool bFull = Detail.Equals(TEXT("complet"), ESearchCase::IgnoreCase) || Detail.Equals(TEXT("full"), ESearchCase::IgnoreCase);
		if (Op == TEXT("properties"))
		{
			UObject* Object = FindObject<UObject>(nullptr, *Path);
			if (!Object) return FMCPToolResult::Error(TEXT("Exact object path is not loaded; use a loaded actor/component/asset path"));
			TSharedRef<FJsonObject> All = UnrealClaudeAssetText::DescribeObject(Object);
			if (bFull) return FMCPToolResult::Success(TEXT("Reflected properties; native unreflected values are outside coverage"), All);
			// Short form (B2): only values that differ from the class defaults.
			const TSharedRef<FJsonObject> Defaults = UnrealClaudeText::Properties(Object->GetClass()->GetDefaultObject());
			const TSharedPtr<FJsonObject>* Props = nullptr; All->TryGetObjectField(TEXT("properties"), Props);
			auto Changed = MakeShared<FJsonObject>(); int32 Total = 0;
			if (Props)
				for (const auto& Pair : (*Props)->Values)
				{
					++Total;
					const FString Key(*Pair.Key);
					// TryGetField: the Values key type differs between engine versions.
					const TSharedPtr<FJsonValue> Default = Defaults->TryGetField(Key);
					auto Text = [](const TSharedPtr<FJsonValue>& V) { auto W = MakeShared<FJsonObject>(); W->SetField(TEXT("v"), V); return UnrealClaudeText::Canonical(W); };
					if (!Default || Text(Default) != Text(Pair.Value)) Changed->SetField(Key, Pair.Value);
				}
			All->SetObjectField(TEXT("properties"), Changed);
			All->SetNumberField(TEXT("properties_total"), Total);
			All->SetStringField(TEXT("more"), TEXT("Only values different from the class defaults; detail:\"complet\" for all"));
			return FMCPToolResult::Success(TEXT("Changed reflected properties (detail court)"), All);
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
		if (!Result) return FMCPToolResult::Error(Error);
		if (!bFull)
		{
			// Short form (B2): the file is written in full; the reply only says where and what.
			const TSharedPtr<FJsonObject>* Snapshot = nullptr;
			if (Result->TryGetObjectField(TEXT("snapshot"), Snapshot))
			{
				auto Brief = MakeShared<FJsonObject>(); FString S;
				for (const TCHAR* Key : { TEXT("schema"), TEXT("object_path"), TEXT("class"), TEXT("snapshot_state"), TEXT("coverage") })
					if ((*Snapshot)->TryGetStringField(Key, S)) Brief->SetStringField(Key, S);
				const TSharedPtr<FJsonObject>* AssetInfo = nullptr;
				if ((*Snapshot)->TryGetObjectField(TEXT("asset"), AssetInfo)) Brief->SetObjectField(TEXT("asset"), *AssetInfo);
				const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
				if ((*Snapshot)->TryGetArrayField(TEXT("subobjects"), Arr)) Brief->SetNumberField(TEXT("subobjects"), Arr->Num());
				if ((*Snapshot)->TryGetArrayField(TEXT("levels"), Arr))
				{
					int32 Actors = 0; for (const auto& L : *Arr) { const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (L->AsObject()->TryGetArrayField(TEXT("actors"), A)) Actors += A->Num(); }
					Brief->SetNumberField(TEXT("levels"), Arr->Num()); Brief->SetNumberField(TEXT("actors"), Actors);
				}
				Result->SetObjectField(TEXT("snapshot"), Brief);
				Result->SetStringField(TEXT("more"), TEXT("Full text is in the written file; detail:\"complet\" returns it inline"));
			}
		}
		return FMCPToolResult::Success(TEXT("Readable asset snapshot written; see coverage field"), Result);
	}
};
