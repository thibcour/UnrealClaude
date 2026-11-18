// Copyright Natali Caggiano. MIT license; fork additions (lot 15).
#include "GameBenchSubsystem.h"
#ifndef UCPERF_NAMESPACE
#define UCPERF_NAMESPACE UCPerfGame // also set by the Build.cs; kept here for shared-PCH builds
#endif
#include "UCPerfCore.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/DefaultValueHelper.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CoreDelegates.h"
#include "Misc/EngineVersion.h"
#include "Misc/App.h"
#include "Misc/ScopeLock.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

using namespace UCPERF_NAMESPACE;

struct UGameBenchSubsystem::FState
{
	struct FRender { FCriticalSection Mutex; double RenderMs = 0, GpuMs = 0; uint64 Sequence = 0; };
	TSharedRef<FRender, ESPMode::ThreadSafe> Render = MakeShared<FRender, ESPMode::ThreadSafe>();
	double Seconds = 20, Warmup = 5, Timeout = 600; int32 Runs = 1, Quality = -1;
	FString ReportFile, Error, Phase = TEXT("waiting_world"), Map;
	FCameraPath Path; FCameraDriver Camera; FMemoryTracker Memory; FWarmupGate Gate; bool bStatUnit = false, bStatUnitShown = false, bCamera = false;
	TArray<FPerfFrame> Records; TSharedPtr<FJsonObject> Report;
	Scalability::FQualityLevels PreviousQuality; bool bQualityChanged = false;
	double Start = 0, WarmupStarted = 0, SamplingStarted = 0, RunStarted = 0, LastFrame = 0; int32 Run = 0; uint64 LastSequence = 0; bool bFinished = false;
};

bool UGameBenchSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	FString Requested; return FParse::Value(FCommandLine::Get(), TEXT("GameBench="), Requested);
#endif
}

void UGameBenchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	State = MakeShared<FState>(); FState& S = *State; S.Start = FPlatformTime::Seconds();
	const TCHAR* Cmd = FCommandLine::Get(); FString Text;
	auto Number = [&](const TCHAR* Key, double& Out, double Lo, double Hi, const TCHAR* Message)
	{
		if (FParse::Value(Cmd, Key, Text) && (!FDefaultValueHelper::ParseDouble(Text, Out) || !FMath::IsFinite(Out) || Out < Lo || Out > Hi)) S.Error = Message;
	};
	Number(TEXT("GameBench="), S.Seconds, 1, 120, TEXT("GameBench doit valoir 1 à 120 secondes par passage"));
	Number(TEXT("GameBenchWarmup="), S.Warmup, 1, 30, TEXT("GameBenchWarmup doit valoir 1 à 30 secondes"));
	Number(TEXT("GameBenchTimeout="), S.Timeout, 5, 3600, TEXT("GameBenchTimeout doit valoir 5 à 3600 secondes"));
	double Runs = 1; Number(TEXT("GameBenchRuns="), Runs, 1, 10, TEXT("GameBenchRuns doit valoir 1 à 10")); S.Runs = static_cast<int32>(Runs);
	if (FParse::Value(Cmd, TEXT("GameBenchQuality="), Text) && !QualityLevel(Text, S.Quality)) S.Error = TEXT("GameBenchQuality : bas, moyen, haut, epique ou cinematique");
	S.bStatUnit = FParse::Param(Cmd, TEXT("GameBenchStatUnit"));
	if (FParse::Value(Cmd, TEXT("GameBenchPath="), Text))
	{
		FString Json; TSharedPtr<FJsonObject> O; const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
		if (!FFileHelper::LoadFileToString(Json, *Text) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O) || !O || !O->TryGetArrayField(TEXT("points"), Points)) S.Error = TEXT("GameBenchPath : fichier JSON {\"points\":[...]} illisible");
		else if (FString PathError; !S.Path.Parse(*Points, PathError)) S.Error = PathError;
	}
	if (!FParse::Value(Cmd, TEXT("GameBenchReport="), S.ReportFile)) S.ReportFile = FPaths::ProjectSavedDir() / TEXT("GameBench") / (FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".json"));
	S.ReportFile = FPaths::ConvertRelativePathToFull(S.ReportFile);
	if (IFileManager::Get().FileExists(*S.ReportFile)) S.Error = TEXT("GameBenchReport existe déjà : un fichier neuf est exigé");
	FrameHandle = FCoreDelegates::OnEndFrame.AddUObject(this, &UGameBenchSubsystem::EndFrame);
}

void UGameBenchSubsystem::Deinitialize()
{
	FCoreDelegates::OnEndFrame.Remove(FrameHandle);
	if (State && State->bCamera) State->Camera.End();
	State.Reset(); Super::Deinitialize();
}

void UGameBenchSubsystem::EndFrame()
{
	if (!State || State->bFinished) return;
	FState& S = *State; const double Now = FPlatformTime::Seconds();
	if (!S.Error.IsEmpty()) { Finish(2, S.Error); return; }
	if (Now - S.Start > S.Timeout) { Finish(124, TEXT("Mesure non terminée avant GameBenchTimeout (démarrage compris)")); return; }
	if (!GDynamicRHI || GUsingNullRHI) { Finish(2, TEXT("GameBench exige un vrai rendu (pas -nullrhi)")); return; }
	UWorld* World = GetWorld();
	if (S.Phase == TEXT("waiting_world"))
	{
		if (!World || !World->HasBegunPlay() || !World->IsGameWorld() || !GameViewport()) return;
		S.Map = World->GetOutermost()->GetName();
		S.Report = MakeShared<FJsonObject>(); FJsonObject& R = *S.Report;
		R.SetStringField(TEXT("target"), TEXT("package")); R.SetStringField(TEXT("map"), S.Map); R.SetStringField(TEXT("engine"), FEngineVersion::Current().ToString());
		R.SetStringField(TEXT("build_configuration"), LexToString(FApp::GetBuildConfiguration()));
		R.SetNumberField(TEXT("seconds_requested"), S.Seconds); R.SetNumberField(TEXT("warmup_seconds"), S.Warmup);
		R.SetStringField(TEXT("scope"), TEXT("Packaged game process end-frame wall intervals. CPU game/render busy times and GPU timestamps are asynchronous engine counters read once per frame. No editor in the process. Draw calls from GNumDrawCallsRHI (last completed RHI frame)."));
		R.SetObjectField(TEXT("render_settings"), RenderSettings());
		auto Quality = MakeShared<FJsonObject>(); Quality->SetStringField(TEXT("requested"), S.Quality >= 0 ? QualityName(S.Quality) : TEXT("inchangée"));
		if (S.Quality >= 0) { S.PreviousQuality = Scalability::GetQualityLevels(); S.bQualityChanged = true; ApplyQuality(S.Quality); }
		R.SetObjectField(TEXT("quality"), Quality);
		S.Memory.Open();
		if (S.Path.IsSet())
		{
			FString CameraError; if (!S.Camera.Begin(World, CameraError)) { Finish(1, CameraError); return; }
			S.bCamera = true; FVector P; FRotator Rot; int32 Seg; S.Path.Evaluate(0, P, Rot, Seg); S.Camera.Apply(P, Rot);
		}
		if (S.bStatUnit && GEngine->GameViewport && !GEngine->GameViewport->IsStatEnabled(TEXT("Unit"))) { GEngine->GameViewport->ConsoleCommand(TEXT("stat unit")); S.bStatUnitShown = true; }
		S.WarmupStarted = Now; S.Gate.Begin(Now); S.Phase = TEXT("warmup");
	}
	const auto Counter = S.Render;
	ENQUEUE_RENDER_COMMAND(UnrealClaudeGameBenchCounters)([Counter](FRHICommandListImmediate&)
	{
		FScopeLock Lock(&Counter->Mutex); Counter->RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime); Counter->GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); ++Counter->Sequence;
	});
	if (S.Phase == TEXT("warmup"))
	{
		if (!S.Gate.Tick(Now, S.Warmup)) return;
		S.Phase = TEXT("sampling"); S.SamplingStarted = S.RunStarted = S.LastFrame = Now;
		S.Report->SetObjectField(TEXT("warmup"), S.Gate.Report(Now, S.Warmup));
		S.Report->SetObjectField(TEXT("window"), WindowFacts());
		{ double Hz = 0; FString Source; EngineFrameCap(Hz, Source); SetFrameCap(S.Report.ToSharedRef(), Hz, Source); }
		{ int32 W = 0, H = 0; FParse::Value(FCommandLine::Get(), TEXT("ResX="), W); FParse::Value(FCommandLine::Get(), TEXT("ResY="), H);
		  if (W > 0 && H > 0) CheckResolution(S.Report.ToSharedRef(), W, H); }
		S.Report->GetObjectField(TEXT("quality"))->SetObjectField(TEXT("applied"), ReadQuality());
		return;
	}
	FPerfFrame F; F.Time = Now - S.SamplingStarted; F.FrameMs = (Now - S.LastFrame) * 1000; F.Run = S.Run; S.LastFrame = Now;
	if (GGameThreadTime > 0) F.GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	F.bForeground = FPlatformApplicationMisc::IsThisApplicationForeground();
	if (const IConsoleVariable* Idle = IConsoleManager::Get().FindConsoleVariable(TEXT("t.IdleWhenNotForeground"))) F.bThrottled = !F.bForeground && Idle->GetInt() != 0;
	F.DrawCalls = GNumDrawCallsRHI[0]; F.Primitives = GNumPrimitivesDrawnRHI[0];
	{
		FScopeLock Lock(&S.Render->Mutex);
		if (S.Render->Sequence > S.LastSequence) { S.LastSequence = S.Render->Sequence; if (S.Render->RenderMs > 0) F.RenderMs = S.Render->RenderMs; if (S.Render->GpuMs > 0) F.GpuMs = S.Render->GpuMs; }
	}
	if (S.bStatUnit && GEngine->GameViewport)
		if (const FStatUnitData* U = GEngine->GameViewport->GetStatUnitData())
		{ F.UnitFrameMs = U->RawFrameTime; F.UnitGameMs = U->RawGameThreadTime; F.UnitRenderMs = U->RawRenderThreadTime; F.UnitGpuMs = U->RawGPUFrameTime[0]; }
	if (S.bCamera) { FRotator Rot; S.Path.Evaluate((Now - S.RunStarted) / S.Seconds, F.Camera, Rot, F.Segment); S.Camera.Apply(F.Camera, Rot); }
	S.Memory.Sample(); S.Records.Add(F);
	if (S.Records.Num() > 200000) { Finish(1, TEXT("Trop d'images (limite 200 000)")); return; }
	if (Now - S.RunStarted >= S.Seconds)
	{
		if (++S.Run >= S.Runs) { Finish(0, TEXT("Mesure terminée")); return; }
		S.RunStarted = Now;
	}
}

void UGameBenchSubsystem::Finish(uint8 Code, const FString& Message)
{
	FState& S = *State; S.bFinished = true;
	if (!S.Report) S.Report = MakeShared<FJsonObject>();
	FJsonObject& R = *S.Report; R.SetNumberField(TEXT("schema_version"), 1);
	if (Code == 0 && S.Records.IsEmpty()) { Code = 1; }
	if (!S.Records.IsEmpty() || Code == 0)
	{
		FillReport(S.Report.ToSharedRef(), S.Records, FMath::Clamp(S.Run + (Code == 0 ? 0 : 1), 1, S.Runs), S.Seconds, S.Path.IsSet() ? &S.Path : nullptr);
		R.SetObjectField(TEXT("memory"), S.Memory.Report());
		R.SetNumberField(TEXT("seconds_measured"), S.SamplingStarted > 0 ? S.LastFrame - S.SamplingStarted : 0);
		R.GetObjectField(TEXT("triangles"))->SetStringField(TEXT("reason"), TEXT("Packaged game: GNumPrimitivesDrawnRHI counts primitives of all types; see primitives"));
	}
	S.Memory.Close();
	// The game saves its scalability to GameUserSettings on exit: put the player's own
	// levels back so a measurement never changes the next launch.
	if (S.bQualityChanged) { Scalability::SetQualityLevels(S.PreviousQuality, true); S.bQualityChanged = false; R.SetBoolField(TEXT("quality_restored_before_exit"), true); }
	if (S.bCamera) { S.Camera.End(); S.bCamera = false; }
	if (S.bStatUnitShown && GEngine && GEngine->GameViewport) GEngine->GameViewport->ConsoleCommand(TEXT("stat unit"));
	R.SetStringField(TEXT("status"), Code == 0 ? TEXT("completed") : TEXT("failed")); R.SetBoolField(TEXT("completed"), true); R.SetBoolField(TEXT("passed"), Code == 0);
	R.SetNumberField(TEXT("exit_code"), Code); R.SetStringField(TEXT("message"), Message.Left(4096)); R.SetStringField(TEXT("report"), S.ReportFile);
	FString Json; FJsonSerializer::Serialize(S.Report.ToSharedRef(), TJsonWriterFactory<>::Create(&Json));
	const FString Temp = S.ReportFile + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	const bool bWritten = !IFileManager::Get().FileExists(*S.ReportFile) && IFileManager::Get().MakeDirectory(*FPaths::GetPath(S.ReportFile), true) &&
		FFileHelper::SaveStringToFile(Json, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && IFileManager::Get().Move(*S.ReportFile, *Temp, false);
	if (!bWritten) { IFileManager::Get().Delete(*Temp); Code = 2; }
	UE_LOG(LogTemp, Display, TEXT("GameBench report: %s; exit=%u; %s"), *S.ReportFile, Code, *Message.Left(4096));
	// Same exit path as GameTest: a non-zero code must be forced to reach the OS (UE 5.7.4/5.8.4, Windows).
	FPlatformMisc::RequestExitWithStatus(Code != 0, Code, TEXT("UnrealClaude GameBench"));
}
