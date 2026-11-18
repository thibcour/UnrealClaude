// Copyright Natali Caggiano. MIT license; fork additions (lot 15).
#include "Verification/PackagedBenchRunner.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Serialization/JsonSerializer.h"

FPackagedBenchRunner::~FPackagedBenchRunner()
{
	if (bRunning && Process.IsValid()) { FPlatformProcess::TerminateProc(Process, true); FPlatformProcess::CloseProc(Process); Activity->bRenderMeasurementBusy = false; }
}

bool FPackagedBenchRunner::ValidateExecutable(const FString& Exe, FString& Error)
{
	const FString Full = FPaths::ConvertRelativePathToFull(Exe);
	const FString Name = FPaths::GetCleanFilename(Full), Project = FApp::GetProjectName();
	if (!FPaths::GetExtension(Full).Equals(TEXT("exe"), ESearchCase::IgnoreCase) || !IFileManager::Get().FileExists(*Full))
	{ Error = TEXT("package : chemin d'un .exe existant du jeu empaqueté attendu"); return false; }
	// <Project>.exe (launcher) or <Project>[-Win64-<Config>].exe inside <Project>/Binaries/Win64.
	if (!Name.StartsWith(Project, ESearchCase::IgnoreCase) || (Name.Len() > Project.Len() + 4 && Name[Project.Len()] != TEXT('-')))
	{ Error = FString::Printf(TEXT("package : seul un exécutable de ce projet (%s*.exe) est accepté"), *Project); return false; }
	if (Full.Contains(TEXT("/Engine/Binaries/")) || Name.StartsWith(TEXT("UnrealEditor"), ESearchCase::IgnoreCase))
	{ Error = TEXT("package : l'éditeur n'est pas un jeu empaqueté"); return false; }
	return true;
}

TSharedPtr<FJsonObject> FPackagedBenchRunner::Start(const FPackagedBenchRequest& R, FString& Error)
{
	Poll();
	if (bRunning || Activity->bRenderMeasurementBusy || Activity->bAutomationBusy || Activity->bPIELifecycleBusy) { Error = TEXT("Another verification/render operation is active"); return nullptr; }
	if (!ValidateExecutable(R.Executable, Error)) return nullptr;
	if (!R.Map.StartsWith(TEXT("/Game/")) || R.Map.Contains(TEXT(" ")) || R.Map.Contains(TEXT("\""))) { Error = TEXT("map : chemin /Game/... de la carte cuite dans le paquet"); return nullptr; }
	CurrentId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Benchmarks") / CurrentId);
	IFileManager::Get().MakeDirectory(*Dir, true);
	ReportFile = Dir / TEXT("result.json");
	auto Arg = [](const FString& K, const FString& V) { return FString::Printf(TEXT(" -%s=\"%s\""), *K, *V); };
	FString Args = R.Map + Arg(TEXT("GameBench"), FString::SanitizeFloat(R.Seconds)) + Arg(TEXT("GameBenchWarmup"), FString::SanitizeFloat(R.Warmup))
		+ Arg(TEXT("GameBenchRuns"), FString::FromInt(R.Runs)) + Arg(TEXT("GameBenchReport"), ReportFile)
		+ FString::Printf(TEXT(" -ResX=%d -ResY=%d %s"), R.Width, R.Height, R.bFullscreen ? TEXT("-fullscreen") : TEXT("-windowed"));
	const double Expected = 15 + R.Warmup + 30 + R.Seconds * R.Runs; // +30 s: the warm-up may wait for stability
	const double Timeout = R.Timeout > 0 ? R.Timeout : FMath::Max(120.0, Expected * 2);
	Args += Arg(TEXT("GameBenchTimeout"), FString::SanitizeFloat(Timeout));
	if (!R.Quality.IsEmpty()) Args += Arg(TEXT("GameBenchQuality"), R.Quality);
	if (!R.PathFile.IsEmpty()) Args += Arg(TEXT("GameBenchPath"), R.PathFile);
	if (R.bStatUnit) Args += TEXT(" -GameBenchStatUnit");
	if (R.GraphicsAdapter >= 0) Args += FString::Printf(TEXT(" -graphicsadapter=%d"), R.GraphicsAdapter);
	Args += TEXT(" -nosplash -nop4 -unattended");
	const FString Exe = FPaths::ConvertRelativePathToFull(R.Executable);
	Process = FPlatformProcess::CreateProc(*Exe, *Args, false, false, false, &Pid, 0, *FPaths::GetPath(Exe), nullptr);
	if (!Process.IsValid()) { Error = TEXT("Le jeu empaqueté n'a pas pu être lancé"); return nullptr; }
	bRunning = true; Activity->bRenderMeasurementBusy = true; Started = FPlatformTime::Seconds(); Deadline = Started + Timeout + 30;
	Result = MakeShared<FJsonObject>(); Result->SetStringField(TEXT("request_id"), CurrentId); Result->SetStringField(TEXT("status"), TEXT("running"));
	Result->SetBoolField(TEXT("completed"), false); Result->SetField(TEXT("passed"), MakeShared<FJsonValueNull>()); Result->SetStringField(TEXT("target"), TEXT("package"));
	Result->SetStringField(TEXT("executable"), Exe); Result->SetStringField(TEXT("arguments"), Args); Result->SetNumberField(TEXT("pid"), Pid); Result->SetStringField(TEXT("report"), ReportFile);
	Result->SetStringField(TEXT("note"), TEXT("L'éditeur continue d'afficher ses fenêtres pendant la mesure du jeu : pour une mesure sans éditeur, utiliser Scripts\\RunGameBench.ps1."));
	return Result;
}

void FPackagedBenchRunner::Poll()
{
	if (!bRunning) return;
	const bool bAlive = FPlatformProcess::IsProcRunning(Process);
	if (bAlive && FPlatformTime::Seconds() < Deadline) return;
	int32 Code = -1;
	if (bAlive) { FPlatformProcess::TerminateProc(Process, true); Result->SetStringField(TEXT("message"), TEXT("Délai dépassé : seul le jeu lancé par cet outil a été arrêté")); Code = 124; }
	else FPlatformProcess::GetProcReturnCode(Process, &Code);
	FPlatformProcess::CloseProc(Process); bRunning = false; Activity->bRenderMeasurementBusy = false;
	FString Json; TSharedPtr<FJsonObject> Report;
	const int64 Size = IFileManager::Get().FileSize(*ReportFile);
	if (Size > 0 && Size < 64 * 1024 * 1024 && FFileHelper::LoadFileToString(Json, *ReportFile) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Report) && Report)
	{
		bool bPassed = false; Report->TryGetBoolField(TEXT("passed"), bPassed);
		Report->SetStringField(TEXT("request_id"), CurrentId); Report->SetNumberField(TEXT("process_exit_code"), Code);
		Report->SetBoolField(TEXT("passed"), bPassed && Code == 0); Report->SetBoolField(TEXT("completed"), true);
		if (!(bPassed && Code == 0)) Report->SetStringField(TEXT("status"), TEXT("failed"));
		Result = Report; Reports.Add(CurrentId, ReportFile);
	}
	else
	{
		Result->SetStringField(TEXT("status"), TEXT("failed")); Result->SetBoolField(TEXT("completed"), true); Result->SetBoolField(TEXT("passed"), false);
		Result->SetNumberField(TEXT("process_exit_code"), Code);
		if (!Result->HasField(TEXT("message"))) Result->SetStringField(TEXT("message"), TEXT("Aucun rapport du jeu : la sortie du processus seule ne suffit pas"));
	}
}

TSharedPtr<FJsonObject> FPackagedBenchRunner::Status(const FString& Id, FString& Error)
{
	if (Id != CurrentId || !Result) { Error = TEXT("Unknown benchmark request_id; only latest retained"); return nullptr; }
	Poll(); return Result;
}

TSharedPtr<FJsonObject> FPackagedBenchRunner::Cancel(const FString& Id, FString& Error)
{
	if (Id != CurrentId || !Result) { Error = TEXT("Unknown benchmark request_id; only latest retained"); return nullptr; }
	if (bRunning) { Deadline = 0; Poll(); Result->SetStringField(TEXT("status"), TEXT("cancelled")); Result->SetBoolField(TEXT("passed"), false); }
	return Result;
}
