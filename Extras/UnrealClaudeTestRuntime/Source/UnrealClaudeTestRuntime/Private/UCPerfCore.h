// Copyright Natali Caggiano. MIT license; fork additions (lot 15).
//
// Shared performance-measurement core. The SAME file exists in two plugins that are
// shipped separately: UnrealClaude (editor benchmark, Private/Verification) and
// UnrealClaudeTestRuntime (packaged-game -GameBench, Private). Keep both copies
// byte-identical: Scripts/Tests/Check-PerfCoreSync.ps1 fails otherwise. Each module
// defines UCPERF_NAMESPACE in its Build.cs so the two copies never share symbols.
//
// Contents: statistics, quality (scalability) apply + read-back, window/foreground
// facts, memory (process, video via DXGI, textures via RHI), camera path, per-frame
// recorder, report (same keys as benchmark_scene), bottleneck rule and comparison.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Scalability.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "RHIStats.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "ShaderCompiler.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_4.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#ifndef UCPERF_NAMESPACE
#error "Define UCPERF_NAMESPACE in the module Build.cs (PrivateDefinitions)"
#endif

namespace UCPERF_NAMESPACE
{
// ---------------------------------------------------------------- statistics
inline double Percentile(const TArray<double>& Sorted, double Q)
{
	if (Sorted.IsEmpty()) return 0;
	const double Index = (Sorted.Num() - 1) * Q; const int32 Low = static_cast<int32>(Index); const int32 High = FMath::Min(Low + 1, Sorted.Num() - 1);
	return FMath::Lerp(Sorted[Low], Sorted[High], Index - Low);
}
inline TSharedRef<FJsonObject> Statistics(TArray<double> Samples)
{
	Samples.RemoveAll([](double S) { return !FMath::IsFinite(S) || S < 0; }); Samples.Sort();
	auto O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("count"), Samples.Num());
	if (Samples.IsEmpty()) { O->SetBoolField(TEXT("available"), false); return O; }
	O->SetBoolField(TEXT("available"), true);
	O->SetNumberField(TEXT("median"), Percentile(Samples, .5)); O->SetNumberField(TEXT("p95"), Percentile(Samples, .95));
	O->SetNumberField(TEXT("p99"), Percentile(Samples, .99)); O->SetNumberField(TEXT("worst"), Samples.Last());
	O->SetStringField(TEXT("percentile_method"), TEXT("R7 linear interpolation")); return O;
}

// ---------------------------------------------------------------- quality
inline bool QualityLevel(const FString& Name, int32& Out)
{
	const FString N = Name.ToLower().Replace(TEXT("é"), TEXT("e"));
	if (N == TEXT("bas") || N == TEXT("low")) Out = 0;
	else if (N == TEXT("moyen") || N == TEXT("medium")) Out = 1;
	else if (N == TEXT("haut") || N == TEXT("high")) Out = 2;
	else if (N == TEXT("epique") || N == TEXT("epic")) Out = 3;
	else if (N == TEXT("cinematique") || N == TEXT("cinematic")) Out = 4;
	else return false;
	return true;
}
inline FString QualityName(int32 Level)
{
	switch (Level) { case 0: return TEXT("bas"); case 1: return TEXT("moyen"); case 2: return TEXT("haut"); case 3: return TEXT("epique"); case 4: return TEXT("cinematique"); default: return TEXT("mixte"); }
}
// Read back what the engine really uses (console variables), not what was asked.
inline TSharedRef<FJsonObject> ReadQuality()
{
	auto O = MakeShared<FJsonObject>(); auto Groups = MakeShared<FJsonObject>();
	static const TCHAR* Names[] = { TEXT("sg.ResolutionQuality"), TEXT("sg.ViewDistanceQuality"), TEXT("sg.AntiAliasingQuality"), TEXT("sg.ShadowQuality"),
		TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"), TEXT("sg.PostProcessQuality"), TEXT("sg.TextureQuality"), TEXT("sg.EffectsQuality"),
		TEXT("sg.FoliageQuality"), TEXT("sg.ShadingQuality") };
	for (const TCHAR* Name : Names) if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) Groups->SetNumberField(Name, V->GetFloat());
	const int32 Single = Scalability::GetQualityLevels().GetSingleQualityLevel();
	O->SetObjectField(TEXT("groups"), Groups); O->SetNumberField(TEXT("level"), Single); O->SetStringField(TEXT("name"), QualityName(Single));
	return O;
}
inline TSharedRef<FJsonObject> ApplyQuality(int32 Level)
{
	Scalability::FQualityLevels Q = Scalability::GetQualityLevels(); Q.SetFromSingleQualityLevel(Level); Scalability::SetQualityLevels(Q, true);
	return ReadQuality();
}

// ---------------------------------------------------------------- render settings
inline TSharedRef<FJsonObject> RenderSettings()
{
	auto S = MakeShared<FJsonObject>();
	for (const TCHAR* Name : { TEXT("r.VSync"), TEXT("t.MaxFPS"), TEXT("r.ScreenPercentage"), TEXT("t.IdleWhenNotForeground") })
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) S->SetNumberField(Name, V->GetFloat());
	if (GDynamicRHI) { S->SetStringField(TEXT("rhi"), GDynamicRHI->GetName()); S->SetStringField(TEXT("adapter"), GRHIAdapterName); }
	S->SetBoolField(TEXT("integrated_gpu"), GRHIDeviceIsIntegrated);
	return S;
}
// Frame-rate ceiling applied by the engine itself, if any (Hz, source). The editor adds
// its own ceiling before calling this (UEditorEngine clamps to SmoothedFrameRateRange).
inline void EngineFrameCap(double& Hz, FString& Source)
{
	Hz = 0; Source.Reset();
	if (!GEngine) return;
	if (GEngine->bUseFixedFrameRate && GEngine->FixedFrameRate > 0) { Hz = GEngine->FixedFrameRate; Source = TEXT("bUseFixedFrameRate"); return; }
	if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))) if (V->GetFloat() > 0) { Hz = V->GetFloat(); Source = FString::Printf(TEXT("t.MaxFPS=%g"), Hz); return; }
	if (GEngine->bSmoothFrameRate && GEngine->SmoothedFrameRateRange.HasUpperBound()) { Hz = GEngine->SmoothedFrameRateRange.GetUpperBoundValue(); Source = TEXT("bSmoothFrameRate (SmoothedFrameRateRange)"); return; }
	if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"))) if (V->GetInt() != 0) { Hz = 60; Source = TEXT("r.VSync=1 (60 Hz supposés)"); }
}
inline void SetFrameCap(const TSharedRef<FJsonObject>& R, double Hz, const FString& Source)
{
	auto C = MakeShared<FJsonObject>(); C->SetNumberField(TEXT("hz"), Hz); C->SetNumberField(TEXT("ms"), Hz > 0 ? 1000.0 / Hz : -1);
	C->SetStringField(TEXT("source"), Hz > 0 ? Source : TEXT("aucun plafond détecté")); R->SetObjectField(TEXT("frame_cap"), C);
}
inline FViewport* GameViewport() { return GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr; }
// Window facts read back from the engine. "hors_ecran" = -RenderOffScreen: frames are
// rendered and presented to no visible window.
inline TSharedRef<FJsonObject> WindowFacts()
{
	auto W = MakeShared<FJsonObject>();
	if (FViewport* V = GameViewport()) { const FIntPoint S = V->GetSizeXY(); W->SetNumberField(TEXT("width"), S.X); W->SetNumberField(TEXT("height"), S.Y); }
	const bool bOffscreen = FParse::Param(FCommandLine::Get(), TEXT("RenderOffScreen"));
	FString Mode = bOffscreen ? TEXT("hors_ecran") : TEXT("fenetre");
	if (GEngine && GEngine->GameViewport)
		if (TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow())
		{
			if (!bOffscreen)
			{
				const EWindowMode::Type M = Window->GetWindowMode();
				Mode = M == EWindowMode::Fullscreen ? TEXT("plein_ecran") : M == EWindowMode::WindowedFullscreen ? TEXT("plein_ecran_fenetre") : TEXT("fenetre");
			}
			W->SetBoolField(TEXT("visible"), Window->IsVisible()); W->SetBoolField(TEXT("minimized"), Window->IsWindowMinimized());
		}
	W->SetStringField(TEXT("mode"), Mode);
	return W;
}

// Requested vs. read-back client size: never report the request as if applied.
inline void CheckResolution(const TSharedRef<FJsonObject>& R, int32 Width, int32 Height)
{
	auto Req = MakeShared<FJsonObject>(); Req->SetNumberField(TEXT("width"), Width); Req->SetNumberField(TEXT("height"), Height);
	R->SetObjectField(TEXT("resolution_requested"), Req);
	const TSharedPtr<FJsonObject>* W = nullptr; double AW = 0, AH = 0;
	if (R->TryGetObjectField(TEXT("window"), W)) { (*W)->TryGetNumberField(TEXT("width"), AW); (*W)->TryGetNumberField(TEXT("height"), AH); }
	const bool bMatch = static_cast<int32>(AW) == Width && static_cast<int32>(AH) == Height;
	R->SetBoolField(TEXT("resolution_matches_request"), bMatch);
	if (!bMatch) R->SetStringField(TEXT("resolution_note"), FString::Printf(TEXT("Taille obtenue %dx%d au lieu de %dx%d demandés (écran, barre de titre ou fenêtre existante). Les mesures portent sur la taille obtenue."), static_cast<int32>(AW), static_cast<int32>(AH), Width, Height));
}

// Warm-up that waits for stability: at least the requested seconds, then until two
// consecutive one-second windows have medians within 1 % and no shader is compiling,
// at most 30 s more. A fixed warm-up was not enough right after start-up (lot 15).
struct FWarmupGate
{
	double Start = -1, WindowStart = -1, PrevMedian = -1, Last = -1; TArray<double> Window; bool bStable = false; int32 Windows = 0;
	static constexpr double MaxExtraSeconds = 30;
	void Begin(double Now) { Start = WindowStart = Last = Now; PrevMedian = -1; Window.Reset(); bStable = false; Windows = 0; }
	static bool ShadersCompiling() { return GShaderCompilingManager && GShaderCompilingManager->IsCompiling(); }
	// Returns true when the warm-up is over.
	bool Tick(double Now, double MinSeconds)
	{
		Window.Add((Now - Last) * 1000); Last = Now;
		if (Now - WindowStart >= 1.0)
		{
			Window.Sort(); const double M = Percentile(Window, .5);
			bStable = PrevMedian > 0 && FMath::Abs(M - PrevMedian) <= 0.01 * PrevMedian && !ShadersCompiling();
			PrevMedian = M; Window.Reset(); WindowStart = Now; ++Windows;
		}
		const double Elapsed = Now - Start;
		return Elapsed >= MinSeconds && (bStable || Elapsed >= MinSeconds + MaxExtraSeconds);
	}
	TSharedRef<FJsonObject> Report(double Now, double MinSeconds) const
	{
		auto O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("seconds_requested"), MinSeconds); O->SetNumberField(TEXT("seconds_used"), Now - Start);
		O->SetBoolField(TEXT("stable"), bStable); O->SetNumberField(TEXT("windows"), Windows);
		O->SetStringField(TEXT("rule"), TEXT("Au moins seconds_requested, puis jusqu'à deux secondes consécutives d'image médiane à 1 % près sans compilation de shaders, au plus 30 s de plus"));
		if (!bStable) O->SetStringField(TEXT("warning"), TEXT("Préchauffage arrêté au plafond sans stabilité : mesures à prendre avec prudence"));
		return O;
	}
};

// ---------------------------------------------------------------- memory
struct FMemoryTracker
{
	double ProcSum = 0, ProcPeak = 0, VidSum = 0, VidPeak = 0, VidBudget = -1, NonLocalSum = 0, NonLocalPeak = 0, NonLocalBudget = -1; int32 ProcCount = 0, VidCount = 0, Tick = 0;
	FString VideoReason = TEXT("not sampled");
#if PLATFORM_WINDOWS
	IDXGIAdapter3* Adapter = nullptr;
	void Open()
	{
		Close(); IDXGIFactory1* Factory = nullptr;
		if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&Factory))) || !Factory) { VideoReason = TEXT("DXGI factory unavailable"); return; }
		IDXGIAdapter1* A = nullptr;
		for (UINT I = 0; Factory->EnumAdapters1(I, &A) != DXGI_ERROR_NOT_FOUND; ++I)
		{
			DXGI_ADAPTER_DESC1 D; if (SUCCEEDED(A->GetDesc1(&D)) && D.VendorId == GRHIVendorId && D.DeviceId == GRHIDeviceId)
			{ A->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&Adapter)); A->Release(); break; }
			A->Release();
		}
		Factory->Release();
		VideoReason = Adapter ? TEXT("DXGI QueryVideoMemoryInfo: this process on the RHI adapter (budget = what the OS lets this process use)") : TEXT("RHI adapter not found among DXGI adapters");
	}
	void Close() { if (Adapter) { Adapter->Release(); Adapter = nullptr; } }
#else
	void Open() { VideoReason = TEXT("video memory budget is read through DXGI, Windows only"); }
	void Close() {}
#endif
	~FMemoryTracker() { Close(); }
	void Sample()
	{
		if ((Tick++ % 10) != 0) return; // every 10th frame: cheap enough, enough points
		const FPlatformMemoryStats M = FPlatformMemory::GetStats(); const double Mb = M.UsedPhysical / 1048576.0;
		ProcSum += Mb; ProcPeak = FMath::Max(ProcPeak, Mb); ++ProcCount;
#if PLATFORM_WINDOWS
		DXGI_QUERY_VIDEO_MEMORY_INFO L, N;
		if (Adapter && SUCCEEDED(Adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &L)) && SUCCEEDED(Adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &N)))
		{
			const double U = L.CurrentUsage / 1048576.0; VidSum += U; VidPeak = FMath::Max(VidPeak, U); VidBudget = L.Budget / 1048576.0;
			const double NU = N.CurrentUsage / 1048576.0; NonLocalSum += NU; NonLocalPeak = FMath::Max(NonLocalPeak, NU); NonLocalBudget = N.Budget / 1048576.0; ++VidCount;
		}
#endif
	}
	TSharedRef<FJsonObject> Report() const
	{
		auto O = MakeShared<FJsonObject>();
		auto P = MakeShared<FJsonObject>(); const FPlatformMemoryStats M = FPlatformMemory::GetStats();
		P->SetNumberField(TEXT("used_physical_mb_average"), ProcCount ? ProcSum / ProcCount : 0); P->SetNumberField(TEXT("used_physical_mb_peak"), ProcPeak);
		P->SetNumberField(TEXT("os_peak_used_physical_mb_since_start"), M.PeakUsedPhysical / 1048576.0); P->SetNumberField(TEXT("samples"), ProcCount);
		P->SetStringField(TEXT("source"), TEXT("FPlatformMemory::GetStats, every 10th measured frame; the editor process includes the whole editor"));
		O->SetObjectField(TEXT("process"), P);
		auto V = MakeShared<FJsonObject>(); V->SetBoolField(TEXT("available"), VidCount > 0); V->SetStringField(TEXT("source"), VideoReason);
		if (VidCount > 0)
		{
			auto Seg = [](double Sum, int32 Count, double Peak, double Budget) { auto S = MakeShared<FJsonObject>(); S->SetNumberField(TEXT("usage_mb_average"), Sum / Count); S->SetNumberField(TEXT("usage_mb_peak"), Peak); S->SetNumberField(TEXT("budget_mb"), Budget); return S; };
			V->SetObjectField(TEXT("local"), Seg(VidSum, VidCount, VidPeak, VidBudget));
			V->SetObjectField(TEXT("non_local"), Seg(NonLocalSum, VidCount, NonLocalPeak, NonLocalBudget));
			V->SetStringField(TEXT("note"), GRHIDeviceIsIntegrated ? TEXT("Integrated GPU: 'local' is the shared system memory the OS assigns to the GPU, not dedicated VRAM") : TEXT("Discrete GPU: 'local' is dedicated video memory, 'non_local' is system memory used by the GPU"));
		}
		O->SetObjectField(TEXT("video"), V);
		auto T = MakeShared<FJsonObject>(); FTextureMemoryStats S; bool bTex = false;
		if (GDynamicRHI) { RHIGetTextureMemoryStats(S); bTex = true; }
		T->SetBoolField(TEXT("available"), bTex);
		if (bTex)
		{
			T->SetNumberField(TEXT("streaming_mb"), S.StreamingMemorySize / 1048576.0); T->SetNumberField(TEXT("non_streaming_mb"), S.NonStreamingMemorySize / 1048576.0);
			T->SetNumberField(TEXT("pool_size_mb"), S.TexturePoolSize / 1048576.0); T->SetNumberField(TEXT("dedicated_video_mb"), S.DedicatedVideoMemory >= 0 ? S.DedicatedVideoMemory / 1048576.0 : -1);
			T->SetNumberField(TEXT("total_graphics_mb"), S.TotalGraphicsMemory >= 0 ? S.TotalGraphicsMemory / 1048576.0 : -1);
			T->SetStringField(TEXT("source"), TEXT("RHIGetTextureMemoryStats at the end of the measurement; pool_size 0 = no pool limit; -1 = not reported by this RHI/driver"));
		}
		O->SetObjectField(TEXT("textures"), T);
		return O;
	}
};

// ---------------------------------------------------------------- camera path
inline bool ReadVector(const TSharedPtr<FJsonValue>& V, FVector& Out)
{
	if (!V.IsValid()) return false;
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr; const TSharedPtr<FJsonObject>* O = nullptr;
	if (V->TryGetArray(A) && A->Num() == 3) { Out = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); return !Out.ContainsNaN(); }
	if (V->TryGetObject(O)) { double X, Y, Z; if ((*O)->TryGetNumberField(TEXT("x"), X) && (*O)->TryGetNumberField(TEXT("y"), Y) && (*O)->TryGetNumberField(TEXT("z"), Z)) { Out = FVector(X, Y, Z); return !Out.ContainsNaN(); } }
	return false;
}
inline TSharedPtr<FJsonValue> VectorJson(const FVector& V)
{
	return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y), MakeShared<FJsonValueNumber>(V.Z) });
}
struct FCameraPath
{
	TArray<FVector> Positions, Targets;
	bool IsSet() const { return Positions.Num() >= 2; }
	int32 Segments() const { return FMath::Max(0, Positions.Num() - 1); }
	// points: [{position:[x,y,z], target:[x,y,z]}, ...] (2..64). Each segment takes the same time.
	bool Parse(const TArray<TSharedPtr<FJsonValue>>& Points, FString& Error)
	{
		Positions.Reset(); Targets.Reset();
		if (Points.Num() < 2 || Points.Num() > 64) { Error = TEXT("path: 2 à 64 points {position:[x,y,z], target:[x,y,z]}"); return false; }
		for (int32 I = 0; I < Points.Num(); ++I)
		{
			const TSharedPtr<FJsonObject>* P = nullptr; FVector Pos, Tgt;
			if (!Points[I]->TryGetObject(P) || !ReadVector((*P)->TryGetField(TEXT("position")), Pos) || !ReadVector((*P)->TryGetField(TEXT("target")), Tgt))
			{ Error = FString::Printf(TEXT("path point %d : {position:[x,y,z], target:[x,y,z]} attendu"), I); return false; }
			if (Pos.Equals(Tgt, 1.0)) { Error = FString::Printf(TEXT("path point %d : position et target identiques"), I); return false; }
			Positions.Add(Pos); Targets.Add(Tgt);
		}
		return true;
	}
	void Evaluate(double Fraction, FVector& Pos, FRotator& Rot, int32& Segment) const
	{
		const double F = FMath::Clamp(Fraction, 0.0, 1.0) * Segments();
		Segment = FMath::Min(static_cast<int32>(F), Segments() - 1); const double A = F - Segment;
		Pos = FMath::Lerp(Positions[Segment], Positions[Segment + 1], A);
		const FVector Tgt = FMath::Lerp(Targets[Segment], Targets[Segment + 1], A);
		Rot = (Tgt - Pos).Rotation();
	}
	TSharedRef<FJsonObject> ToJson() const
	{
		auto O = MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Rows;
		for (int32 I = 0; I < Positions.Num(); ++I) { auto P = MakeShared<FJsonObject>(); P->SetField(TEXT("position"), VectorJson(Positions[I])); P->SetField(TEXT("target"), VectorJson(Targets[I])); Rows.Add(MakeShared<FJsonValueObject>(P)); }
		O->SetArrayField(TEXT("points"), Rows); O->SetNumberField(TEXT("segments"), Segments());
		O->SetStringField(TEXT("timing"), TEXT("Each run travels the whole path once; every segment lasts run_seconds / segments; position and target are interpolated linearly"));
		return O;
	}
};
// Drives a transient camera actor as the first player's view target.
struct FCameraDriver
{
	TWeakObjectPtr<ACameraActor> Camera; TWeakObjectPtr<APlayerController> Controller; TWeakObjectPtr<AActor> PreviousTarget;
	bool Begin(UWorld* World, FString& Error)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (!PC) { Error = TEXT("path : aucun joueur local pour porter la caméra"); return false; }
		FActorSpawnParameters SP; SP.ObjectFlags |= RF_Transient; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACameraActor* C = World->SpawnActor<ACameraActor>(SP);
		if (!C) { Error = TEXT("path : caméra impossible à créer"); return false; }
		PreviousTarget = PC->GetViewTarget(); PC->SetViewTarget(C); Camera = C; Controller = PC; return true;
	}
	void Apply(const FVector& Pos, const FRotator& Rot) { if (ACameraActor* C = Camera.Get()) C->SetActorLocationAndRotation(Pos, Rot); }
	void End()
	{
		if (APlayerController* PC = Controller.Get()) if (AActor* P = PreviousTarget.Get()) PC->SetViewTarget(P);
		if (ACameraActor* C = Camera.Get()) C->Destroy();
		Camera.Reset(); Controller.Reset(); PreviousTarget.Reset();
	}
};

// ---------------------------------------------------------------- frames and report
struct FPerfFrame
{
	double Time = 0, FrameMs = 0, GameMs = -1, RenderMs = -1, RenderSumMs = -1, GpuMs = -1, DrawCalls = -1, Primitives = -1, Triangles = -1, Presents = -1;
	double RenderEffMs = -1; // filled by FillReport: per-present sum when measured (editor), else RenderMs (game)
	double UnitFrameMs = -1, UnitGameMs = -1, UnitRenderMs = -1, UnitGpuMs = -1; // stat unit cross-check
	int32 Run = 0, Segment = -1; FVector Camera = FVector::ZeroVector; bool bForeground = true, bThrottled = false;
};
template <typename F> TArray<double> Column(const TArray<FPerfFrame>& Frames, F Get) { TArray<double> Out; for (const FPerfFrame& Fr : Frames) { const double V = Get(Fr); if (V >= 0) Out.Add(V); } return Out; }
inline double MedianOf(const TArray<FPerfFrame>& Frames, double FPerfFrame::* Field)
{
	TArray<double> V = Column(Frames, [Field](const FPerfFrame& F) { return F.*Field; }); V.Sort(); return V.IsEmpty() ? -1 : Percentile(V, .5);
}

struct FCounterDef { const TCHAR* Name; double FPerfFrame::* Field; };
inline const TArray<FCounterDef>& Counters()
{
	static const TArray<FCounterDef> C = { { TEXT("frame_ms"), &FPerfFrame::FrameMs }, { TEXT("cpu_game_busy_ms"), &FPerfFrame::GameMs }, { TEXT("cpu_render_busy_ms"), &FPerfFrame::RenderMs },
		{ TEXT("cpu_render_busy_sum_ms"), &FPerfFrame::RenderSumMs }, { TEXT("gpu_ms"), &FPerfFrame::GpuMs }, { TEXT("cpu_render_ms"), &FPerfFrame::RenderEffMs } };
	return C;
}

// One line, with the rule. Values are medians over all measured frames.
inline TSharedRef<FJsonObject> Limiter(const TArray<FPerfFrame>& Frames, double CapMs, const FString& CapSource)
{
	auto O = MakeShared<FJsonObject>();
	const double Frame = MedianOf(Frames, &FPerfFrame::FrameMs), Game = MedianOf(Frames, &FPerfFrame::GameMs), Gpu = MedianOf(Frames, &FPerfFrame::GpuMs);
	const double Render = MedianOf(Frames, &FPerfFrame::RenderEffMs);
	const double Busiest = FMath::Max3(Game, Render, Gpu);
	FString Code, Verdict;
	if (Frame <= 0) { Code = TEXT("unknown"); Verdict = TEXT("indéterminé : aucune image mesurée"); }
	else if (CapMs > 0 && FMath::Abs(Frame - CapMs) <= 0.05 * CapMs && Busiest < 0.9 * Frame) { Code = TEXT("frame_cap"); Verdict = TEXT("limite d'images (") + CapSource + TEXT(")"); }
	else if (Gpu > 1.5 * Frame) { Code = TEXT("unknown"); Verdict = FString::Printf(TEXT("indéterminé : le GPU (%.1f ms) dure bien plus que l'image (%.1f ms), donc toutes les images ne sont pas rendues (fenêtre hors écran ou en arrière-plan) ou le compteur GPU ne porte pas sur la même image ; la carte graphique est probablement saturée"), Gpu, Frame); }
	else if (Gpu >= 0.85 * Frame) { Code = TEXT("gpu"); Verdict = TEXT("carte graphique"); }
	else if (Busiest >= 0.75 * Frame && Busiest == Gpu) { Code = TEXT("gpu"); Verdict = TEXT("carte graphique"); }
	else if (Busiest >= 0.75 * Frame && Busiest == Game) { Code = TEXT("game"); Verdict = TEXT("logique du jeu (thread de jeu)"); }
	else if (Busiest >= 0.75 * Frame && Busiest == Render) { Code = TEXT("render"); Verdict = TEXT("préparation du rendu (thread de rendu)"); }
	else { Code = TEXT("unknown"); Verdict = TEXT("indéterminé : l'image dure nettement plus que le thread le plus occupé (attente, synchronisation, éditeur ou ralentissement en arrière-plan)"); }
	O->SetStringField(TEXT("code"), Code);
	O->SetStringField(TEXT("line"), FString::Printf(TEXT("Limité par : %s (image %.2f ms ; jeu %.2f, rendu %.2f, GPU %.2f ms en médiane)."), *Verdict, Frame, Game, Render, Gpu));
	O->SetStringField(TEXT("rule"), TEXT("Médianes sur toutes les images mesurées. 1) Limite d'images si un plafond est détecté (frame_cap : plafond de l'éditeur, t.MaxFPS, cadence fixe, lissage ou r.VSync), que l'image médiane est à ±5 % de ce plafond et qu'aucun thread n'atteint 90 % de l'image. 2) Si le GPU dure plus de 1,5 fois l'image : indéterminé (images non rendues ou compteur décalé). 3) Sinon la carte graphique si le GPU occupe au moins 85 % de l'image (le thread de rendu l'attend alors à la présentation et paraît aussi occupé). 4) Sinon le plus occupé de jeu / rendu (somme des présentations si disponible) / GPU, s'il atteint au moins 75 % de l'image. 5) Sinon indéterminé."));
	auto V = MakeShared<FJsonObject>(); V->SetNumberField(TEXT("frame_ms"), Frame); V->SetNumberField(TEXT("game_ms"), Game); V->SetNumberField(TEXT("render_ms"), Render); V->SetNumberField(TEXT("gpu_ms"), Gpu); V->SetNumberField(TEXT("cap_ms"), CapMs);
	O->SetObjectField(TEXT("values"), V);
	return O;
}

inline TSharedRef<FJsonObject> StatSet(const TArray<FPerfFrame>& Frames, double FPerfFrame::* Field)
{
	return Statistics(Column(Frames, [Field](const FPerfFrame& F) { return F.*Field; }));
}

// Fills the measurement part of a report (both editor and packaged game).
inline void FillReport(const TSharedRef<FJsonObject>& R, const TArray<FPerfFrame>& InFrames, int32 Runs, double RunSeconds, const FCameraPath* Path)
{
	TArray<FPerfFrame> Frames = InFrames;
	const bool bHasSum = Frames.ContainsByPredicate([](const FPerfFrame& F) { return F.RenderSumMs >= 0; });
	for (FPerfFrame& F : Frames) F.RenderEffMs = bHasSum ? F.RenderSumMs : F.RenderMs;
	for (const FCounterDef& C : Counters()) R->SetObjectField(C.Name, StatSet(Frames, C.Field));
	R->SetObjectField(TEXT("draw_calls"), StatSet(Frames, &FPerfFrame::DrawCalls)); R->SetObjectField(TEXT("primitives"), StatSet(Frames, &FPerfFrame::Primitives));
	R->SetObjectField(TEXT("triangles"), StatSet(Frames, &FPerfFrame::Triangles)); R->SetObjectField(TEXT("presents_per_frame"), StatSet(Frames, &FPerfFrame::Presents));
	// Per-run statistics and noise (spread of per-run values).
	TArray<TSharedPtr<FJsonValue>> RunRows; TMap<FString, TArray<double>> PerRun;
	for (int32 Run = 0; Run < Runs; ++Run)
	{
		TArray<FPerfFrame> Mine = Frames.FilterByPredicate([Run](const FPerfFrame& F) { return F.Run == Run; });
		auto Row = MakeShared<FJsonObject>(); Row->SetNumberField(TEXT("run"), Run + 1); Row->SetNumberField(TEXT("frames"), Mine.Num());
		for (const FCounterDef& C : Counters())
		{
			auto S = StatSet(Mine, C.Field); Row->SetObjectField(C.Name, S);
			if (S->GetBoolField(TEXT("available"))) for (const TCHAR* Q : { TEXT("median"), TEXT("p95"), TEXT("p99") }) PerRun.FindOrAdd(FString(C.Name) + TEXT(".") + Q).Add(S->GetNumberField(Q));
		}
		RunRows.Add(MakeShared<FJsonValueObject>(Row));
	}
	R->SetArrayField(TEXT("runs"), RunRows); R->SetNumberField(TEXT("run_count"), Runs); R->SetNumberField(TEXT("run_seconds"), RunSeconds);
	auto Noise = MakeShared<FJsonObject>();
	for (const auto& Pair : PerRun)
	{
		double Lo = TNumericLimits<double>::Max(), Hi = -TNumericLimits<double>::Max(), Sum = 0; for (double V : Pair.Value) { Lo = FMath::Min(Lo, V); Hi = FMath::Max(Hi, V); Sum += V; }
		auto N = MakeShared<FJsonObject>(); N->SetNumberField(TEXT("spread_ms"), Hi - Lo); N->SetNumberField(TEXT("mean_of_runs_ms"), Sum / Pair.Value.Num()); N->SetNumberField(TEXT("runs"), Pair.Value.Num());
		Noise->SetObjectField(Pair.Key, N);
	}
	Noise->SetStringField(TEXT("method"), TEXT("spread_ms = largest minus smallest per-run value; a comparison calls a difference real only when it exceeds the larger spread of the two reports, with at least 3 runs each"));
	R->SetObjectField(TEXT("noise"), Noise);
	// Camera path: per segment and the five worst instants.
	if (Path && Path->IsSet())
	{
		R->SetObjectField(TEXT("path"), Path->ToJson());
		TArray<TSharedPtr<FJsonValue>> Segs;
		for (int32 S = 0; S < Path->Segments(); ++S)
		{
			TArray<FPerfFrame> Mine = Frames.FilterByPredicate([S](const FPerfFrame& F) { return F.Segment == S; });
			auto Row = MakeShared<FJsonObject>(); Row->SetNumberField(TEXT("segment"), S + 1); Row->SetNumberField(TEXT("frames"), Mine.Num());
			Row->SetField(TEXT("from"), VectorJson(Path->Positions[S])); Row->SetField(TEXT("to"), VectorJson(Path->Positions[S + 1]));
			for (const FCounterDef& C : Counters()) Row->SetObjectField(C.Name, StatSet(Mine, C.Field));
			Segs.Add(MakeShared<FJsonValueObject>(Row));
		}
		R->SetArrayField(TEXT("segments"), Segs);
	}
	TArray<FPerfFrame> Sorted = Frames; Sorted.Sort([](const FPerfFrame& A, const FPerfFrame& B) { return A.FrameMs > B.FrameMs; });
	TArray<TSharedPtr<FJsonValue>> Worst;
	for (int32 I = 0; I < FMath::Min(5, Sorted.Num()); ++I)
	{
		const FPerfFrame& F = Sorted[I]; auto W = MakeShared<FJsonObject>();
		W->SetNumberField(TEXT("frame_ms"), F.FrameMs); W->SetNumberField(TEXT("time_s"), F.Time); W->SetNumberField(TEXT("run"), F.Run + 1);
		W->SetNumberField(TEXT("cpu_game_busy_ms"), F.GameMs); W->SetNumberField(TEXT("cpu_render_busy_ms"), F.RenderMs); W->SetNumberField(TEXT("gpu_ms"), F.GpuMs);
		if (Path && Path->IsSet()) { W->SetNumberField(TEXT("segment"), F.Segment + 1); W->SetField(TEXT("camera"), VectorJson(F.Camera)); }
		Worst.Add(MakeShared<FJsonValueObject>(W));
	}
	R->SetArrayField(TEXT("worst_instants"), Worst);
	// Foreground / throttling facts measured frame by frame.
	int32 Fore = 0, Throttled = 0; for (const FPerfFrame& F : Frames) { Fore += F.bForeground; Throttled += F.bThrottled; }
	auto B = MakeShared<FJsonObject>();
	B->SetNumberField(TEXT("foreground_percent"), Frames.Num() ? 100.0 * Fore / Frames.Num() : 0);
	B->SetNumberField(TEXT("engine_throttled_percent"), Frames.Num() ? 100.0 * Throttled / Frames.Num() : 0);
	B->SetBoolField(TEXT("throttling_possible"), Fore < Frames.Num() || Throttled > 0);
	B->SetStringField(TEXT("note"), Fore < Frames.Num()
		? TEXT("La fenêtre n'était pas au premier plan pendant une partie de la mesure : Windows (priorité, présentation d'une fenêtre masquée) et Unreal (t.IdleWhenNotForeground, réglage « Use Less CPU when in Background » de l'éditeur) peuvent alors freiner. Voir engine_throttled_percent.")
		: TEXT("Fenêtre au premier plan pendant toute la mesure."));
	R->SetObjectField(TEXT("background"), B);
	double CapMs = -1; FString CapSource; const TSharedPtr<FJsonObject>* Cap = nullptr;
	if (R->TryGetObjectField(TEXT("frame_cap"), Cap)) { (*Cap)->TryGetNumberField(TEXT("ms"), CapMs); (*Cap)->TryGetStringField(TEXT("source"), CapSource); }
	R->SetObjectField(TEXT("limited_by"), Limiter(Frames, CapMs, CapSource));
	R->SetStringField(TEXT("cpu_render_ms_note"), bHasSum ? TEXT("cpu_render_ms = cpu_render_busy_sum_ms (somme sur toutes les présentations de l'image, éditeur)") : TEXT("cpu_render_ms = cpu_render_busy_ms (une seule fenêtre, jeu empaqueté)"));
	// stat unit cross-check when sampled.
	if (Frames.ContainsByPredicate([](const FPerfFrame& F) { return F.UnitFrameMs >= 0; }))
	{
		auto X = MakeShared<FJsonObject>();
		struct FPair { const TCHAR* Name; double FPerfFrame::* Tool; double FPerfFrame::* Unit; };
		const FPair Pairs[] = { { TEXT("frame_ms"), &FPerfFrame::FrameMs, &FPerfFrame::UnitFrameMs }, { TEXT("cpu_game_busy_ms"), &FPerfFrame::GameMs, &FPerfFrame::UnitGameMs },
			{ TEXT("cpu_render_busy_ms"), &FPerfFrame::RenderMs, &FPerfFrame::UnitRenderMs }, { TEXT("gpu_ms"), &FPerfFrame::GpuMs, &FPerfFrame::UnitGpuMs } };
		for (const FPair& P : Pairs)
		{
			auto Row = MakeShared<FJsonObject>(); const double Tool = MedianOf(Frames, P.Tool), Unit = MedianOf(Frames, P.Unit);
			Row->SetNumberField(TEXT("tool_median"), Tool); Row->SetNumberField(TEXT("stat_unit_median"), Unit); Row->SetNumberField(TEXT("difference_ms"), Tool - Unit);
			X->SetObjectField(P.Name, Row);
		}
		X->SetStringField(TEXT("source"), TEXT("FStatUnitData Raw* values of the game viewport, sampled each frame while 'stat unit' was displayed"));
		R->SetObjectField(TEXT("stat_unit_cross_check"), X);
	}
}

// ---------------------------------------------------------------- comparison
inline TSharedRef<FJsonObject> Compare(const TSharedRef<FJsonObject>& A, const TSharedRef<FJsonObject>& B)
{
	auto O = MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Rows, Warnings;
	double RunsA = 0, RunsB = 0; A->TryGetNumberField(TEXT("run_count"), RunsA); B->TryGetNumberField(TEXT("run_count"), RunsB);
	const bool bEnoughRuns = RunsA >= 3 && RunsB >= 3;
	if (!bEnoughRuns) Warnings.Add(MakeShared<FJsonValueString>(TEXT("Moins de 3 passages dans au moins un rapport : bruit inconnu, verdict non concluant")));
	// Same conditions?
	auto Field = [](const TSharedRef<FJsonObject>& R, const FString& Path) -> FString
	{
		TSharedPtr<FJsonObject> Cur = R; TArray<FString> Parts; Path.ParseIntoArray(Parts, TEXT("."));
		for (int32 I = 0; I < Parts.Num() - 1; ++I) { const TSharedPtr<FJsonObject>* N = nullptr; if (!Cur->TryGetObjectField(Parts[I], N)) return FString(); Cur = *N; }
		const TSharedPtr<FJsonValue> V = Cur->TryGetField(Parts.Last()); if (!V) return FString();
		double D; FString S; if (V->TryGetNumber(D)) return FString::SanitizeFloat(D); if (V->TryGetString(S)) return S; return FString();
	};
	for (const TCHAR* K : { TEXT("map"), TEXT("target"), TEXT("window.width"), TEXT("window.height"), TEXT("window.mode"), TEXT("quality.name"), TEXT("render_settings.adapter"), TEXT("engine") })
	{
		const FString VA = Field(A, K), VB = Field(B, K);
		if (VA != VB) Warnings.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("Conditions différentes : %s = « %s » avant, « %s » après"), K, *VA, *VB)));
	}
	FString Overall = bEnoughRuns ? TEXT("dans le bruit") : TEXT("non concluant");
	// Runs of one launch are more alike than two launches: a relative floor measured on
	// identical scenes (lot 15: packaged game up to 0.35 %, editor up to 3.1 %).
	FString TA, TB; A->TryGetStringField(TEXT("target"), TA); B->TryGetStringField(TEXT("target"), TB);
	const double Floor = (TA == TEXT("package") && TB == TEXT("package")) ? 0.01 : 0.03;
	for (const FCounterDef& C : Counters())
	{
		const TSharedPtr<FJsonObject>* SA = nullptr; const TSharedPtr<FJsonObject>* SB = nullptr;
		if (!A->TryGetObjectField(C.Name, SA) || !B->TryGetObjectField(C.Name, SB)) continue;
		bool bAvailA = false, bAvailB = false; (*SA)->TryGetBoolField(TEXT("available"), bAvailA); (*SB)->TryGetBoolField(TEXT("available"), bAvailB);
		if (!bAvailA || !bAvailB) continue;
		for (const TCHAR* Q : { TEXT("median"), TEXT("p95"), TEXT("p99") })
		{
			const double VA = (*SA)->GetNumberField(Q), VB = (*SB)->GetNumberField(Q), Diff = VB - VA;
			double NA = -1, NB = -1; const FString Key = FString(C.Name) + TEXT(".") + Q;
			const TSharedPtr<FJsonObject>* NoiseA = nullptr; const TSharedPtr<FJsonObject>* NoiseB = nullptr; const TSharedPtr<FJsonObject>* E = nullptr;
			if (A->TryGetObjectField(TEXT("noise"), NoiseA) && (*NoiseA)->TryGetObjectField(Key, E)) (*E)->TryGetNumberField(TEXT("spread_ms"), NA);
			if (B->TryGetObjectField(TEXT("noise"), NoiseB) && (*NoiseB)->TryGetObjectField(Key, E)) (*E)->TryGetNumberField(TEXT("spread_ms"), NB);
			const double Noise = FMath::Max3(NA, NB, Floor * VA);
			const bool bReal = bEnoughRuns && Noise >= 0 && FMath::Abs(Diff) > Noise;
			const FString Verdict = !bEnoughRuns || Noise < 0 ? TEXT("non concluant") : !bReal ? TEXT("dans le bruit") : Diff > 0 ? TEXT("plus lent") : TEXT("plus rapide");
			auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("counter"), C.Name); Row->SetStringField(TEXT("statistic"), Q);
			Row->SetNumberField(TEXT("before_ms"), VA); Row->SetNumberField(TEXT("after_ms"), VB); Row->SetNumberField(TEXT("difference_ms"), Diff);
			if (VA >= 0.05) Row->SetNumberField(TEXT("difference_percent"), 100.0 * Diff / VA); else Row->SetStringField(TEXT("difference_percent"), TEXT("non significatif (valeur de départ < 0,05 ms)")); Row->SetNumberField(TEXT("noise_ms"), Noise); Row->SetStringField(TEXT("verdict"), Verdict);
			Rows.Add(MakeShared<FJsonValueObject>(Row));
			if (FString(C.Name) == TEXT("frame_ms") && FString(Q) == TEXT("median")) Overall = Verdict;
		}
	}
	O->SetArrayField(TEXT("rows"), Rows); O->SetArrayField(TEXT("warnings"), Warnings);
	O->SetStringField(TEXT("verdict"), Overall);
	O->SetNumberField(TEXT("noise_floor_percent"), Floor * 100);
	O->SetStringField(TEXT("rule"), TEXT("Verdict global = ligne frame_ms médiane. Un écart est réel s'il dépasse à la fois le plus grand écart entre passages (spread_ms) des deux rapports et un plancher relatif (1 % entre deux mesures du jeu empaqueté, 3 % si l'éditeur est en jeu : écarts mesurés entre deux lancements d'une même scène), avec au moins 3 passages chacun ; sinon « dans le bruit »."));
	return O;
}
} // namespace UCPERF_NAMESPACE
