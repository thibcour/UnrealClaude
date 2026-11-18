// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/BenchmarkService.h"
#include "Verification/PackagedBenchRunner.h"
#include "Verification/TextExportCommon.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"

class FMCPTool_Benchmark : public FMCPToolBase
{
	TSharedRef<FBenchmarkService> Service;
	TSharedRef<FPackagedBenchRunner> Package;

	// A report given as a request_id of this editor session or as a .json file path.
	TSharedPtr<FJsonObject> LoadReport(const FString& Ref, FString& Error) const
	{
		FString File = Ref;
		if (!Ref.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase))
		{
			File = Service->ReportOf(Ref); if (File.IsEmpty()) File = Package->ReportOf(Ref);
			if (File.IsEmpty()) { Error = FString::Printf(TEXT("« %s » : request_id inconnu dans cette session de l'éditeur, ou chemin .json attendu"), *Ref); return nullptr; }
		}
		const int64 Size = IFileManager::Get().FileSize(*File); FString Text; TSharedPtr<FJsonObject> O;
		if (Size <= 0 || Size > 64 * 1024 * 1024 || !FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O) || !O)
		{ Error = FString::Printf(TEXT("Rapport illisible : %s"), *File); return nullptr; }
		// A RunGameBench.ps1 result wraps the game report in "runtime".
		const TSharedPtr<FJsonObject>* Inner = nullptr; if (!O->HasField(TEXT("frame_ms")) && O->TryGetObjectField(TEXT("runtime"), Inner)) O = *Inner;
		if (!O->HasField(TEXT("frame_ms"))) { Error = FString::Printf(TEXT("Pas un rapport de mesure : %s"), *File); return nullptr; }
		O->SetStringField(TEXT("source_file"), File); return O;
	}
public:
	FMCPTool_Benchmark(TSharedRef<FBenchmarkService> In, TSharedRef<FPackagedBenchRunner> InPackage) : Service(In), Package(InPackage) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("benchmark_scene"); I.Description = TEXT("Start/status/cancel an asynchronous benchmark of an already-open reference map: in editor PIE (target editor, default) or in the packaged game of this project (target package, -GameBench). Frame median/p95/p99/worst, CPU game/render, GPU, draw calls, per-run noise, memory (process, video budget, textures), window and quality read back, one-line bottleneck verdict, optional camera path with per-segment results and 5 worst instants. operation compare: before/after reports (request_id or .json path) with per-counter differences and a verdict slower/faster/within noise. Not a guarantee for other hardware.");
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("start, status, cancel, compare"),true},{TEXT("request_id"),TEXT("string"),TEXT("Required for status/cancel"),false},{TEXT("map"),TEXT("string"),TEXT("Already-open /Game map package, required for start"),false},{TEXT("seconds"),TEXT("number"),TEXT("1..120 measured real seconds per run; default 20"),false},{TEXT("warmup_seconds"),TEXT("number"),TEXT("1..30; default 5"),false},
			{TEXT("runs"),TEXT("number"),TEXT("1..10 runs after one warm-up; at least 3 to estimate noise for compare; default 1"),false},
			{TEXT("width"),TEXT("number"),TEXT("Window client width; default 1920 (read back in window.width)"),false},{TEXT("height"),TEXT("number"),TEXT("Window client height; default 1080"),false},
			{TEXT("quality"),TEXT("string"),TEXT("bas|moyen|haut|epique|cinematique (or low|medium|high|epic); applied then read back; editor quality restored after"),false},
			{TEXT("path"),TEXT("array"),TEXT("Camera path: [{position:[x,y,z],target:[x,y,z]},...] 2..64 points, travelled once per run"),false},
			{TEXT("stat_unit"),TEXT("boolean"),TEXT("Also sample stat unit (shown during the run) for a cross-check"),false},
			{TEXT("target"),TEXT("string"),TEXT("editor (default) or package"),false},{TEXT("package"),TEXT("string"),TEXT("target package: path of this project's packaged .exe"),false},
			{TEXT("fullscreen"),TEXT("boolean"),TEXT("target package: fullscreen instead of a window"),false},{TEXT("graphics_adapter"),TEXT("number"),TEXT("target package: GPU index (-graphicsadapter)"),false},
			{TEXT("before"),TEXT("string"),TEXT("compare: request_id or report .json path"),false},{TEXT("after"),TEXT("string"),TEXT("compare: request_id or report .json path"),false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Id, Map, Error; P->TryGetStringField(TEXT("operation"),Op); P->TryGetStringField(TEXT("request_id"),Id); P->TryGetStringField(TEXT("map"),Map);
		TSharedPtr<FJsonObject> O;
		if (Op == TEXT("start"))
		{
			FBenchmarkOptions B; B.Map = Map; P->TryGetNumberField(TEXT("seconds"),B.Seconds); P->TryGetNumberField(TEXT("warmup_seconds"),B.Warmup);
			double Num = 0;
			if (P->TryGetNumberField(TEXT("runs"), Num)) B.Runs = static_cast<int32>(Num);
			if (P->TryGetNumberField(TEXT("width"), Num)) B.Width = static_cast<int32>(Num);
			if (P->TryGetNumberField(TEXT("height"), Num)) B.Height = static_cast<int32>(Num);
			FString Quality; if (P->TryGetStringField(TEXT("quality"), Quality) && !UCPERF_NAMESPACE::QualityLevel(Quality, B.Quality)) return FMCPToolResult::Error(TEXT("quality : bas, moyen, haut, epique ou cinematique"));
			const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
			if (P->TryGetArrayField(TEXT("path"), Points) && !B.Path.Parse(*Points, Error)) return FMCPToolResult::Error(Error);
			P->TryGetBoolField(TEXT("stat_unit"), B.bStatUnit);
			FString Target = TEXT("editor"); P->TryGetStringField(TEXT("target"), Target);
			if (Target == TEXT("package"))
			{
				FPackagedBenchRequest R; P->TryGetStringField(TEXT("package"), R.Executable); R.Map = Map; R.Seconds = B.Seconds; R.Warmup = B.Warmup; R.Runs = B.Runs;
				R.Width = B.Width; R.Height = B.Height; R.bStatUnit = B.bStatUnit; P->TryGetBoolField(TEXT("fullscreen"), R.bFullscreen);
				if (P->TryGetNumberField(TEXT("graphics_adapter"), Num)) R.GraphicsAdapter = static_cast<int32>(Num);
				if (B.Quality >= 0) R.Quality = UCPERF_NAMESPACE::QualityName(B.Quality);
				if (B.Seconds < 1 || B.Seconds > 120 || B.Warmup < 1 || B.Warmup > 30 || B.Runs < 1 || B.Runs > 10) return FMCPToolResult::Error(TEXT("seconds 1..120, warmup_seconds 1..30, runs 1..10"));
				if (B.Path.IsSet())
				{
					auto PathJson = MakeShared<FJsonObject>(); PathJson->SetArrayField(TEXT("points"), *Points);
					R.PathFile = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Benchmarks") / (FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT("-path.json")));
					if (!UnrealClaudeText::Write(R.PathFile, PathJson, Error)) return FMCPToolResult::Error(Error);
				}
				O = Package->Start(R, Error);
			}
			else if (Target == TEXT("editor")) O = Service->Start(B, Error);
			else Error = TEXT("target : editor ou package");
		}
		else if (Op == TEXT("status")) O = Package->Owns(Id) ? Package->Status(Id,Error) : Service->Status(Id,Error);
		else if (Op == TEXT("cancel")) O = Package->Owns(Id) ? Package->Cancel(Id,Error) : Service->Cancel(Id,Error);
		else if (Op == TEXT("compare"))
		{
			FString Before, After; P->TryGetStringField(TEXT("before"), Before); P->TryGetStringField(TEXT("after"), After);
			if (Before.IsEmpty() || After.IsEmpty()) return FMCPToolResult::Error(TEXT("compare : before et after manquants (request_id ou chemin .json)"));
			TSharedPtr<FJsonObject> A = LoadReport(Before, Error); if (!A) return FMCPToolResult::Error(Error);
			TSharedPtr<FJsonObject> B = LoadReport(After, Error); if (!B) return FMCPToolResult::Error(Error);
			O = UCPERF_NAMESPACE::Compare(A.ToSharedRef(), B.ToSharedRef());
			O->SetStringField(TEXT("before"), A->GetStringField(TEXT("source_file"))); O->SetStringField(TEXT("after"), B->GetStringField(TEXT("source_file")));
			O->SetBoolField(TEXT("completed"), true);
			return FMCPToolResult::Success(FString::Printf(TEXT("Comparaison : %s"), *O->GetStringField(TEXT("verdict"))), O);
		}
		else Error = TEXT("operation must be start/status/cancel/compare");
		return O ? FMCPToolResult::Success(TEXT("Poll request_id (or call with wait:true); inspect completed, passed, limited_by and counter coverage"),O) : FMCPToolResult::Error(Error);
	}
};
