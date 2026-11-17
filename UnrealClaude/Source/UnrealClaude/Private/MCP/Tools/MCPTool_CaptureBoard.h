// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/CaptureBoardService.h"
class FMCPTool_CaptureBoard : public FMCPToolBase
{
	TSharedRef<FCaptureBoardService> Service;
public:
	explicit FMCPTool_CaptureBoard(TSharedRef<FCaptureBoardService> In) : Service(In) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("capture_board"); I.Description = TEXT("Start/status/cancel an asynchronous PNG camera board. Views contain position [x,y,z], target [x,y,z], fov degrees. Transient scene camera; user camera unchanged. Outputs PNG and manifest in Saved/UnrealClaude/Captures. Requires real rendering; no ray tracing dependency.");
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("start, status, cancel"),true},{TEXT("request_id"),TEXT("string"),TEXT("Required for status/cancel"),false},{TEXT("views"),TEXT("array"),TEXT("1..16 camera views"),false},{TEXT("width"),TEXT("number"),TEXT("64..4096 pixels; default 1920"),false},{TEXT("height"),TEXT("number"),TEXT("64..4096 pixels; default 1080"),false},{TEXT("warmup_frames"),TEXT("number"),TEXT("1..240 capture frames per view; default 8"),false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Id, Error; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("request_id"), Id); TSharedPtr<FJsonObject> O;
		if (Op == TEXT("start")) O = Service->Start(P, Error);
		else if (Op == TEXT("status")) O = Service->Status(Id, Error);
		else if (Op == TEXT("cancel")) O = Service->Cancel(Id, Error);
		else Error = TEXT("operation must be start/status/cancel");
		return O ? FMCPToolResult::Success(TEXT("Poll request_id until completed; inspect passed and image paths"), O) : FMCPToolResult::Error(Error);
	}
};
