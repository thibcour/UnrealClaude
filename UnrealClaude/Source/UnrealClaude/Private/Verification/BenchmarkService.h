// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "VerificationActivity.h"
#include "Verification/RHICounterSampler.h"
class UWorld;
class FBenchmarkService
{
public:
	explicit FBenchmarkService(TSharedRef<FVerificationActivity> In);
	~FBenchmarkService();
	TSharedPtr<FJsonObject> Start(const FString& Map, double Seconds, double WarmupSeconds, FString& Error);
	TSharedPtr<FJsonObject> Status(const FString& Id, FString& Error) const;
	TSharedPtr<FJsonObject> Cancel(const FString& Id, FString& Error);
	static TSharedRef<FJsonObject> Statistics(TArray<double> Samples);
private:
	// Presents/BusySumMs are accumulated on the render thread at each Slate window
	// present and folded into Frame* once per game frame by the render command.
	struct FRenderSample { FCriticalSection Mutex; double RenderMs = 0, GpuMs = 0; uint64 Sequence = 0;
		uint64 Presents = 0, FramePresents = 0; double BusySumMs = 0, FrameBusySumMs = 0; };
	void Frame();
	void BindPresents();
	void UnbindPresents();
	FDelegateHandle PresentHandle;
	TArray<double> RenderSumTimes, PresentCounts, PrimitiveCounts;
	void Finish(const FString& State, const FString& Message);
	void Complete();
	TSharedRef<FVerificationActivity> Activity;
	TSharedRef<FRenderSample, ESPMode::ThreadSafe> Render;
	TWeakObjectPtr<UWorld> World;
	FDelegateHandle FrameHandle;
	TSharedPtr<FJsonObject> Result;
	TArray<double> Frames, GameTimes, RenderTimes, GpuTimes;
	TArray<double> TriangleCounts, DrawCounts;
	FRHICounterSampler RHICounters;
	FString Id, MapName, Phase, Directory, FinalState, FinalMessage;
	double Started = 0, WarmupStarted = 0, SamplingStarted = 0, LastFrame = 0, Duration = 0, Warmup = 0, StopDeadline = 0;
	uint64 LastRenderSequence = 0;
	bool bOwnPIE = false, bRunning = false;
};
