// Copyright Natali Caggiano. MIT license; fork additions.
#include "MCP/Tools/MCPTool_Batch.h"
#include "MCP/MCPToolRegistry.h"
#include "MCP/MCPParamHelp.h"
#include "Editor/Transactor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

namespace
{
	const TMap<FString, FString>& ActionTools()
	{
		static const TMap<FString, FString> Map = {
			{TEXT("spawn"), TEXT("spawn_actor")}, {TEXT("set_property"), TEXT("set_property")},
			{TEXT("move"), TEXT("move_actor")}, {TEXT("delete"), TEXT("delete_actors")}};
		return Map;
	}
	// Snapshot of actor names and transforms, to verify a rollback for real.
	TMap<FString, FTransform> Snapshot(UWorld* World)
	{
		TMap<FString, FTransform> Out;
		for (TActorIterator<AActor> It(World); It; ++It) if (IsValid(*It)) Out.Add(It->GetPathName(), It->GetActorTransform());
		return Out;
	}
}

FMCPToolResult FMCPTool_Batch::Execute(const TSharedRef<FJsonObject>& P)
{
	UWorld* World = nullptr;
	if (auto Error = ValidateEditorContext(World)) return Error.GetValue();
	const TArray<TSharedPtr<FJsonValue>>* Actions = nullptr;
	if (!P->TryGetArrayField(TEXT("actions"), Actions) || Actions->IsEmpty() || Actions->Num() > 100)
		return FMCPToolResult::Error(TEXT("actions manquant : liste de 1 à 100 actions {action: spawn|set_property|move|delete, ...}"));
	if (!GEditor || !GEditor->Trans || !GEditor->CanTransact())
		return FMCPToolResult::Error(TEXT("batch demande le tampon d'annulation de l'éditeur"));
	if (GEditor->IsTransactionActive())
		return FMCPToolResult::Error(TEXT("Une autre transaction de l'éditeur est ouverte : la terminer avant batch"));

	// Validate everything before touching the level.
	TArray<TPair<IMCPTool*, TSharedRef<FJsonObject>>> Steps;
	for (int32 I = 0; I < Actions->Num(); ++I)
	{
		const TSharedPtr<FJsonObject>* Action = nullptr;
		FString Kind;
		if (!(*Actions)[I]->TryGetObject(Action) || !(*Action)->TryGetStringField(TEXT("action"), Kind) || !ActionTools().Contains(Kind))
			return FMCPToolResult::Error(FString::Printf(TEXT("Action %d invalide : champ action = spawn, set_property, move ou delete"), I));
		IMCPTool* Tool = Registry ? Registry->FindTool(ActionTools()[Kind]) : nullptr;
		if (!Tool) return FMCPToolResult::Error(FString::Printf(TEXT("Action %d : outil %s indisponible"), I, *ActionTools()[Kind]));
		TSharedRef<FJsonObject> Params = MakeShared<FJsonObject>(**Action);
		Params->RemoveField(TEXT("action"));
		Steps.Emplace(Tool, Params);
	}

	FString Description; P->TryGetStringField(TEXT("description"), Description);
	const TMap<FString, FTransform> Before = Snapshot(World);
	const FString Context = TEXT("UnrealClaude.Batch.") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	if (GEditor->BeginTransaction(*Context, FText::FromString(TEXT("AI batch: ") + (Description.IsEmpty() ? FString::Printf(TEXT("%d actions"), Steps.Num()) : Description)), nullptr) < 0)
		return FMCPToolResult::Error(TEXT("Impossible d'ouvrir la transaction du lot"));

	TArray<TSharedPtr<FJsonValue>> Done;
	int32 FailedIndex = INDEX_NONE; FString FailedMessage;
	for (int32 I = 0; I < Steps.Num(); ++I)
	{
		const FMCPToolInfo Info = Steps[I].Key->GetInfo();
		UnrealClaudeParamHelp::ApplyAliases(Info, Info.Name, Steps[I].Value);
		FMCPToolResult R = Steps[I].Key->Execute(Steps[I].Value);
		UnrealClaudeParamHelp::ExplainError(Info, Steps[I].Value, R);
		auto Row = MakeShared<FJsonObject>(); Row->SetNumberField(TEXT("index"), I); Row->SetStringField(TEXT("tool"), Info.Name);
		Row->SetBoolField(TEXT("success"), R.bSuccess); Row->SetStringField(TEXT("message"), R.Message.Left(500));
		Done.Add(MakeShared<FJsonValueObject>(Row));
		if (!R.bSuccess) { FailedIndex = I; FailedMessage = R.Message; break; }
	}
	GEditor->EndTransaction();

	auto Data = MakeShared<FJsonObject>(); Data->SetArrayField(TEXT("results"), Done); Data->SetNumberField(TEXT("count"), Steps.Num());
	if (FailedIndex == INDEX_NONE)
	{
		Data->SetBoolField(TEXT("undoable_as_one_step"), true);
		MarkWorldDirty(World);
		FMCPToolResult Ok = FMCPToolResult::Success(FString::Printf(TEXT("%d actions appliquées en une transaction (annulable d'un bloc)"), Steps.Num()), Data);
		return Ok;
	}

	// Roll back the whole block, but never undo an unrelated user transaction.
	bool bUndone = false;
	if (!GEditor->IsTransactionActive() && GEditor->Trans->GetUndoContext(false).Context == Context) bUndone = GEditor->UndoTransaction(false);
	// Verify for real: same actors, same transforms as before the batch.
	const TMap<FString, FTransform> After = Snapshot(World);
	TArray<FString> Leftovers;
	for (const auto& Pair : After) if (!Before.Contains(Pair.Key)) Leftovers.Add(Pair.Key);
	for (const auto& Pair : Before)
	{
		const FTransform* Now = After.Find(Pair.Key);
		if (!Now) Leftovers.Add(Pair.Key + TEXT(" (manquant)"));
		else if (!Now->Equals(Pair.Value, 0.01)) Leftovers.Add(Pair.Key + TEXT(" (transformation différente)"));
	}
	auto Rollback = MakeShared<FJsonObject>(); Rollback->SetBoolField(TEXT("undo_done"), bUndone);
	Rollback->SetBoolField(TEXT("restored"), bUndone && Leftovers.IsEmpty());
	TArray<TSharedPtr<FJsonValue>> L; for (const FString& S : Leftovers) L.Add(MakeShared<FJsonValueString>(S));
	Rollback->SetArrayField(TEXT("differences"), L);
	Data->SetObjectField(TEXT("rollback"), Rollback); Data->SetNumberField(TEXT("failed_index"), FailedIndex);
	FMCPToolResult Err = FMCPToolResult::Error(FString::Printf(TEXT("Action %d échouée : %s. %s"), FailedIndex, *FailedMessage,
		bUndone && Leftovers.IsEmpty() ? TEXT("Tout le lot a été annulé.") : TEXT("ANNULATION INCOMPLÈTE : vérifier le niveau (voir rollback.differences).")));
	Err.Data = Data;
	return Err;
}
