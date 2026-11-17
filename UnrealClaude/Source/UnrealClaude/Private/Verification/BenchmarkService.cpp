// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/BenchmarkService.h"
#include "Verification/TextExportCommon.h"
#include "Editor.h"
#include "Engine/World.h"
#include "LevelEditorSubsystem.h"
#include "Misc/CoreDelegates.h"
#include "Misc/ScopeLock.h"
#include "Misc/Paths.h"
#include "Misc/EngineVersion.h"
#include "HAL/PlatformTime.h"
#include "RenderingThread.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "RHICommandList.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

// UE 5.7.4 SlateRHIRenderer::PresentWindow_RenderThread sets GRenderThreadTime to
// "time since the previous window present, minus render-thread idle since then"
// (one static timestamp shared by every window). With several windows presented
// per frame, the single value read once per frame (what stat unit shows) covers
// only the last slice. Summing the value over every present of a frame covers the
// whole render-thread frame. The callback runs on the render thread at the start of
// a present, so it adds the value computed by the previous present; the series is
// shifted by one present but sums the same intervals.
void FBenchmarkService::BindPresents()
{
	if (PresentHandle.IsValid() || !FSlateApplication::IsInitialized()) return;
	FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
	if (!Renderer) return;
	const auto Counter = Render;
	// Second parameter: const FTextureRHIRef& in 5.7, ISlateViewportProvider& in 5.8;
	// unused here, so a generic parameter keeps one source for both engines.
	PresentHandle = Renderer->OnBackBufferReadyToPresent().AddLambda([Counter](SWindow&, const auto&)
	{
		FScopeLock Lock(&Counter->Mutex); ++Counter->Presents; Counter->BusySumMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
	});
}
void FBenchmarkService::UnbindPresents()
{
	if (!PresentHandle.IsValid()) return;
	if (FSlateApplication::IsInitialized())
		if (FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer()) Renderer->OnBackBufferReadyToPresent().Remove(PresentHandle);
	PresentHandle.Reset();
}

FBenchmarkService::FBenchmarkService(TSharedRef<FVerificationActivity> In) : Activity(In), Render(MakeShared<FRenderSample, ESPMode::ThreadSafe>())
{
	FrameHandle = FCoreDelegates::OnEndFrame.AddRaw(this, &FBenchmarkService::Frame);
}
FBenchmarkService::~FBenchmarkService()
{
	FCoreDelegates::OnEndFrame.Remove(FrameHandle);
	UnbindPresents();
	RHICounters.Stop();
	if (bRunning)
	{
		Activity->bRenderMeasurementBusy = false;
		if (bOwnPIE && GEditor && Phase==TEXT("starting")) GEditor->CancelRequestPlaySession();
		if (bOwnPIE && GEditor && World.IsValid() && GEditor->PlayWorld == World.Get())
			if (auto* E = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()) E->EditorRequestEndPlay();
	}
	// Queued render callbacks retain only Render, never this service or a UObject.
}
TSharedRef<FJsonObject> FBenchmarkService::Statistics(TArray<double> Samples)
{
	Samples.RemoveAll([](double S) { return !FMath::IsFinite(S) || S < 0; }); Samples.Sort();
	auto O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("count"), Samples.Num());
	if (Samples.IsEmpty()) { O->SetBoolField(TEXT("available"), false); return O; }
	O->SetBoolField(TEXT("available"), true);
	auto P = [&](double Q) { const double Index = (Samples.Num()-1)*Q; const int32 Low = static_cast<int32>(Index); const int32 High = FMath::Min(Low+1,Samples.Num()-1); return FMath::Lerp(Samples[Low],Samples[High],Index-Low); };
	O->SetNumberField(TEXT("median"), P(.5)); O->SetNumberField(TEXT("p95"), P(.95)); O->SetNumberField(TEXT("p99"), P(.99)); O->SetNumberField(TEXT("worst"), Samples.Last());
	O->SetStringField(TEXT("percentile_method"), TEXT("R7 linear interpolation")); return O;
}
TSharedPtr<FJsonObject> FBenchmarkService::Start(const FString& Map, double Seconds, double WarmupSeconds, FString& Error)
{
	if (!GEditor || !GDynamicRHI || GUsingNullRHI) { Error = TEXT("Benchmark requires the editor and a real RHI"); return nullptr; }
	if (GEditor->IsPlaySessionRequestQueued()) {Error=TEXT("Another PIE start is already queued");return nullptr;}
	if (bRunning || Activity->bAutomationBusy || Activity->bPIELifecycleBusy || Activity->bRenderMeasurementBusy) { Error = TEXT("Another verification/render operation is active"); return nullptr; }
	if (!FMath::IsFinite(Seconds) || Seconds < 1 || Seconds > 120 || !FMath::IsFinite(WarmupSeconds) || WarmupSeconds < 1 || WarmupSeconds > 30) { Error = TEXT("seconds must be 1..120 and warmup_seconds 1..30"); return nullptr; }
	UWorld* Current = nullptr; if (GEditor->PlayWorld) Current = GEditor->PlayWorld; else Current = GEditor->GetEditorWorldContext().World();
	if (!Current || UWorld::RemovePIEPrefix(Current->GetOutermost()->GetName()) != Map) { Error = TEXT("Open the requested reference /Game map first (open_level); unsaved levels are never discarded implicitly"); return nullptr; }
	auto* E = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>(); if (!E) { Error = TEXT("LevelEditor subsystem unavailable"); return nullptr; }
	MapName = Map; Duration = Seconds; Warmup = WarmupSeconds; Started = FPlatformTime::Seconds(); World.Reset();
	Frames.Reset(); GameTimes.Reset(); RenderTimes.Reset(); GpuTimes.Reset(); LastRenderSequence = 0;
	RenderSumTimes.Reset(); PresentCounts.Reset(); PrimitiveCounts.Reset();
	TriangleCounts.Reset(); DrawCounts.Reset(); SamplingStarted=LastFrame=0;
	Id = FGuid::NewGuid().ToString(EGuidFormats::Digits); Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Benchmarks") / Id);
	Result = MakeShared<FJsonObject>(); Result->SetStringField(TEXT("request_id"),Id); Result->SetStringField(TEXT("status"), TEXT("starting")); Result->SetBoolField(TEXT("completed"),false); Result->SetField(TEXT("passed"),MakeShared<FJsonValueNull>());
	Result->SetStringField(TEXT("map"),Map); Result->SetStringField(TEXT("engine"),FEngineVersion::Current().ToString()); Result->SetNumberField(TEXT("seconds_requested"),Duration); Result->SetNumberField(TEXT("warmup_seconds"),Warmup);
	Result->SetStringField(TEXT("scope"),TEXT("Editor process end-frame wall intervals while PIE runs. CPU game/render busy times and GPU timestamps are asynchronous engine counters, not an exact per-frame paired trace. Editor, other viewports, VSync, frame caps, shader/streaming activity and instrumentation overhead affect results. Not equivalent to a packaged benchmark."));
	auto Settings=MakeShared<FJsonObject>();
	for (const TCHAR* Name : {TEXT("r.VSync"),TEXT("t.MaxFPS"),TEXT("r.ScreenPercentage")})
		if (const IConsoleVariable* V=IConsoleManager::Get().FindConsoleVariable(Name)) Settings->SetNumberField(Name,V->GetFloat());
	Settings->SetStringField(TEXT("rhi"),GDynamicRHI->GetName()); Settings->SetStringField(TEXT("adapter"),GRHIAdapterName);
	Result->SetObjectField(TEXT("render_settings"),Settings);
	Phase = TEXT("starting"); bOwnPIE = !GEditor->PlayWorld; bRunning = Activity->bRenderMeasurementBusy = true;
	if (bOwnPIE) E->EditorRequestBeginPlay(); return Result;
}
void FBenchmarkService::Frame()
{
	if (!bRunning) return;
	const double Now = FPlatformTime::Seconds();
	if (!GEditor) { Finish(TEXT("failed"),TEXT("Editor disappeared")); return; }
	if (Phase == TEXT("stopping"))
	{
		if (!GEditor->PlayWorld) Complete();
		else if (Now > StopDeadline) { FinalState = TEXT("failed"); FinalMessage = TEXT("Owned PIE did not stop within ten seconds"); Complete(); }
		return;
	}
	if (Phase == TEXT("starting"))
	{
		if (!GEditor->PlayWorld) { if (Now-Started > 30) Finish(TEXT("failed"),TEXT("PIE did not start within 30 seconds")); return; }
		World = GEditor->PlayWorld;
		if (UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) != MapName) { Finish(TEXT("failed"),TEXT("PIE started in a different map")); return; }
		WarmupStarted = Now; Phase = TEXT("warmup"); Result->SetStringField(TEXT("status"), Phase);
		RHICounters.Start();
		{ FScopeLock Lock(&Render->Mutex); Render->Presents = 0; Render->BusySumMs = 0; Render->FramePresents = 0; Render->FrameBusySumMs = 0; }
		BindPresents();
		if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
		{
			const FIntPoint Size=GEngine->GameViewport->Viewport->GetSizeXY();
			Result->GetObjectField(TEXT("render_settings"))->SetNumberField(TEXT("viewport_width"),Size.X);
			Result->GetObjectField(TEXT("render_settings"))->SetNumberField(TEXT("viewport_height"),Size.Y);
		}
	}
	if (!World.IsValid() || GEditor->PlayWorld != World.Get()) { Finish(TEXT("failed"),TEXT("PIE stopped or changed during benchmark")); return; }
	const auto Counter = Render;
	ENQUEUE_RENDER_COMMAND(UnrealClaudeBenchmarkCounters)([Counter](FRHICommandListImmediate& RHICmdList)
	{
		FScopeLock Lock(&Counter->Mutex); Counter->RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime); Counter->GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); ++Counter->Sequence;
		Counter->FramePresents = Counter->Presents; Counter->FrameBusySumMs = Counter->BusySumMs; Counter->Presents = 0; Counter->BusySumMs = 0;
	});
	if (Phase == TEXT("warmup"))
	{
		if (Now-WarmupStarted < Warmup) return;
		SamplingStarted = LastFrame = Now; Phase = TEXT("sampling"); Result->SetStringField(TEXT("status"), Phase); return;
	}
	Frames.Add((Now-LastFrame)*1000); LastFrame = Now;
	if (GGameThreadTime > 0) GameTimes.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
	FRHICounterSample Counters;
	if (RHICounters.Sample(Counters))
	{
		if (Counters.bTriangles) TriangleCounts.Add(Counters.Triangles);
		if (Counters.bDrawCalls) DrawCounts.Add(Counters.DrawCalls);
		if (Counters.bPrimitives) PrimitiveCounts.Add(Counters.Primitives);
	}
	{
		FScopeLock Lock(&Render->Mutex);
		if (Render->Sequence > LastRenderSequence)
		{
			LastRenderSequence = Render->Sequence;
			if (Render->RenderMs > 0) RenderTimes.Add(Render->RenderMs);
			if (Render->GpuMs > 0) GpuTimes.Add(Render->GpuMs);
			PresentCounts.Add(static_cast<double>(Render->FramePresents));
			if (Render->FramePresents > 0) RenderSumTimes.Add(Render->FrameBusySumMs);
		}
	}
	if (Frames.Num() > 120000) { Finish(TEXT("failed"),TEXT("Sample limit exceeded")); return; }
	if (Now-SamplingStarted >= Duration) Finish(TEXT("completed"),TEXT("Benchmark duration sampled"));
}
void FBenchmarkService::Finish(const FString& State, const FString& Message)
{
	if (bOwnPIE && GEditor && Phase==TEXT("starting"))
	{
		GEditor->CancelRequestPlaySession();
		if (GEditor->PlayWorld && UWorld::RemovePIEPrefix(GEditor->PlayWorld->GetOutermost()->GetName())==MapName) World=GEditor->PlayWorld;
	}
	FinalState = State; FinalMessage = Message;
	Result->SetObjectField(TEXT("frame_ms"), Statistics(Frames)); Result->SetObjectField(TEXT("cpu_game_busy_ms"),Statistics(GameTimes)); Result->SetObjectField(TEXT("cpu_render_busy_ms"),Statistics(RenderTimes)); Result->SetObjectField(TEXT("gpu_ms"),Statistics(GpuTimes));
	Result->SetObjectField(TEXT("triangles"),Statistics(TriangleCounts)); Result->SetObjectField(TEXT("draw_calls"),Statistics(DrawCounts));
	Result->SetObjectField(TEXT("primitives"),Statistics(PrimitiveCounts));
	if (TriangleCounts.IsEmpty() && !PrimitiveCounts.IsEmpty())
		Result->GetObjectField(TEXT("triangles"))->SetStringField(TEXT("reason"),TEXT("This engine publishes RHI primitives of all types (STAT_RHIPrimitives: triangles, lines and points together) and no triangle-only counter; see primitives"));
	UnbindPresents();
	Result->SetObjectField(TEXT("cpu_render_busy_sum_ms"),Statistics(RenderSumTimes)); Result->SetObjectField(TEXT("presents_per_frame"),Statistics(PresentCounts));
	Result->SetStringField(TEXT("render_counter_note"),TEXT("cpu_render_busy_ms is GRenderThreadTime read once per frame (stat unit value); in 5.7.4 and 5.8.4 it covers only the interval since the previous window present. cpu_render_busy_sum_ms sums it over every Slate window present of the frame (render-thread busy time across the frame, idle excluded, shifted by one present). Neither includes parallel render workers or the RHI thread."));
	Result->SetStringField(TEXT("counter_limit"),RHICounters.Coverage());
	Result->SetNumberField(TEXT("seconds_measured"),SamplingStarted>0 ? FMath::Max(0.,LastFrame-SamplingStarted) : 0.);
	RHICounters.Stop();
	if (State == TEXT("completed") && Frames.IsEmpty()) { FinalState = TEXT("failed"); FinalMessage = TEXT("No frame samples"); }
	if (bOwnPIE && GEditor && World.IsValid() && GEditor->PlayWorld == World.Get())
	{
		if (auto* E = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()) { Phase = TEXT("stopping"); Result->SetStringField(TEXT("status"),Phase); StopDeadline = FPlatformTime::Seconds()+10; E->EditorRequestEndPlay(); return; }
	}
	Complete();
}
void FBenchmarkService::Complete()
{
	bRunning = false; Activity->bRenderMeasurementBusy = false;
	Result->SetStringField(TEXT("status"),FinalState); Result->SetStringField(TEXT("message"),FinalMessage); Result->SetBoolField(TEXT("completed"),true); Result->SetBoolField(TEXT("passed"),FinalState == TEXT("completed"));
	auto Raw=MakeShared<FJsonObject>(); Raw->SetNumberField(TEXT("schema_version"),1); Raw->SetBoolField(TEXT("samples_are_paired"),false);
	Raw->SetStringField(TEXT("scope"),Result->GetStringField(TEXT("scope"))); Raw->SetStringField(TEXT("counter_limit"),RHICounters.Coverage());
	auto Series=[&](const TCHAR* Name,const TArray<double>& Values) {TArray<TSharedPtr<FJsonValue>> Rows; Rows.Reserve(Values.Num()); for(double V:Values) Rows.Add(MakeShared<FJsonValueNumber>(V)); Raw->SetArrayField(Name,Rows);};
	Series(TEXT("frame_ms"),Frames); Series(TEXT("cpu_game_busy_ms"),GameTimes); Series(TEXT("cpu_render_busy_ms"),RenderTimes); Series(TEXT("gpu_ms"),GpuTimes);
	Series(TEXT("triangles"),TriangleCounts); Series(TEXT("draw_calls"),DrawCounts);
	Series(TEXT("cpu_render_busy_sum_ms"),RenderSumTimes); Series(TEXT("presents_per_frame"),PresentCounts);
	Series(TEXT("primitives"),PrimitiveCounts);
	FString RawError; const FString RawFile=Directory / TEXT("samples.json");
	if (!UnrealClaudeText::Write(RawFile,Raw,RawError)) {Result->SetStringField(TEXT("status"),TEXT("failed"));Result->SetBoolField(TEXT("passed"),false);Result->SetStringField(TEXT("message"),RawError);}
	else Result->SetStringField(TEXT("raw_samples_file"),RawFile);
	const FString File = Directory / TEXT("result.json"); Result->SetStringField(TEXT("report"),File); FString Error;
	if (!UnrealClaudeText::Write(File,Result.ToSharedRef(),Error)) { Result->SetStringField(TEXT("status"),TEXT("failed")); Result->SetBoolField(TEXT("passed"),false); Result->SetStringField(TEXT("message"),Error); }
}
TSharedPtr<FJsonObject> FBenchmarkService::Status(const FString& RequestId, FString& Error) const
{
	if (RequestId != Id || !Result) { Error = TEXT("Unknown benchmark request_id; only latest retained"); return nullptr; } return Result;
}
TSharedPtr<FJsonObject> FBenchmarkService::Cancel(const FString& RequestId, FString& Error)
{
	auto O = Status(RequestId,Error); if (O && bRunning && Phase != TEXT("stopping")) Finish(TEXT("cancelled"),TEXT("Benchmark cancelled")); return O;
}
