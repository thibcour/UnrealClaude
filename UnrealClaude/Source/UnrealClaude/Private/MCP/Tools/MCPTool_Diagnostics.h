// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "MCP/MCPBlueprintLoadContext.h"
#include "Verification/CrashReportParser.h"

class FMCPTool_Diagnostics : public FMCPToolBase
{
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("verification_diagnostics"); I.Description = TEXT("Compile a Blueprint and return structured compiler/node diagnostics, or read the newest project Saved/Crashes context without collecting minidumps or private machine fields. For C++ logs use get_cpp_diagnostics.");
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("blueprint_compile or last_crash"),true},{TEXT("blueprint_path"),TEXT("string"),TEXT("Required for blueprint_compile"),false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op; if (!P->TryGetStringField(TEXT("operation"), Op)) return FMCPToolResult::Error(TEXT("operation is required"));
		if (Op == TEXT("last_crash")) { FString Error; auto O = UnrealClaudeCrash::Last(Error); return O ? FMCPToolResult::Success(TEXT("Crash lookup complete; found=false means no context was available"), O) : FMCPToolResult::Error(Error); }
		if (Op != TEXT("blueprint_compile")) return FMCPToolResult::Error(TEXT("Unknown diagnostics operation"));
		FMCPBlueprintLoadContext C; if (auto E = C.LoadForQuery(P)) return E.GetValue();
		C.CompileResult = FBlueprintLoader::CompileBlueprintWithResult(C.Blueprint);
		auto R = C.CompileResult.bSuccess ? FMCPToolResult::Success(TEXT("Blueprint compiled")) : FMCPToolResult::Error(TEXT("Blueprint compilation failed"));
		R.Data = C.BuildResultJson(); return R;
	}
};
