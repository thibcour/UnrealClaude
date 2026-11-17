// Copyright Natali Caggiano. MIT license; fork additions.
#include "CppDiagnosticParser.h"
#include "Internationalization/Regex.h"
#include "Dom/JsonValue.h"

TSharedPtr<FJsonObject> UnrealClaudeDiagnostics::ParseCppLog(const FString& Text, int32 MaxDiagnostics)
{
	MaxDiagnostics = FMath::Clamp(MaxDiagnostics, 1, 1000);
	const FString Severity = TEXT("(fatal error|error|warning|erreur fatale|erreur|avertissement)");
	const FString Tail = TEXT("\\s*([A-Z][A-Z0-9]+)?\\s*:\\s*(.*)$");
	const FRegexPattern Msvc(TEXT("(?i)^(.+)\\(([0-9]+)(?:,\\s*([0-9]+))?\\)\\s*:\\s*") + Severity + Tail);
	const FRegexPattern Clang(TEXT("(?i)^(.+?):([0-9]+):(?:([0-9]+):)?\\s*") + Severity + Tail);
	const FRegexPattern Other(TEXT("(?i)^(?:(.*?)\\s*:\\s*)?") + Severity + Tail);
	const FRegexPattern Environment(TEXT("^(Platform [A-Za-z0-9_]+ is not a valid platform to build\\..*|Unable to find a valid installation of Visual Studio.*|No Windows SDK installation found.*|Unable to instantiate module .*Could not find NetFxSDK install dir.*)$"));
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines, false);
	TArray<TSharedPtr<FJsonValue>> Items;
	TSet<FString> Seen;
	int32 Errors = 0, Warnings = 0;
	for (const FString& Raw : Lines)
	{
		FString Line = Raw.TrimStartAndEnd();
		FRegexMatcher A(Msvc, Line), B(Clang, Line), C(Other, Line), D(Environment, Line);
		FRegexMatcher* Match = nullptr;
		bool bLocated = false, bEnvironment = false;
		if (A.FindNext()) { Match = &A; bLocated = true; }
		else if (B.FindNext()) { Match = &B; bLocated = true; }
		else if (C.FindNext()) { Match = &C; }
		else if (D.FindNext()) { Match = &D; bEnvironment = true; }
		if (!Match) continue;
		const FString File = bEnvironment ? FString() : Match->GetCaptureGroup(1).TrimStartAndEnd();
		const FString LineNumber = bLocated ? Match->GetCaptureGroup(2) : FString();
		const FString Column = bLocated ? Match->GetCaptureGroup(3) : FString();
		const FString Kind = bEnvironment ? TEXT("error") : Match->GetCaptureGroup(bLocated ? 4 : 2).ToLower();
		const FString Code = bEnvironment ? FString() : Match->GetCaptureGroup(bLocated ? 5 : 3);
		const FString Message = Match->GetCaptureGroup(bEnvironment ? 1 : (bLocated ? 6 : 4));
		const bool bWarning = Kind == TEXT("warning") || Kind == TEXT("avertissement");
		// Deduplicate compiler output repeated by UAT's final summary.
		const FString Key = File + TEXT("|") + LineNumber + TEXT("|") + Column + TEXT("|") + Kind + TEXT("|") + Code + TEXT("|") + Message;
		if (Seen.Contains(Key)) continue;
		Seen.Add(Key);
		bWarning ? ++Warnings : ++Errors;
		if (Items.Num() >= MaxDiagnostics) continue;
		TSharedPtr<FJsonObject> Item = MakeShared<FJsonObject>();
		if (File.IsEmpty()) Item->SetField(TEXT("file"), MakeShared<FJsonValueNull>());
		else Item->SetStringField(TEXT("file"), File);
		if (LineNumber.IsEmpty()) Item->SetField(TEXT("line"), MakeShared<FJsonValueNull>());
		else Item->SetNumberField(TEXT("line"), FCString::Atoi(*LineNumber));
		if (Column.IsEmpty()) Item->SetField(TEXT("column"), MakeShared<FJsonValueNull>());
		else Item->SetNumberField(TEXT("column"), FCString::Atoi(*Column));
		Item->SetStringField(TEXT("severity"), bWarning ? TEXT("warning") : TEXT("error"));
		Item->SetStringField(TEXT("code"), Code);
		Item->SetStringField(TEXT("message"), Message);
		Item->SetStringField(TEXT("raw"), Raw);
		Items.Add(MakeShared<FJsonValueObject>(Item));
	}
	TSharedPtr<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetArrayField(TEXT("diagnostics"), Items);
	Result->SetNumberField(TEXT("error_count"), Errors);
	Result->SetNumberField(TEXT("warning_count"), Warnings);
	Result->SetBoolField(TEXT("truncated"), Errors + Warnings > Items.Num());
	Result->SetStringField(TEXT("scope"), TEXT("Recognized MSVC, Clang, UHT and linker diagnostics; consult the complete build log for other output."));
	return Result;
}
