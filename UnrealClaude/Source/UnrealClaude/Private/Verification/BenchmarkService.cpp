// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/BenchmarkService.h"
#include "Verification/TextExportCommon.h"
#include "Editor.h"
#include "Engine/World.h"
#include "LevelEditorSubsystem.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "PlayInEditorDataTypes.h"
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
#include "Framework/Docking/TabManager.h"
#include "Widgets/SWindow.h"

using namespace UCPERF_NAMESPACE;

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
		RestoreQuality();
		if (bOwnPIE && GEditor && Phase==TEXT("starting")) GEditor->CancelRequestPlaySession();
		if (bOwnPIE && GEditor && World.IsValid() && GEditor->PlayWorld == World.Get())
			if (auto* E = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()) E->EditorRequestEndPlay();
	}
	// Queued render callbacks retain only Render, never this service or a UObject.
}
TSharedRef<FJsonObject> FBenchmarkService::Statistics(TArray<double> Samples) { return UCPERF_NAMESPACE::Statistics(MoveTemp(Samples)); }

TSharedPtr<FJsonObject> FBenchmarkService::Start(const FString& Map, double Seconds, double WarmupSeconds, FString& Error)
{
	FBenchmarkOptions O; O.Map = Map; O.Seconds = Seconds; O.Warmup = WarmupSeconds; return Start(O, Error);
}
TSharedPtr<FJsonObject> FBenchmarkService::Start(const FBenchmarkOptions& In, FString& Error)
{
	if (!GEditor || !GDynamicRHI || GUsingNullRHI) { Error = TEXT("Benchmark requires the editor and a real RHI"); return nullptr; }
	if (GEditor->IsPlaySessionRequestQueued()) {Error=TEXT("Another PIE start is already queued");return nullptr;}
	if (bRunning || Activity->bAutomationBusy || Activity->bPIELifecycleBusy || Activity->bRenderMeasurementBusy) { Error = TEXT("Another verification/render operation is active"); return nullptr; }
	if (!FMath::IsFinite(In.Seconds) || In.Seconds < 1 || In.Seconds > 120 || !FMath::IsFinite(In.Warmup) || In.Warmup < 1 || In.Warmup > 30) { Error = TEXT("seconds must be 1..120 and warmup_seconds 1..30"); return nullptr; }
	if (In.Runs < 1 || In.Runs > 10) { Error = TEXT("runs must be 1..10"); return nullptr; }
	if (In.Width < 320 || In.Width > 7680 || In.Height < 240 || In.Height > 4320) { Error = TEXT("width 320..7680 and height 240..4320"); return nullptr; }
	UWorld* Current = nullptr; if (GEditor->PlayWorld) Current = GEditor->PlayWorld; else Current = GEditor->GetEditorWorldContext().World();
	if (!Current || UWorld::RemovePIEPrefix(Current->GetOutermost()->GetName()) != In.Map) { Error = TEXT("Open the requested reference /Game map first (open_level); unsaved levels are never discarded implicitly"); return nullptr; }
	Options = In; MapName = In.Map; Started = FPlatformTime::Seconds(); World.Reset();
	Records.Reset(); Memory.Close(); Memory = FMemoryTracker(); LastRenderSequence = 0; ResizeAttempts = 0; ResizeCorrection = FIntPoint::ZeroValue; LastResize = 0; SamplingStarted = RunStarted = LastFrame = 0; Run = 0;
	bQualityChanged = bStatUnitShown = bCameraActive = false;
	Id = FGuid::NewGuid().ToString(EGuidFormats::Digits); Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Benchmarks") / Id);
	Result = MakeShared<FJsonObject>(); Result->SetStringField(TEXT("request_id"),Id); Result->SetStringField(TEXT("status"), TEXT("starting")); Result->SetBoolField(TEXT("completed"),false); Result->SetField(TEXT("passed"),MakeShared<FJsonValueNull>());
	Result->SetStringField(TEXT("target"), TEXT("editor"));
	Result->SetStringField(TEXT("map"),In.Map); Result->SetStringField(TEXT("engine"),FEngineVersion::Current().ToString()); Result->SetNumberField(TEXT("seconds_requested"),In.Seconds); Result->SetNumberField(TEXT("warmup_seconds"),In.Warmup);
	Result->SetStringField(TEXT("scope"),TEXT("Editor process end-frame wall intervals while PIE runs. CPU game/render busy times and GPU timestamps are asynchronous engine counters, not an exact per-frame paired trace. Editor, other viewports, VSync, frame caps, shader/streaming activity and instrumentation overhead affect results. Not equivalent to a packaged benchmark (use target:\"package\")."));
	Result->SetObjectField(TEXT("render_settings"),RenderSettings());
	// Quality: applied before PIE, read back, restored when the measurement ends.
	auto Quality = MakeShared<FJsonObject>(); Quality->SetStringField(TEXT("requested"), In.Quality >= 0 ? QualityName(In.Quality) : TEXT("inchangée"));
	if (In.Quality >= 0) { PreviousQuality = Scalability::GetQualityLevels(); bQualityChanged = true; ApplyQuality(In.Quality); }
	Result->SetObjectField(TEXT("quality"), Quality);
	Phase = TEXT("starting"); bOwnPIE = !GEditor->PlayWorld; bRunning = Activity->bRenderMeasurementBusy = true;
	if (bOwnPIE)
	{
		// A PIE window of the requested client size (no target viewport = new window).
		FRequestPlaySessionParams Params;
		ULevelEditorPlaySettings* Settings = DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
		Settings->NewWindowWidth = In.Width; Settings->NewWindowHeight = In.Height; Settings->CenterNewWindow = true;
		Settings->LastExecutedPlayModeType = PlayMode_InEditorFloating; // a window of its own, never the level viewport
		Params.EditorPlaySettings = Settings;
		GEditor->RequestPlaySession(Params);
	}
	else Result->SetStringField(TEXT("resolution_note"), TEXT("Une partie (PIE) lancée par un autre outil était déjà ouverte : sa fenêtre est mesurée telle quelle, la taille demandée n'est pas appliquée."));
	return Result;
}
void FBenchmarkService::RestoreQuality()
{
	if (bQualityChanged) { Scalability::SetQualityLevels(PreviousQuality, true); bQualityChanged = false; }
}
void FBenchmarkService::BeginMeasuredWorld()
{
	RHICounters.Start();
	{ FScopeLock Lock(&Render->Mutex); Render->Presents = 0; Render->BusySumMs = 0; Render->FramePresents = 0; Render->FrameBusySumMs = 0; }
	BindPresents();
	Memory.Open();
	if (FViewport* V = GameViewport())
	{
		const FIntPoint Size = V->GetSizeXY();
		Result->GetObjectField(TEXT("render_settings"))->SetNumberField(TEXT("viewport_width"),Size.X);
		Result->GetObjectField(TEXT("render_settings"))->SetNumberField(TEXT("viewport_height"),Size.Y);
	}
	if (Options.Path.IsSet())
	{
		FString Error;
		if (!Camera.Begin(World.Get(), Error)) { Finish(TEXT("failed"), Error); return; }
		bCameraActive = true; FVector P; FRotator R; int32 S; Options.Path.Evaluate(0, P, R, S); Camera.Apply(P, R);
	}
	if (Options.bStatUnit && GEngine && GEngine->GameViewport)
	{
		const FStatUnitData* Unit = GEngine->GameViewport->GetStatUnitData();
		if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit"))) { GEngine->GameViewport->ConsoleCommand(TEXT("stat unit")); bStatUnitShown = true; }
		if (!Unit) Result->SetStringField(TEXT("stat_unit_note"), TEXT("stat unit data unavailable on this viewport"));
	}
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
		WarmupStarted = Now; Gate.Begin(Now); Phase = TEXT("warmup"); Result->SetStringField(TEXT("status"), Phase);
		BeginMeasuredWorld(); if (!bRunning || Phase != TEXT("warmup")) return;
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
		// The PIE window can open at a cached size: correct the tool's own window by the
		// measured difference (up to 3 times); the size obtained is read back afterwards.
		if (bOwnPIE && ResizeAttempts < 3 && Now - LastResize > 0.3 && GEngine && GEngine->GameViewport && GameViewport())
			if (TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow())
				if (Window != FGlobalTabmanager::Get()->GetRootWindow())
				{
					const FIntPoint Got = GameViewport()->GetSizeXY();
					if (Got.X != Options.Width || Got.Y != Options.Height)
					{
						// SWindow::Resize takes the CLIENT size; any remaining difference (DPI,
						// borders) is added as a correction on the next attempt.
						ResizeCorrection += FIntPoint(Options.Width - Got.X, Options.Height - Got.Y) * (ResizeAttempts > 0 ? 1 : 0);
						Window->Resize(FVector2D(Options.Width + ResizeCorrection.X, Options.Height + ResizeCorrection.Y));
						++ResizeAttempts; LastResize = Now; Result->SetNumberField(TEXT("pie_window_resizes"), ResizeAttempts);
					}
				}
		if (!Gate.Tick(Now, Options.Warmup)) return;
		SamplingStarted = RunStarted = LastFrame = Now; Phase = TEXT("sampling"); Result->SetStringField(TEXT("status"), Phase);
		Result->SetObjectField(TEXT("warmup"), Gate.Report(Now, Options.Warmup));
		Result->SetObjectField(TEXT("window"), WindowFacts());
		{
			// Frame ceiling: UEditorEngine::GetMaxTickRate clamps the editor loop (PIE included)
			// to SmoothedFrameRateRange when frame smoothing is off (120 Hz in BaseEngine.ini).
			double Hz = 0; FString Source; EngineFrameCap(Hz, Source);
			if (Hz <= 0 && !GEditor->bSmoothFrameRate && GEditor->SmoothedFrameRateRange.HasUpperBound())
			{ Hz = GEditor->SmoothedFrameRateRange.GetUpperBoundValue(); Source = FString::Printf(TEXT("éditeur : SmoothedFrameRateRange, %g i/s au plus (UEditorEngine::GetMaxTickRate, partie comprise)"), Hz); }
			SetFrameCap(Result.ToSharedRef(), Hz, Source);
		}
		CheckResolution(Result.ToSharedRef(), Options.Width, Options.Height);
		Result->GetObjectField(TEXT("quality"))->SetObjectField(TEXT("applied"), ReadQuality());
		return;
	}
	FPerfFrame F; F.Time = Now - SamplingStarted; F.FrameMs = (Now-LastFrame)*1000; F.Run = Run; LastFrame = Now;
	if (GGameThreadTime > 0) F.GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	F.bForeground = FPlatformApplicationMisc::IsThisApplicationForeground(); F.bThrottled = GEditor->ShouldThrottleCPUUsage();
	FRHICounterSample Counters;
	if (RHICounters.Sample(Counters))
	{
		if (Counters.bTriangles) F.Triangles = Counters.Triangles;
		if (Counters.bDrawCalls) F.DrawCalls = Counters.DrawCalls;
		if (Counters.bPrimitives) F.Primitives = Counters.Primitives;
	}
	{
		FScopeLock Lock(&Render->Mutex);
		if (Render->Sequence > LastRenderSequence)
		{
			LastRenderSequence = Render->Sequence;
			if (Render->RenderMs > 0) F.RenderMs = Render->RenderMs;
			if (Render->GpuMs > 0) F.GpuMs = Render->GpuMs;
			F.Presents = static_cast<double>(Render->FramePresents);
			if (Render->FramePresents > 0) F.RenderSumMs = Render->FrameBusySumMs;
		}
	}
	if (Options.bStatUnit && GEngine && GEngine->GameViewport)
		if (const FStatUnitData* U = GEngine->GameViewport->GetStatUnitData())
		{ F.UnitFrameMs = U->RawFrameTime; F.UnitGameMs = U->RawGameThreadTime; F.UnitRenderMs = U->RawRenderThreadTime; F.UnitGpuMs = U->RawGPUFrameTime[0]; }
	const double RunFraction = (Now - RunStarted) / Options.Seconds;
	if (bCameraActive) { FRotator R; Options.Path.Evaluate(RunFraction, F.Camera, R, F.Segment); Camera.Apply(F.Camera, R); }
	Memory.Sample();
	Records.Add(F);
	if (Records.Num() > 120000) { Finish(TEXT("failed"),TEXT("Sample limit exceeded")); return; }
	if (Now - RunStarted >= Options.Seconds)
	{
		if (++Run >= Options.Runs) { Finish(TEXT("completed"),TEXT("Benchmark duration sampled")); return; }
		RunStarted = Now; // next run starts at once; the camera path restarts
	}
}
void FBenchmarkService::Finish(const FString& State, const FString& Message)
{
	if (bOwnPIE && GEditor && Phase==TEXT("starting"))
	{
		GEditor->CancelRequestPlaySession();
		if (GEditor->PlayWorld && UWorld::RemovePIEPrefix(GEditor->PlayWorld->GetOutermost()->GetName())==MapName) World=GEditor->PlayWorld;
	}
	FinalState = State; FinalMessage = Message;
	const int32 Measured = FMath::Clamp(Run + (State == TEXT("completed") ? 0 : 1), 1, Options.Runs);
	FillReport(Result.ToSharedRef(), Records, State == TEXT("completed") ? Options.Runs : Measured, Options.Seconds, Options.Path.IsSet() ? &Options.Path : nullptr);
	if (!Result->GetObjectField(TEXT("triangles"))->GetBoolField(TEXT("available")) && Result->GetObjectField(TEXT("primitives"))->GetBoolField(TEXT("available")))
		Result->GetObjectField(TEXT("triangles"))->SetStringField(TEXT("reason"),TEXT("This engine publishes RHI primitives of all types (STAT_RHIPrimitives: triangles, lines and points together) and no triangle-only counter; see primitives"));
	Result->SetObjectField(TEXT("memory"), Memory.Report()); Memory.Close();
	if (bCameraActive) { Camera.End(); bCameraActive = false; }
	if (bStatUnitShown && GEngine && GEngine->GameViewport) GEngine->GameViewport->ConsoleCommand(TEXT("stat unit"));
	bStatUnitShown = false;
	UnbindPresents();
	Result->SetStringField(TEXT("render_counter_note"),TEXT("cpu_render_busy_ms is GRenderThreadTime read once per frame (stat unit value); in 5.7.4 and 5.8.4 it covers only the interval since the previous window present. cpu_render_busy_sum_ms sums it over every Slate window present of the frame (render-thread busy time across the frame, idle excluded, shifted by one present). Neither includes parallel render workers or the RHI thread."));
	Result->SetStringField(TEXT("counter_limit"),RHICounters.Coverage());
	Result->SetNumberField(TEXT("seconds_measured"),SamplingStarted>0 ? FMath::Max(0.,LastFrame-SamplingStarted) : 0.);
	RHICounters.Stop();
	if (State == TEXT("completed") && Records.IsEmpty()) { FinalState = TEXT("failed"); FinalMessage = TEXT("No frame samples"); }
	if (bOwnPIE && GEditor && World.IsValid() && GEditor->PlayWorld == World.Get())
	{
		if (auto* E = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()) { Phase = TEXT("stopping"); Result->SetStringField(TEXT("status"),Phase); StopDeadline = FPlatformTime::Seconds()+10; E->EditorRequestEndPlay(); return; }
	}
	Complete();
}
void FBenchmarkService::Complete()
{
	bRunning = false; Activity->bRenderMeasurementBusy = false;
	RestoreQuality();
	Result->SetStringField(TEXT("status"),FinalState); Result->SetStringField(TEXT("message"),FinalMessage); Result->SetBoolField(TEXT("completed"),true); Result->SetBoolField(TEXT("passed"),FinalState == TEXT("completed"));
	auto Raw=MakeShared<FJsonObject>(); Raw->SetNumberField(TEXT("schema_version"),2); Raw->SetBoolField(TEXT("samples_are_paired"),false);
	Raw->SetStringField(TEXT("scope"),Result->GetStringField(TEXT("scope"))); Raw->SetStringField(TEXT("counter_limit"),RHICounters.Coverage());
	auto Series=[&](const TCHAR* Name, double FPerfFrame::* Field) { TArray<TSharedPtr<FJsonValue>> Rows; for (double V : Column(Records, [Field](const FPerfFrame& F) { return F.*Field; })) Rows.Add(MakeShared<FJsonValueNumber>(V)); Raw->SetArrayField(Name,Rows); };
	Series(TEXT("frame_ms"),&FPerfFrame::FrameMs); Series(TEXT("cpu_game_busy_ms"),&FPerfFrame::GameMs); Series(TEXT("cpu_render_busy_ms"),&FPerfFrame::RenderMs); Series(TEXT("gpu_ms"),&FPerfFrame::GpuMs);
	Series(TEXT("triangles"),&FPerfFrame::Triangles); Series(TEXT("draw_calls"),&FPerfFrame::DrawCalls);
	Series(TEXT("cpu_render_busy_sum_ms"),&FPerfFrame::RenderSumMs); Series(TEXT("presents_per_frame"),&FPerfFrame::Presents);
	Series(TEXT("primitives"),&FPerfFrame::Primitives);
	FString RawError; const FString RawFile=Directory / TEXT("samples.json");
	if (!UnrealClaudeText::Write(RawFile,Raw,RawError)) {Result->SetStringField(TEXT("status"),TEXT("failed"));Result->SetBoolField(TEXT("passed"),false);Result->SetStringField(TEXT("message"),RawError);}
	else Result->SetStringField(TEXT("raw_samples_file"),RawFile);
	const FString File = Directory / TEXT("result.json"); Result->SetStringField(TEXT("report"),File); FString Error;
	if (!UnrealClaudeText::Write(File,Result.ToSharedRef(),Error)) { Result->SetStringField(TEXT("status"),TEXT("failed")); Result->SetBoolField(TEXT("passed"),false); Result->SetStringField(TEXT("message"),Error); }
	else Reports.Add(Id, File);
}
TSharedPtr<FJsonObject> FBenchmarkService::Status(const FString& RequestId, FString& Error) const
{
	if (RequestId != Id || !Result) { Error = TEXT("Unknown benchmark request_id; only latest retained"); return nullptr; } return Result;
}
TSharedPtr<FJsonObject> FBenchmarkService::Cancel(const FString& RequestId, FString& Error)
{
	auto O = Status(RequestId,Error); if (O && bRunning && Phase != TEXT("stopping")) Finish(TEXT("cancelled"),TEXT("Benchmark cancelled")); return O;
}
