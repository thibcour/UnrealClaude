// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/BlueprintEditGuard.h"
#include "Verification/BlueprintTextService.h"
#include "Verification/TextExportCommon.h"
#include "BlueprintLoader.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Engine/Blueprint.h"
#include "UObject/UObjectHash.h"
#include "Verification/EngineCompat.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace UnrealClaudeBlueprintEdit
{
FMCPToolResult Run(UBlueprint* BP, const FString& Operation, TFunctionRef<FMCPToolResult()> Work)
{
	if (!IsInGameThread() || !BP || !GEditor || !GEditor->Trans || !GEditor->CanTransact())
		return FMCPToolResult::Error(TEXT("Blueprint edit requires an editor transaction buffer"));
	if (GEditor->IsTransactionActive())
		return FMCPToolResult::Error(TEXT("Another editor transaction is active; finish it before editing this Blueprint"));
	TStrongObjectPtr<UBlueprint> KeepAlive(BP);
	const FString Before = UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
	if (Before.Len() > 16*1024*1024) return FMCPToolResult::Error(TEXT("Blueprint exceeds the guarded edit snapshot limit"));
	const bool bWasDirty = BP->GetOutermost()->IsDirty();
	const bool bWasCompiled = BP->Status == BS_UpToDate || BP->Status == BS_UpToDateWithWarnings;
	const FString Context = TEXT("UnrealClaude.") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const int32 Transaction = GEditor->BeginTransaction(*Context,FText::FromString(TEXT("AI Blueprint: ")+Operation),BP);
	if (Transaction < 0) return FMCPToolResult::Error(TEXT("Could not begin an isolated Blueprint transaction"));
	// Record every source subobject before the tool can reconstruct pins, break
	// connections, or introduce conversion nodes. Pin state belongs to its node.
	TArray<UObject*> Objects; UnrealClaudeCompat::GetNestedObjectsWithOuter(BP,Objects); Objects.Add(BP);
	if (BP->GeneratedClass) if (UObject* CDO = BP->GeneratedClass->GetDefaultObject(false)) Objects.Add(CDO);
	for (UObject* Object : Objects) if (IsValid(Object)) { Object->SetFlags(RF_Transactional); Object->Modify(); }
	FMCPToolResult Result = Work();
	GEditor->EndTransaction();
	if (Result.bSuccess) return Result;
	if (!Result.Data) Result.Data = MakeShared<FJsonObject>();
	auto Rollback = MakeShared<FJsonObject>(); Result.Data->SetObjectField(TEXT("rollback"),Rollback);
	Rollback->SetBoolField(TEXT("attempted"),false); Rollback->SetBoolField(TEXT("source_restored"),false);
	Result.Data->SetBoolField(TEXT("partial_modification"),true);
	// EndTransaction may discard an empty record. Never fall through to undoing
	// the user's previous edit, nor undo while another nested transaction is open.
	if (GEditor->IsTransactionActive() || GEditor->Trans->GetUndoContext(false).Context != Context)
	{
		const bool bUnchanged = Before == UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
		Rollback->SetBoolField(TEXT("source_restored"),bUnchanged);
		Result.Data->SetBoolField(TEXT("partial_modification"),!bUnchanged);
		Rollback->SetStringField(TEXT("message"),TEXT("No matching completed transaction; another operation was not undone")); return Result;
	}
	Rollback->SetBoolField(TEXT("attempted"),true);
	if (!GEditor->UndoTransaction(false)) { Rollback->SetStringField(TEXT("message"),TEXT("Editor undo failed; inspect the Blueprint before retrying")); return Result; }
	const auto Compilation = FBlueprintLoader::CompileBlueprintWithResult(BP);
	const bool bSourceRestored = Before == UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
	const bool bRestored = bSourceRestored && (!bWasCompiled || Compilation.bSuccess);
	Rollback->SetBoolField(TEXT("source_restored"),bSourceRestored);
	Rollback->SetBoolField(TEXT("compile_after_restore"),Compilation.bSuccess);
	Rollback->SetBoolField(TEXT("restored"),bRestored);
	Result.Data->SetBoolField(TEXT("partial_modification"),!bRestored);
	if (bRestored) BP->GetOutermost()->SetDirtyFlag(bWasDirty);
	Rollback->SetStringField(TEXT("message"),bRestored ? TEXT("Previous Blueprint source restored and checked; original operation still failed") : TEXT("Rollback could not be fully verified; inspect the Blueprint before retrying"));
	return Result;
}
}
