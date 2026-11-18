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

	// Short reading (B2): what an AI needs to reason about a Blueprint, without pins'
	// defaults, reflected properties or layout. Nodes are numbered per graph (n0, n1...).
	static TSharedRef<FJsonObject> Summarize(const TSharedRef<FJsonObject>& S)
	{
		auto Out = MakeShared<FJsonObject>();
		FString Text;
		if (S->TryGetStringField(TEXT("object_path"), Text)) Out->SetStringField(TEXT("object_path"), Text);
		if (S->TryGetStringField(TEXT("parent_class"), Text)) Out->SetStringField(TEXT("parent_class"), Text);
		auto Short = [](const FString& Class) { FString C = Class; int32 Dot; if (C.FindLastChar(TEXT('.'), Dot)) C = C.Mid(Dot + 1); C.RemoveFromStart(TEXT("K2Node_")); return C; };
		auto Member = [](const TSharedPtr<FJsonObject>& Props) -> FString
		{
			if (!Props) return FString();
			for (const TCHAR* Key : { TEXT("FunctionReference"), TEXT("EventReference"), TEXT("VariableReference"), TEXT("CustomFunctionName") })
			{
				// Member references are exported as objects {MemberName, MemberParent...}.
				const TSharedPtr<FJsonObject>* Ref = nullptr; FString V;
				if (Props->TryGetObjectField(Key, Ref) && (*Ref)->TryGetStringField(TEXT("MemberName"), V) && !V.IsEmpty() && V != TEXT("None")) return V;
				if (!Props->TryGetStringField(Key, V) || V == TEXT("None")) continue;
				int32 Start = V.Find(TEXT("MemberName=\""));
				if (Start != INDEX_NONE) { Start += 12; const int32 End = V.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start); if (End > Start) return V.Mid(Start, End - Start); }
				if (!V.IsEmpty() && !V.Contains(TEXT("("))) return V;
			}
			return FString();
		};
		TArray<TSharedPtr<FJsonValue>> Vars;
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (S->TryGetArrayField(TEXT("variables"), A))
			for (const auto& V : *A)
			{
				const TSharedPtr<FJsonObject> VO = V->AsObject(); if (!VO) continue;
				FString Name, Type; VO->TryGetStringField(TEXT("name"), Name);
				const TSharedPtr<FJsonObject>* T = nullptr;
				if (VO->TryGetObjectField(TEXT("type"), T)) (*T)->TryGetStringField(TEXT("category"), Type); else VO->TryGetStringField(TEXT("type"), Type);
				Vars.Add(MakeShared<FJsonValueString>(Type.IsEmpty() ? Name : Name + TEXT(":") + Type));
			}
		Out->SetArrayField(TEXT("variables"), Vars);
		TArray<TSharedPtr<FJsonValue>> Graphs;
		if (S->TryGetArrayField(TEXT("graphs"), A))
			for (const auto& G : *A)
			{
				const TSharedPtr<FJsonObject> GO = G->AsObject(); if (!GO) continue;
				auto GOut = MakeShared<FJsonObject>(); FString Name; GO->TryGetStringField(TEXT("name"), Name); GOut->SetStringField(TEXT("name"), Name);
				TMap<FString, FString> NodeLabel, PinName; TArray<TSharedPtr<FJsonValue>> Nodes, Links;
				const TArray<TSharedPtr<FJsonValue>>* N = nullptr;
				if (GO->TryGetArrayField(TEXT("nodes"), N))
				{
					for (int32 I = 0; I < N->Num(); ++I)
					{
						const TSharedPtr<FJsonObject> NO = (*N)[I]->AsObject(); if (!NO) continue;
						FString Id, Class; NO->TryGetStringField(TEXT("id"), Id); NO->TryGetStringField(TEXT("class"), Class);
						const TSharedPtr<FJsonObject>* Props = nullptr; NO->TryGetObjectField(TEXT("properties"), Props);
						const FString M = Member(Props ? *Props : nullptr);
						const FString Label = FString::Printf(TEXT("n%d"), I);
						NodeLabel.Add(Id, Label);
						Nodes.Add(MakeShared<FJsonValueString>(Label + TEXT(" ") + Short(Class) + (M.IsEmpty() ? FString() : TEXT(" ") + M)));
						const TArray<TSharedPtr<FJsonValue>>* Pins = nullptr;
						if (NO->TryGetArrayField(TEXT("pins"), Pins))
							for (const auto& Pin : *Pins) { const auto PO = Pin->AsObject(); FString PId, PName; if (PO && PO->TryGetStringField(TEXT("id"), PId) && PO->TryGetStringField(TEXT("name"), PName)) PinName.Add(Id + TEXT(":") + PId, Label + TEXT(".") + PName); }
					}
					for (int32 I = 0; I < N->Num(); ++I)
					{
						const TSharedPtr<FJsonObject> NO = (*N)[I]->AsObject(); if (!NO) continue;
						FString Id; NO->TryGetStringField(TEXT("id"), Id);
						const TArray<TSharedPtr<FJsonValue>>* Pins = nullptr;
						if (!NO->TryGetArrayField(TEXT("pins"), Pins)) continue;
						for (const auto& Pin : *Pins)
						{
							const auto PO = Pin->AsObject(); FString Dir, PName; if (!PO) continue;
							PO->TryGetStringField(TEXT("direction"), Dir); PO->TryGetStringField(TEXT("name"), PName);
							if (!Dir.Equals(TEXT("output"), ESearchCase::IgnoreCase)) continue;
							const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
							if (!PO->TryGetArrayField(TEXT("links"), L)) continue;
							for (const auto& Link : *L) { const FString* To = PinName.Find(Link->AsString()); Links.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("n%d.%s -> %s"), I, *PName, To ? **To : *Link->AsString()))); }
						}
					}
				}
				GOut->SetArrayField(TEXT("nodes"), Nodes); GOut->SetArrayField(TEXT("links"), Links);
				Graphs.Add(MakeShared<FJsonValueObject>(GOut));
			}
		Out->SetArrayField(TEXT("graphs"), Graphs);
		Out->SetStringField(TEXT("more"), TEXT("detail:\"complet\" for pins, defaults and reflected properties"));
		return Out;
	}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("blueprint_text"); I.Description = TEXT("Export/read a deterministic adjacent Blueprint JSON, including unsaved source. No automatic binary save. manifest/export_all refresh the saved asset/map inventory in project content mounts. Level scripts use the level exporter.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("export, read, manifest, export_all"), true}, {TEXT("asset_path"), TEXT("string"), TEXT("Blueprint object path under /Game; required for export/read"), false},
			{TEXT("detail"), TEXT("string"), TEXT("read/export: court (default: variables, graphs, nodes, links) or complet (full snapshot)"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Path, Error; if (!P->TryGetStringField(TEXT("operation"), Op)) return FMCPToolResult::Error(TEXT("operation is required"));
		if (Op != TEXT("export") && Op != TEXT("read") && Op != TEXT("manifest") && Op != TEXT("export_all"))
			return FMCPToolResult::Error(FString::Printf(TEXT("operation « %s » inconnue : export, read, manifest ou export_all (Unknown operation)"), *Op));
		TSharedPtr<FJsonObject> O;
		if (Op == TEXT("manifest") || Op == TEXT("export_all")) O = Service->Manifest(Op == TEXT("export_all"), Error);
		else
		{
			if (!P->TryGetStringField(TEXT("asset_path"), Path) || !Path.StartsWith(TEXT("/"))) return FMCPToolResult::Error(TEXT("asset_path manquant : chemin du Blueprint dans le projet, ex. /Game/Dossier/BP_Nom.BP_Nom (Provide a mounted Blueprint object path inside the project)"));
			if (Op == TEXT("export"))
			{
				O = Service->Export(LoadObject<UBlueprint>(nullptr, *Path), Error);
				FString Detail = TEXT("court"); P->TryGetStringField(TEXT("detail"), Detail);
				const bool bFull = Detail.Equals(TEXT("complet"), ESearchCase::IgnoreCase) || Detail.Equals(TEXT("full"), ESearchCase::IgnoreCase);
				const TSharedPtr<FJsonObject>* AssetInfo = nullptr;
				if (O && !bFull && O->TryGetObjectField(TEXT("asset"), AssetInfo) && O->HasField(TEXT("graphs")))
				{
					// Short form (B2): the adjacent file holds the full text; the reply says where and what.
					auto Brief = MakeShared<FJsonObject>(); FString S;
					Brief->SetStringField(TEXT("file"), (*AssetInfo)->GetStringField(TEXT("file")) + TEXT(".json"));
					Brief->SetObjectField(TEXT("asset"), *AssetInfo);
					if (O->TryGetStringField(TEXT("snapshot_state"), S)) Brief->SetStringField(TEXT("snapshot_state"), S);
					Brief->SetObjectField(TEXT("summary"), Summarize(O.ToSharedRef()));
					Brief->SetStringField(TEXT("detail"), TEXT("court"));
					O = Brief;
				}
			}
			else if (Op == TEXT("read"))
			{
				FString File, Relative;
				if (!UnrealClaudeText::ProjectFile(FPackageName::ObjectPathToPackageName(Path), File, Relative, Error, true)) return FMCPToolResult::Error(Error);
				File += TEXT(".json"); const int64 Size = IFileManager::Get().FileSize(*File);
				if (Size < 0 || Size > 16 * 1024 * 1024) return FMCPToolResult::Error(TEXT("Fichier texte absent ou trop gros : lancer d'abord operation export pour ce Blueprint (Missing or oversized sidecar)"));
				FString Text;
				if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O)) return FMCPToolResult::Error(TEXT("Invalid sidecar JSON"));
				FString Hash; const bool bBinaryExists=IFileManager::Get().FileExists(*File.LeftChop(5));
				if (bBinaryExists && !UnrealClaudeText::HashFile(File.LeftChop(5), Hash, Error)) return FMCPToolResult::Error(Error);
				const TSharedPtr<FJsonObject>* Asset = nullptr; FString Stored, State;
				const bool Bound = bBinaryExists && O->TryGetObjectField(TEXT("asset"), Asset) && (*Asset)->TryGetStringField(TEXT("hash"), Stored) && Stored == Hash;
				O->TryGetStringField(TEXT("snapshot_state"), State);
				FString Detail = TEXT("court"); P->TryGetStringField(TEXT("detail"), Detail);
				const bool bFull = Detail.Equals(TEXT("complet"), ESearchCase::IgnoreCase) || Detail.Equals(TEXT("full"), ESearchCase::IgnoreCase);
				auto Read = MakeShared<FJsonObject>();
				if (bFull) Read->SetObjectField(TEXT("snapshot"), O); else Read->SetObjectField(TEXT("summary"), Summarize(O.ToSharedRef()));
				Read->SetStringField(TEXT("detail"), bFull ? TEXT("complet") : TEXT("court"));
				Read->SetStringField(TEXT("snapshot_state"), State);
				Read->SetBoolField(TEXT("matches_binary"), Bound); Read->SetBoolField(TEXT("saved_snapshot"), State == TEXT("saved")); O = Read;
			}
			else return FMCPToolResult::Error(TEXT("Unknown operation"));
		}
		return O ? FMCPToolResult::Success(TEXT("Blueprint text operation completed"), O) : FMCPToolResult::Error(Error);
	}
};
