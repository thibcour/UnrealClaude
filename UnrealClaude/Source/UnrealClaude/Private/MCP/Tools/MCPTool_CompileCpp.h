// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/CppDiagnosticParser.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "ILiveCodingModule.h"
#endif

// Compiles the project's C++ while the editor is open, with Live Coding, and says
// whether the new code was loaded. Live Coding drives UBT, whose log
// (%LOCALAPPDATA%\UnrealBuildTool\Log.txt) holds the compiler output: it is parsed into
// file / line / column / code / message. With the editor closed, the bridge itself
// runs UBT (same tool name, unreal_compile_cpp).
class FMCPTool_CompileCpp : public FMCPToolBase
{
	static FString UbtLog()
	{
		const FString Local = FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"));
		return Local.IsEmpty() ? FString() : FPaths::Combine(Local, TEXT("UnrealBuildTool"), TEXT("Log.txt"));
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("compile_cpp");
		I.Description = TEXT("Compile the project's C++ modules. Editor open: Live Coding (waits for the end), returns result (success, no_changes, failure...), reloaded (new code loaded in the running editor) and diagnostics [{file,line,column,severity,code,message}] read from the UBT log. Editor closed: the bridge runs UBT instead (same tool).");
		I.Parameters = { {TEXT("max_diagnostics"), TEXT("number"), TEXT("1..1000, default 200"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
#if PLATFORM_WINDOWS
		ILiveCodingModule* LC = FModuleManager::GetModulePtr<ILiveCodingModule>(LIVE_CODING_MODULE_NAME);
		if (!LC) return FMCPToolResult::Error(TEXT("Live Coding indisponible dans cet éditeur : fermer l'éditeur pour compiler avec UBT (même outil)"));
		if (!LC->IsEnabledForSession())
		{
			if (!LC->CanEnableForSession()) return FMCPToolResult::Error(TEXT("Live Coding ne peut pas être activé : ") + LC->GetEnableErrorText().ToString() + TEXT(" (éditeur lancé avec -NoLiveCoding ?)"));
			LC->EnableForSession(true);
		}
		if (LC->IsCompiling()) return FMCPToolResult::Error(TEXT("Une compilation Live Coding est déjà en cours"));
		double Max = 200; P->TryGetNumberField(TEXT("max_diagnostics"), Max);
		const FString Log = UbtLog(); const FDateTime Before = FDateTime::UtcNow();
		const double Start = FPlatformTime::Seconds();
		ELiveCodingCompileResult Result = ELiveCodingCompileResult::NotStarted;
		LC->Compile(ELiveCodingCompileFlags::WaitForCompletion, &Result);
		const double Seconds = FPlatformTime::Seconds() - Start;
		FString Name;
		switch (Result)
		{
		case ELiveCodingCompileResult::Success: Name = TEXT("success"); break;
		case ELiveCodingCompileResult::NoChanges: Name = TEXT("no_changes"); break;
		case ELiveCodingCompileResult::InProgress: Name = TEXT("in_progress"); break;
		case ELiveCodingCompileResult::CompileStillActive: Name = TEXT("compile_still_active"); break;
		case ELiveCodingCompileResult::NotStarted: Name = TEXT("not_started"); break;
		case ELiveCodingCompileResult::Failure: Name = TEXT("failure"); break;
		case ELiveCodingCompileResult::Cancelled: Name = TEXT("cancelled"); break;
		}
		auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("method"), TEXT("live_coding")); Data->SetStringField(TEXT("result"), Name);
		Data->SetBoolField(TEXT("reloaded"), Result == ELiveCodingCompileResult::Success); Data->SetNumberField(TEXT("seconds"), Seconds);
		Data->SetStringField(TEXT("reloaded_note"), Result == ELiveCodingCompileResult::Success ? TEXT("Live Coding annonce le correctif appliqué (son propre résultat ; l'exécution du nouveau code n'est pas vérifiée par l'outil)") : Result == ELiveCodingCompileResult::NoChanges ? TEXT("Aucun changement : rien à recharger") : TEXT("Rien n'a été rechargé"));
		// Compiler output: the UBT log written by this compile (ignored when older).
		FString Text;
		if (!Log.IsEmpty() && IFileManager::Get().GetTimeStamp(*Log) >= Before - FTimespan::FromSeconds(2) && FFileHelper::LoadFileToString(Text, *Log))
		{
			TSharedPtr<FJsonObject> Parsed = UnrealClaudeDiagnostics::ParseCppLog(Text, FMath::Clamp(static_cast<int32>(Max), 1, 1000));
			const TArray<TSharedPtr<FJsonValue>>* Diags = nullptr;
			if (Parsed && Parsed->TryGetArrayField(TEXT("diagnostics"), Diags)) Data->SetArrayField(TEXT("diagnostics"), *Diags);
			Data->SetStringField(TEXT("log_file"), Log);
			// UBT refusals that Live Coding reports only as "cancelled".
			if (Text.Contains(TEXT("LiveCodingLimitError")))
				Data->SetStringField(TEXT("reason"), TEXT("UBT refuse : la compilation Live Coding demande plus d'actions que la limite de Live Coding (souvent l'unity adaptatif ou une modification d'en-tête très inclus). Fermer l'éditeur et compiler avec UBT (même outil), ou désactiver bUseAdaptiveUnityBuild dans la cible éditeur."));
			int32 ResultAt = Text.Find(TEXT("Result: "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
			if (ResultAt != INDEX_NONE)
			{
				FString Line = Text.Mid(ResultAt + 8, 80); int32 End = INDEX_NONE;
				if (Line.FindChar(TEXT('\n'), End)) Line.LeftInline(End);
				Line.TrimEndInline(); Data->SetStringField(TEXT("ubt_result"), Line);
			}
		}
		else Data->SetStringField(TEXT("log_note"), TEXT("Journal UBT absent ou antérieur à cette compilation : pas de diagnostics"));
		const bool bOk = Result == ELiveCodingCompileResult::Success || Result == ELiveCodingCompileResult::NoChanges;
		if (bOk) return FMCPToolResult::Success(TEXT("Compilation Live Coding : ") + Name, Data);
		FMCPToolResult R = FMCPToolResult::Error(TEXT("Compilation Live Coding : ") + Name + TEXT(" (voir diagnostics)")); R.Data = Data; return R;
#else
		return FMCPToolResult::Error(TEXT("Live Coding n'existe que sous Windows : fermer l'éditeur pour compiler avec UBT"));
#endif
	}
};
