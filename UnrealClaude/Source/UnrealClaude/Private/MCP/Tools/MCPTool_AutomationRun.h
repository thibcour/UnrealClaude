// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/AutomationRunService.h"

class FMCPTool_AutomationRun : public FMCPToolBase
{
public:
	explicit FMCPTool_AutomationRun(TSharedRef<FAutomationRunService> InService) : Service(InService) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo Info;
		Info.Name = TEXT("automation_run");
		Info.Description = TEXT("Discover and run Automation tests in the current editor. Start returns request_id; poll status until completed=true, then inspect passed and per-test results. No test or incomplete results fail. Does not stop another user's Automation run. PIE lifecycle must be idle.");
		Info.Parameters = {
			FMCPToolParameter(TEXT("operation"), TEXT("string"), TEXT("start, status or cancel"), true),
			FMCPToolParameter(TEXT("prefix"), TEXT("string"), TEXT("Literal full test-name prefix to discover, maximum 1000 matches"), false),
			FMCPToolParameter(TEXT("request_id"), TEXT("string"), TEXT("Receipt for status/cancel"), false),
			FMCPToolParameter(TEXT("expected_tests"), TEXT("array"), TEXT("Full test names that must be discovered and completed"), false),
			FMCPToolParameter(TEXT("timeout_seconds"), TEXT("number"), TEXT("Real deadline, 1 to 3600 seconds"), false, TEXT("300"))
		};
		Info.Annotations = FMCPToolAnnotations::Modifying();
		return Info;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& Params) override
	{
		const FString Op = ExtractOptionalString(Params, TEXT("operation"));
		const FString Id = ExtractOptionalString(Params, TEXT("request_id"));
		FString Error;
		TSharedPtr<FJsonObject> Result;
		if (Op == TEXT("status")) Result = Service->Status(Id, Error);
		else if (Op == TEXT("cancel")) Result = Service->Cancel(Id, Error);
		else if (Op == TEXT("start"))
		{
			TArray<FString> Expected;
			if (Params->HasField(TEXT("expected_tests")))
			{
				const TArray<TSharedPtr<FJsonValue>>* Items;
				if (!Params->TryGetArrayField(TEXT("expected_tests"), Items)) return FMCPToolResult::Error(TEXT("expected_tests must be an array"));
				for (const auto& Value : *Items)
				{
					FString Name;
					if (!Value->TryGetString(Name) || Name.IsEmpty()) return FMCPToolResult::Error(TEXT("expected_tests must contain nonempty strings"));
					Expected.AddUnique(Name);
				}
			}
			Result = Service->Start(ExtractOptionalString(Params, TEXT("prefix")), Expected,
				ExtractOptionalNumber<double>(Params, TEXT("timeout_seconds"), 300), Error);
		}
		else return FMCPToolResult::Error(TEXT("operation must be start, status or cancel"));
		return Result.IsValid() ? FMCPToolResult::Success(TEXT("Inspect completed/status/passed; accepted is not a test result"), Result) : FMCPToolResult::Error(Error);
	}
private:
	TSharedRef<FAutomationRunService> Service;
};
