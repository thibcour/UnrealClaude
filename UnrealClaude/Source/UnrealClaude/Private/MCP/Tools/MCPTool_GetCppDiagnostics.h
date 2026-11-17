// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/CppDiagnosticParser.h"

class FMCPTool_GetCppDiagnostics : public FMCPToolBase
{
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo Info;
		Info.Name = TEXT("get_cpp_diagnostics");
		Info.Description = TEXT("Extract C++ compiler diagnostics from supplied build log text. Returns file, line, column, severity, code and message. Does not compile or execute scripts. Empty diagnostics do not prove a successful build.");
		Info.Parameters = {
			FMCPToolParameter(TEXT("log_text"), TEXT("string"), TEXT("Compiler log text, maximum 2 Mi characters"), true),
			FMCPToolParameter(TEXT("max_diagnostics"), TEXT("number"), TEXT("Maximum returned entries, 1 to 1000"), false, TEXT("1000"))
		};
		Info.Annotations = FMCPToolAnnotations::ReadOnly();
		return Info;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& Params) override
	{
		FString Text;
		if (!Params->TryGetStringField(TEXT("log_text"), Text))
			return FMCPToolResult::Error(TEXT("Missing required string parameter: log_text"));
		if (Text.Len() > 2 * 1024 * 1024)
			return FMCPToolResult::Error(TEXT("log_text exceeds 2 Mi characters; provide a smaller excerpt"));
		const int32 Limit = ExtractOptionalNumber<int32>(Params, TEXT("max_diagnostics"), 1000);
		if (Limit < 1 || Limit > 1000)
			return FMCPToolResult::Error(TEXT("max_diagnostics must be between 1 and 1000"));
		return FMCPToolResult::Success(TEXT("Log parsed; build status must be checked separately"),
			UnrealClaudeDiagnostics::ParseCppLog(Text, Limit));
	}
};
