// Copyright Natali Caggiano. MIT license; fork additions (lot 15).
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformProcess.h"
#include "VerificationActivity.h"

// Launches a packaged build of THIS project with -GameBench, waits for its report
// and returns it. Only an executable named after the current project is accepted
// (never an arbitrary program); only arguments built here are passed. Stops only
// the process it started. While it runs, other render measurements are refused.
struct FPackagedBenchRequest
{
	FString Executable, Map, Quality, PathFile;
	double Seconds = 20, Warmup = 5, Timeout = 0; int32 Runs = 1, Width = 1920, Height = 1080, GraphicsAdapter = -1;
	bool bFullscreen = false, bStatUnit = false;
};

class FPackagedBenchRunner
{
public:
	explicit FPackagedBenchRunner(TSharedRef<FVerificationActivity> In) : Activity(In) {}
	~FPackagedBenchRunner();
	TSharedPtr<FJsonObject> Start(const FPackagedBenchRequest& Request, FString& Error);
	TSharedPtr<FJsonObject> Status(const FString& Id, FString& Error);
	TSharedPtr<FJsonObject> Cancel(const FString& Id, FString& Error);
	bool Owns(const FString& Id) const { return Id == CurrentId || Reports.Contains(Id); }
	FString ReportOf(const FString& RequestId) const { const FString* F = Reports.Find(RequestId); return F ? *F : FString(); }
	static bool ValidateExecutable(const FString& Exe, FString& Error);
private:
	void Poll();
	TSharedRef<FVerificationActivity> Activity;
	FProcHandle Process; uint32 Pid = 0;
	FString CurrentId, ReportFile; double Started = 0, Deadline = 0; bool bRunning = false;
	TSharedPtr<FJsonObject> Result;
	TMap<FString, FString> Reports;
};
