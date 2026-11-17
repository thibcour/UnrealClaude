// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace UnrealClaudeBlueprintBatch
{
inline bool ValidateValues(const TSharedRef<FJsonObject>& O, FString& Error)
{
    if (!O->HasField(TEXT("pin_values"))) return true;
    const TSharedPtr<FJsonObject>* Values = nullptr;
    if (!O->TryGetObjectField(TEXT("pin_values"),Values)) { Error = TEXT("pin_values must be an object"); return false; }
    for (const auto& Entry : (*Values)->Values)
        if (!Entry.Value || Entry.Value->Type != EJson::String) { Error = TEXT("Every pin value must be a string, including empty strings"); return false; }
    return true;
}
inline bool Validate(const TSharedRef<FJsonObject>& Params, FString& Error)
{
	const TArray<TSharedPtr<FJsonValue>>* Nodes = nullptr;
	if (!Params->TryGetArrayField(TEXT("nodes"), Nodes) || Nodes->IsEmpty() || Nodes->Num() > 256) { Error = TEXT("nodes must contain 1 to 256 node specifications"); return false; }
	for (int32 I = 0; I < Nodes->Num(); ++I)
	{
		const TSharedPtr<FJsonObject>* N = nullptr; FString Type;
		if (!(*Nodes)[I].IsValid() || !(*Nodes)[I]->TryGetObject(N) ||
			(!(*N)->TryGetStringField(TEXT("type"), Type) && !(*N)->TryGetStringField(TEXT("node_type"), Type)))
		{ Error = FString::Printf(TEXT("Node %d requires a nonempty type or node_type"), I); return false; }
        if (Type.IsEmpty()) (*N)->TryGetStringField(TEXT("node_type"),Type);
        if (Type.IsEmpty()) { Error = TEXT("Node type must not be empty"); return false; }
        if (!ValidateValues((*N).ToSharedRef(),Error)) return false;
        for (const TCHAR* Key : {TEXT("params"),TEXT("node_params")}) if ((*N)->HasField(Key))
        {
            const TSharedPtr<FJsonObject>* Nested = nullptr;
            if (!(*N)->TryGetObjectField(Key,Nested) || !ValidateValues((*Nested).ToSharedRef(),Error)) { if (Error.IsEmpty()) Error = TEXT("params/node_params must be an object"); return false; }
        }
		for (const TCHAR* Axis : {TEXT("pos_x"), TEXT("pos_y")}) if ((*N)->HasField(Axis))
		{
			double V = 0; if (!(*N)->TryGetNumberField(Axis, V) || !FMath::IsFinite(V) || FMath::Abs(V) > 10000000)
			{ Error = FString::Printf(TEXT("Node %d has an invalid position"), I); return false; }
		}

	}
	const TArray<TSharedPtr<FJsonValue>>* Connections = nullptr;
	if (!Params->HasField(TEXT("connections"))) return true;
	if (!Params->TryGetArrayField(TEXT("connections"), Connections) || Connections->Num() > 1000) { Error = TEXT("connections must be an array with at most 1000 entries"); return false; }
	for (int32 I = 0; I < Connections->Num(); ++I)
	{
		const TSharedPtr<FJsonObject>* C = nullptr;
		if (!(*Connections)[I] || !(*Connections)[I]->TryGetObject(C)) { Error = TEXT("Each connection must be an object"); return false; }
		for (const TCHAR* Key : {TEXT("from_pin"),TEXT("to_pin"),TEXT("source_pin"),TEXT("target_pin")})
			if ((*C)->HasField(Key) && !(*C)->HasTypedField<EJson::String>(Key)) { Error = TEXT("Pin names must be strings (empty means automatic exec pin)"); return false; }
		for (const auto& Pair : {TPair<const TCHAR*, const TCHAR*>(TEXT("from_node"), TEXT("source_node_id")), {TEXT("to_node"), TEXT("target_node_id")}})
		{
			const auto V = (*C)->TryGetField((*C)->HasField(Pair.Key) ? Pair.Key : Pair.Value);
			if (!V) { Error = FString::Printf(TEXT("Connection %d has a missing node reference"), I); return false; }
			if (V->Type == EJson::Number)
			{
				const double N = V->AsNumber();
				if (!FMath::IsFinite(N) || N < 0 || N >= Nodes->Num() || N != static_cast<int32>(N)) { Error = TEXT("Connection node index is outside the batch or is not an integer"); return false; }
			}
			else if (V->Type != EJson::String || V->AsString().IsEmpty()) { Error = TEXT("Connection node reference must be an index or nonempty node id"); return false; }
		}
	}
	return true;
}
}
