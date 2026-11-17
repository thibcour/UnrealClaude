// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/LogBufferService.h"

class FMCPTool_ReadLog : public FMCPToolBase
{
public:
	explicit FMCPTool_ReadLog(TSharedRef<FLogBufferService> InBuffer) : Buffer(InBuffer) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo Info;
		Info.Name = TEXT("read_log");
		Info.Description = TEXT("Read new structured log entries from a bounded thread-safe buffer. Supply returned session_id and next_cursor on the next poll. Reports dropped entries and truncated messages explicitly. Existing get_output_log is unchanged.");
		Info.Parameters = {
			FMCPToolParameter(TEXT("cursor"), TEXT("number"), TEXT("Exclusive cursor from a previous read, integer >= 0"), false, TEXT("0")),
			FMCPToolParameter(TEXT("session_id"), TEXT("string"), TEXT("Session returned by the previous read"), false),
			FMCPToolParameter(TEXT("limit"), TEXT("number"), TEXT("Maximum returned entries, integer 1 to 1000"), false, TEXT("100")),
			FMCPToolParameter(TEXT("filter"), TEXT("string"), TEXT("Optional message/category text filter"), false)
		};
		Info.Annotations = FMCPToolAnnotations::ReadOnly();
		return Info;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& Params) override
	{
		const double Cursor = ExtractOptionalNumber<double>(Params, TEXT("cursor"), 0);
		const double Limit = ExtractOptionalNumber<double>(Params, TEXT("limit"), 100);
		if (!FMath::IsFinite(Cursor) || Cursor < 0 || Cursor > 9007199254740991.0 || Cursor != static_cast<double>(static_cast<uint64>(Cursor)))
			return FMCPToolResult::Error(TEXT("Invalid log cursor"));
		if (!FMath::IsFinite(Limit) || Limit < 1 || Limit > 1000 || Limit != static_cast<int32>(Limit))
			return FMCPToolResult::Error(TEXT("limit must be an integer from 1 to 1000"));
		FString Error;
		const auto Data = Buffer->Read(static_cast<uint64>(Cursor), static_cast<int32>(Limit),
			ExtractOptionalString(Params, TEXT("filter")), ExtractOptionalString(Params, TEXT("session_id")), Error);
		return Data.IsValid() ? FMCPToolResult::Success(TEXT("Log entries read"), Data) : FMCPToolResult::Error(Error);
	}
private:
	TSharedRef<FLogBufferService> Buffer;
};
