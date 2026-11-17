// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/BenchmarkService.h"
class FMCPTool_Benchmark : public FMCPToolBase
{
	TSharedRef<FBenchmarkService> Service;
public:
	explicit FMCPTool_Benchmark(TSharedRef<FBenchmarkService> In) : Service(In) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("benchmark_scene"); I.Description = TEXT("Start/status/cancel an asynchronous editor PIE benchmark of an already-open reference map. Starts/stops only its own PIE. Frame median/p95/p99/worst, CPU busy, available GPU timing and RHI triangle/draw aggregates with explicit coverage. Raw samples saved in report directory. Not a packaged-game performance guarantee.");
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("start, status, cancel"),true},{TEXT("request_id"),TEXT("string"),TEXT("Required for status/cancel"),false},{TEXT("map"),TEXT("string"),TEXT("Already-open /Game map package, required for start"),false},{TEXT("seconds"),TEXT("number"),TEXT("1..120 measured real seconds; default 20"),false},{TEXT("warmup_seconds"),TEXT("number"),TEXT("1..30; default 5"),false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Id, Map, Error; P->TryGetStringField(TEXT("operation"),Op); P->TryGetStringField(TEXT("request_id"),Id); P->TryGetStringField(TEXT("map"),Map);
		TSharedPtr<FJsonObject> O;
		if (Op == TEXT("start")) { double Seconds = 20, Warmup = 5; P->TryGetNumberField(TEXT("seconds"),Seconds); P->TryGetNumberField(TEXT("warmup_seconds"),Warmup); O = Service->Start(Map,Seconds,Warmup,Error); }
		else if (Op == TEXT("status")) O = Service->Status(Id,Error);
		else if (Op == TEXT("cancel")) O = Service->Cancel(Id,Error);
		else Error = TEXT("operation must be start/status/cancel");
		return O ? FMCPToolResult::Success(TEXT("Poll request_id; inspect completed, passed and counter coverage"),O) : FMCPToolResult::Error(Error);
	}
};
