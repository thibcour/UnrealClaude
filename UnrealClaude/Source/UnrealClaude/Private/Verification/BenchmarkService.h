// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "VerificationActivity.h"
#include "Verification/RHICounterSampler.h"
#ifndef UCPERF_NAMESPACE
#define UCPERF_NAMESPACE UCPerfEditor // also set by the Build.cs; kept here for shared-PCH builds
#endif
#include "Verification/UCPerfCore.h"
#include "Scalability.h"
class UWorld;

// Options of one editor measurement (lot 15). Defaults keep the historical call
// (seconds, warmup) valid; width/height default to 1920 x 1080 in a PIE window.
struct FBenchmarkOptions
{
	FString Map;
	double Seconds = 20, Warmup = 5;
	int32 Runs = 1;
	int32 Width = 1920, Height = 1080;
	int32 Quality = -1; // -1 = leave the current scalability unchanged
	UCPERF_NAMESPACE::FCameraPath Path;
	bool bStatUnit = false;
};

class FBenchmarkService
{
public:
	explicit FBenchmarkService(TSharedRef<FVerificationActivity> In);
	~FBenchmarkService();
	TSharedPtr<FJsonObject> Start(const FString& Map, double Seconds, double WarmupSeconds, FString& Error);
	TSharedPtr<FJsonObject> Start(const FBenchmarkOptions& Options, FString& Error);
	TSharedPtr<FJsonObject> Status(const FString& Id, FString& Error) const;
	TSharedPtr<FJsonObject> Cancel(const FString& Id, FString& Error);
	// Report file of a finished editor request kept in this editor session.
	FString ReportOf(const FString& RequestId) const { const FString* F = Reports.Find(RequestId); return F ? *F : FString(); }
	static TSharedRef<FJsonObject> Statistics(TArray<double> Samples);
private:
	// Presents/BusySumMs are accumulated on the render thread at each Slate window
	// present and folded into Frame* once per game frame by the render command.
	struct FRenderSample { FCriticalSection Mutex; double RenderMs = 0, GpuMs = 0; uint64 Sequence = 0;
		uint64 Presents = 0, FramePresents = 0; double BusySumMs = 0, FrameBusySumMs = 0; };
	void Frame();
	void BindPresents();
	void UnbindPresents();
	void BeginMeasuredWorld();
	FDelegateHandle PresentHandle;
	void Finish(const FString& State, const FString& Message);
	void Complete();
	void RestoreQuality();
	TSharedRef<FVerificationActivity> Activity;
	TSharedRef<FRenderSample, ESPMode::ThreadSafe> Render;
	TWeakObjectPtr<UWorld> World;
	FDelegateHandle FrameHandle;
	TSharedPtr<FJsonObject> Result;
	TArray<UCPERF_NAMESPACE::FPerfFrame> Records;
	UCPERF_NAMESPACE::FMemoryTracker Memory;
	UCPERF_NAMESPACE::FCameraDriver Camera;
	UCPERF_NAMESPACE::FWarmupGate Gate;
	FBenchmarkOptions Options;
	FRHICounterSampler RHICounters;
	TMap<FString, FString> Reports;
	Scalability::FQualityLevels PreviousQuality;
	FString Id, MapName, Phase, Directory, FinalState, FinalMessage;
	double Started = 0, WarmupStarted = 0, SamplingStarted = 0, RunStarted = 0, LastFrame = 0, StopDeadline = 0;
	int32 Run = 0, ResizeAttempts = 0;
	FIntPoint ResizeCorrection = FIntPoint::ZeroValue; double LastResize = 0;
	uint64 LastRenderSequence = 0;
	bool bOwnPIE = false, bRunning = false, bQualityChanged = false, bStatUnitShown = false, bCameraActive = false;
};
