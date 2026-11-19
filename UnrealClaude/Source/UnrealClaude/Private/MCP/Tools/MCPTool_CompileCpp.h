// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/CppDiagnosticParser.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/OutputDevice.h"
#include "Internationalization/Regex.h"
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
	// Lot 16: the Live Coding console output (linker included) reaches the editor log under
	// LogLiveCoding. It is captured during the compile: a patch that fails to link (seen:
	// LNK2011 / LNK1120) is reported, and "reloaded" is never claimed then.
	struct FLiveCodingCapture : public FOutputDevice
	{
		FString Text;
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type, const FName& Category) override
		{
			if (Category == FName(TEXT("LogLiveCoding")) && Text.Len() < 4 * 1024 * 1024) { Text += V; Text += TEXT("\n"); }
		}
		virtual bool CanBeUsedOnAnyThread() const override { return true; }
	};
	// "<object or file> : [fatal ]error LNK1234: message" lines of the Live Coding output.
	static TArray<TSharedPtr<FJsonValue>> LinkErrors(const FString& Text)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		const FRegexPattern Pattern(TEXT("^\\s*(.+?)\\s*:\\s*(fatal error|error)\\s+(LNK\\d+)\\s*:\\s*(.*)$"));
		TArray<FString> Lines; Text.ParseIntoArrayLines(Lines);
		for (const FString& L : Lines)
		{
			FRegexMatcher M(Pattern, L);
			if (!M.FindNext()) continue;
			auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("file"), M.GetCaptureGroup(1)); O->SetStringField(TEXT("severity"), TEXT("error"));
			O->SetStringField(TEXT("code"), M.GetCaptureGroup(3)); O->SetStringField(TEXT("message"), M.GetCaptureGroup(4).TrimEnd());
			Out.Add(MakeShared<FJsonValueObject>(O)); if (Out.Num() >= 50) break;
		}
		return Out;
	}
	// Modules patched by Live Coding ("UnrealEditor-<Module>.patch_N.lib" created) and modules
	// whose patch failed to link ("...<Module>.patch_N.exe : fatal error"). A module in the
	// first list only was reloaded; one patch can link while another fails.
	static void PatchedModules(const FString& Text, TArray<FString>& Reloaded, TArray<FString>& Failed)
	{
		const FRegexPattern Patch(TEXT("UnrealEditor-([A-Za-z0-9_]+)\\.patch_\\d+\\.(lib|exe)"));
		TArray<FString> Lines; Text.ParseIntoArrayLines(Lines);
		for (const FString& L : Lines)
		{
			FRegexMatcher M(Patch, L);
			if (!M.FindNext()) continue;
			const FString Module = M.GetCaptureGroup(1);
			if (L.Contains(TEXT("error LNK")) || L.Contains(TEXT("fatal error"))) Failed.AddUnique(Module);
			else if (M.GetCaptureGroup(2) == TEXT("lib")) Reloaded.AddUnique(Module);
		}
		Reloaded.RemoveAll([&](const FString& Mod) { return Failed.Contains(Mod); });
	}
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
		FLiveCodingCapture Capture; if (GLog) GLog->AddOutputDevice(&Capture);
		LC->Compile(ELiveCodingCompileFlags::WaitForCompletion, &Result);
		if (GLog) GLog->RemoveOutputDevice(&Capture);
		const TArray<TSharedPtr<FJsonValue>> Links = LinkErrors(Capture.Text);
		// Live Coding may say "success" while a patch failed to link: never claim a reload then.
		if (Links.Num() && (Result == ELiveCodingCompileResult::Success || Result == ELiveCodingCompileResult::NoChanges)) Result = ELiveCodingCompileResult::Failure;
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
		TArray<FString> ReloadedModules, FailedModules; PatchedModules(Capture.Text, ReloadedModules, FailedModules);
		auto Strings = [](const TArray<FString>& A) { TArray<TSharedPtr<FJsonValue>> V; for (const FString& S : A) V.Add(MakeShared<FJsonValueString>(S)); return V; };
		Data->SetArrayField(TEXT("reloaded_modules"), Strings(ReloadedModules));
		Data->SetArrayField(TEXT("failed_modules"), Strings(FailedModules));
		if (Links.Num())
		{
			Data->SetArrayField(TEXT("link_errors"), Links);
			Data->SetStringField(TEXT("link_note"), ReloadedModules.Num()
				? TEXT("Correctif lié et chargé pour reloaded_modules seulement ; échec d'édition de liens pour failed_modules (leur ancien code tourne toujours). Si le code modifié est dans failed_modules : fermer l'éditeur, compiler avec UBT (même outil), relancer.")
				: TEXT("Le correctif Live Coding n'a pas pu être lié (voir link_errors) : l'ancien code tourne toujours. Fermer l'éditeur et compiler avec UBT (même outil), puis relancer l'éditeur."));
		}
		Data->SetStringField(TEXT("live_coding_output"), Capture.Text.Right(3000));
		Data->SetBoolField(TEXT("reloaded"), Result == ELiveCodingCompileResult::Success); Data->SetNumberField(TEXT("seconds"), Seconds);
		Data->SetStringField(TEXT("reloaded_note"), Result == ELiveCodingCompileResult::Success ? TEXT("Live Coding a lié et chargé le correctif, sans erreur d'édition de liens (reloaded_modules)") : Result == ELiveCodingCompileResult::NoChanges ? TEXT("Aucun changement : rien à recharger") : ReloadedModules.Num() ? TEXT("Rechargement partiel : voir reloaded_modules et failed_modules") : TEXT("Rien n'a été rechargé"));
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
