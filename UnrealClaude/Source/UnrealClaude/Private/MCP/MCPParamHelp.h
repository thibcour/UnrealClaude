// Copyright Natali Caggiano. MIT license; fork additions.
// Parameter aliases and actionable error messages, applied to every tool by the
// registry. Nothing is renamed or removed: aliases only fill a missing canonical
// parameter, and an error is only enriched, never turned into a success.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "MCP/MCPToolRegistry.h"

namespace UnrealClaudeParamHelp
{
	inline bool Declares(const FMCPToolInfo& Info, const TCHAR* Name)
	{
		return Info.Parameters.ContainsByPredicate([Name](const FMCPToolParameter& P) { return P.Name == Name; });
	}
	inline FString GetString(const TSharedRef<FJsonObject>& Params, const TCHAR* Name)
	{
		FString Value; Params->TryGetStringField(Name, Value); return Value;
	}

	// "asset_path" is accepted everywhere a Blueprint/object path is expected, and the
	// historical names are accepted where "asset_path" is canonical.
	inline void ApplyAliases(const FMCPToolInfo& Info, const FString& ToolName, const TSharedRef<FJsonObject>& Params)
	{
		static const TCHAR* PathNames[] = { TEXT("asset_path"), TEXT("blueprint_path"), TEXT("object_path") };
		FString Given;
		for (const TCHAR* Name : PathNames) if (Given.IsEmpty()) Given = GetString(Params, Name);
		if (!Given.IsEmpty())
			for (const TCHAR* Name : PathNames)
				if (Declares(Info, Name) && !Params->HasField(Name)) Params->SetStringField(Name, Given);

		// blueprint create: asset_path "/Game/Folder/BP_Name" (or ".BP_Name") = package_path + blueprint_name.
		FString Operation = GetString(Params, TEXT("operation"));
		if (ToolName == TEXT("blueprint_modify") && Operation.Equals(TEXT("create"), ESearchCase::IgnoreCase) && !Given.IsEmpty()
			&& (!Params->HasField(TEXT("package_path")) || !Params->HasField(TEXT("blueprint_name"))))
		{
			FString Package = Given, Object;
			if (Package.Split(TEXT("."), &Package, &Object, ESearchCase::CaseSensitive, ESearchDir::FromEnd)) { }
			FString Folder, Name;
			if (Package.Split(TEXT("/"), &Folder, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && !Folder.IsEmpty() && !Name.IsEmpty())
			{
				if (!Params->HasField(TEXT("package_path"))) Params->SetStringField(TEXT("package_path"), Folder);
				if (!Params->HasField(TEXT("blueprint_name"))) Params->SetStringField(TEXT("blueprint_name"), Name);
			}
		}
	}

	// Turns "operation is required" / "Unknown operation" style errors into a French
	// message that names the missing parameter and its allowed values.
	inline void ExplainError(const FMCPToolInfo& Info, const TSharedRef<FJsonObject>& Params, FMCPToolResult& Result)
	{
		if (Result.bSuccess) return;
		const FString Lower = Result.Message.ToLower();
		if (Lower.Contains(TEXT("manquant")) || Lower.Contains(TEXT("inconnu"))) return; // already explained by the tool
		const bool bMissing = Lower.Contains(TEXT("required")) || Lower.Contains(TEXT("missing"));
		const bool bUnknownOp = Lower.Contains(TEXT("unknown")) && Lower.Contains(TEXT("operation"));
		if (!bMissing && !bUnknownOp) return;
		TArray<FString> Hints;
		for (const FMCPToolParameter& P : Info.Parameters)
		{
			const bool bAbsent = !Params->HasField(P.Name);
			if (bMissing && P.bRequired && bAbsent)
				Hints.Add(FString::Printf(TEXT("%s manquant%s : %s"), *P.Name, P.Name == TEXT("operation") ? TEXT("e") : TEXT(""), *P.Description.Left(300)));
			else if (bUnknownOp && P.Name == TEXT("operation") && !bAbsent)
				Hints.Add(FString::Printf(TEXT("operation « %s » inconnue ; valeurs possibles : %s"), *GetString(Params, TEXT("operation")), *P.Description.Left(300)));
		}
		if (!Hints.IsEmpty()) Result.Message = FString::Join(Hints, TEXT(" ; ")) + TEXT(" (") + Result.Message + TEXT(")");
	}
}
