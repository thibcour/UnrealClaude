// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/PlaySessionService.h"

class FMCPTool_PlaySession : public FMCPToolBase
{
public:
	explicit FMCPTool_PlaySession(TSharedRef<FPlaySessionService> InService) : Service(InService) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo Info;
		Info.Name = TEXT("play_session");
		Info.Description = TEXT("Start/stop Play In Editor, wait for real/simulated seconds or simulation ticks, and poll status. Mutating operations return request_id immediately. Poll operation=status with request_id until completed=true; accepted does not mean passed. Rendering-dependent PIE requires an editor viewport.");
		Info.Parameters = {
			FMCPToolParameter(TEXT("operation"), TEXT("string"), TEXT("start, stop, wait or status"), true),
			FMCPToolParameter(TEXT("request_id"), TEXT("string"), TEXT("Receipt to poll; omit for current PIE state and bounded request history"), false),
			FMCPToolParameter(TEXT("seconds"), TEXT("number"), TEXT("Seconds to wait, 0 to 3600"), false, TEXT("0")),
			FMCPToolParameter(TEXT("frames"), TEXT("number"), TEXT("Simulation ticks to wait, integer 0 to 1000000; positive delta only"), false, TEXT("0")),
			FMCPToolParameter(TEXT("time_mode"), TEXT("string"), TEXT("real (default) or simulation; frames always count simulation ticks"), false, TEXT("real")),
			FMCPToolParameter(TEXT("timeout_seconds"), TEXT("number"), TEXT("Real deadline, 1 to 3600 seconds"), false, TEXT("120"))
		};
		Info.Annotations = FMCPToolAnnotations::Modifying();
		return Info;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& Params) override
	{
		FString Operation, Error;
		if (!Params->TryGetStringField(TEXT("operation"), Operation)) return FMCPToolResult::Error(TEXT("Missing operation"));
		TSharedPtr<FJsonObject> Data;
		if (Operation == TEXT("status")) Data = Service->Status(ExtractOptionalString(Params, TEXT("request_id")), Error);
		else
		{
			const FString Mode = ExtractOptionalString(Params, TEXT("time_mode"), TEXT("real"));
			if (Mode != TEXT("real") && Mode != TEXT("simulation")) return FMCPToolResult::Error(TEXT("Invalid time_mode"));
			const double Frames = ExtractOptionalNumber<double>(Params, TEXT("frames"), 0);
			if (!FMath::IsFinite(Frames) || Frames < 0 || Frames > 1000000 || Frames != static_cast<double>(static_cast<int32>(Frames)))
				return FMCPToolResult::Error(TEXT("frames must be an integer from 0 to 1000000"));
			Data = Service->Request(Operation, ExtractOptionalNumber<double>(Params, TEXT("seconds"), 0),
				static_cast<int32>(Frames), Mode == TEXT("simulation"), ExtractOptionalNumber<double>(Params, TEXT("timeout_seconds"), 120), Error);
		}
		return Data.IsValid() ? FMCPToolResult::Success(TEXT("Inspect completed/status/passed; poll pending receipts"), Data) : FMCPToolResult::Error(Error);
	}
private:
	TSharedRef<FPlaySessionService> Service;
};
