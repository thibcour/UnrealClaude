// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q8).
#pragma once
#include "MCP/MCPToolBase.h"
#include "ShaderCompiler.h"
#include "AssetCompilingManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "MaterialShared.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"

// Shader and asset compilation (Epic's MaterialTools.recompile already reports a material's
// errors; what it lacks is waiting for the compile queue before a capture or a measure).
// status: jobs remaining. wait: until nothing remains (or timeout). compile: recompile one
// material, wait for it, return its compile errors (also useful on 5.7, without Epic).
class FMCPTool_Shaders : public FMCPToolBase
{
	static int32 ShaderJobs() { return GShaderCompilingManager ? GShaderCompilingManager->GetNumRemainingJobs() : 0; }
	static int32 AssetJobs() { return FAssetCompilingManager::Get().GetNumRemainingAssets(); }
	static void Counts(const TSharedRef<FJsonObject>& O, const TCHAR* Prefix)
	{
		O->SetNumberField(FString(Prefix) + TEXT("shader_jobs"), ShaderJobs());
		O->SetNumberField(FString(Prefix) + TEXT("asset_jobs"), AssetJobs());
	}
	// Pump the compilers until both queues are empty or the time is up.
	static bool WaitAll(double TimeoutSeconds, double& Seconds)
	{
		const double Start = FPlatformTime::Seconds();
		while (ShaderJobs() + AssetJobs() > 0)
		{
			if (FPlatformTime::Seconds() - Start > TimeoutSeconds) { Seconds = FPlatformTime::Seconds() - Start; return false; }
			if (GShaderCompilingManager) GShaderCompilingManager->ProcessAsyncResults(false, true);
			FAssetCompilingManager::Get().ProcessAsyncTasks(true);
			FPlatformProcess::Sleep(0.05f);
		}
		Seconds = FPlatformTime::Seconds() - Start; return true;
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("shaders");
		I.Description = TEXT("Shader / asset compilation. status: shader jobs and asset jobs remaining. wait: until none remain (timeout_seconds, default 300), say how long it took; use before a capture or a measure. compile: recompile one material (material path), wait, return its compile errors.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("status, wait, compile"), true},
			{TEXT("timeout_seconds"), TEXT("number"), TEXT("wait/compile: 1-3600, default 300"), false},
			{TEXT("material"), TEXT("string"), TEXT("compile: material object path"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op; P->TryGetStringField(TEXT("operation"), Op);
		double Timeout = 300; P->TryGetNumberField(TEXT("timeout_seconds"), Timeout); Timeout = FMath::Clamp(Timeout, 1.0, 3600.0);
		auto Data = MakeShared<FJsonObject>();
		if (Op == TEXT("status")) { Counts(Data, TEXT("")); return FMCPToolResult::Success(FString::Printf(TEXT("%d shader(s), %d asset(s) en compilation"), ShaderJobs(), AssetJobs()), Data); }
		if (Op == TEXT("wait"))
		{
			Counts(Data, TEXT("before_")); double Seconds = 0; const bool bDone = WaitAll(Timeout, Seconds);
			Counts(Data, TEXT("after_")); Data->SetNumberField(TEXT("seconds"), FMath::RoundToDouble(Seconds * 100) / 100); Data->SetBoolField(TEXT("completed"), bDone);
			if (!bDone) { FMCPToolResult R = FMCPToolResult::Error(FString::Printf(TEXT("Délai dépassé : %d shader(s) encore en compilation"), ShaderJobs())); R.Data = Data; return R; }
			return FMCPToolResult::Success(FString::Printf(TEXT("Compilation terminée en %.2f s"), Seconds), Data);
		}
		if (Op == TEXT("compile"))
		{
			FString Path; P->TryGetStringField(TEXT("material"), Path);
			UMaterial* Mat = Cast<UMaterial>(LoadObject<UMaterialInterface>(nullptr, *Path));
			if (!Mat) return FMCPToolResult::Error(TEXT("Matériau introuvable (UMaterial attendu, pas une instance) : ") + Path);
			const double Start = FPlatformTime::Seconds();
			// Same as the material editor Apply: a real recompile of the shader map, then wait for it.
			Mat->ForceRecompileForRendering();
			FMaterialResource* Res = Mat->GetMaterialResource(GMaxRHIShaderPlatform);
			if (Res) Res->FinishCompilation();
			double Seconds = 0; const bool bDone = WaitAll(Timeout, Seconds);
			TArray<TSharedPtr<FJsonValue>> Errors;
			if (Res) for (const FString& E : Res->GetCompileErrors()) Errors.Add(MakeShared<FJsonValueString>(E));
			Data->SetStringField(TEXT("material"), Mat->GetPathName()); Data->SetArrayField(TEXT("errors"), Errors);
			Data->SetNumberField(TEXT("seconds"), FMath::RoundToDouble((FPlatformTime::Seconds() - Start) * 100) / 100); Data->SetBoolField(TEXT("completed"), bDone);
			Counts(Data, TEXT("after_"));
			if (Errors.Num()) { FMCPToolResult R = FMCPToolResult::Error(FString::Printf(TEXT("Le matériau ne compile pas : %d erreur(s)"), Errors.Num())); R.Data = Data; return R; }
			if (!bDone) { FMCPToolResult R = FMCPToolResult::Error(TEXT("Délai dépassé pendant la compilation")); R.Data = Data; return R; }
			return FMCPToolResult::Success(TEXT("Matériau compilé sans erreur"), Data);
		}
		return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : status, wait, compile"));
	}
};
