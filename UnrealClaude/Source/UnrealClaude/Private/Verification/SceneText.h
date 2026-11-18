// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q4).
// Readable scene file (schema unrealclaude.scene): one entry per actor of the open level,
// identified by its label (the name shown in the Outliner). Written with the same
// canonical JSON writer and the same property text as the asset_text level export.
//
// {
//   "schema": "unrealclaude.scene", "schema_version": 1, "level": "/Game/Maps/Reference",
//   "actors": [ { "label": "Cube", "class": "/Script/Engine.StaticMeshActor",
//                 "location": [0,0,50], "rotation": [0,45,0], "scale": [1,1,1],
//                 "mesh": "/Engine/BasicShapes/Cube.Cube", "material": "",
//                 "tags": [], "properties": { "bHidden": "True" },
//                 "components": { "LightComponent0": { "Intensity": "5000.000000" } } } ]
// }
// rotation = [pitch, yaw, roll] in degrees. In an applied file a missing field means
// "leave as is"; a present "properties" / component object is exact (a property not
// listed goes back to the class default).
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace UnrealClaudeScene
{
	struct FActorSpec
	{
		FString Label, Class;
		TOptional<FVector> Location, Scale;
		TOptional<FRotator> Rotation;
		TOptional<FString> Mesh, Material;
		TOptional<TArray<FString>> Tags;
		TOptional<TMap<FString, FString>> Properties;
		TMap<FString, TMap<FString, FString>> Components;
	};

	// 1/1000 precision, no "-0": the text stays stable from one export to the next.
	inline double Round(double V) { const double R = FMath::RoundToDouble(V * 1000.0) / 1000.0; return FMath::Abs(R) < 0.0005 ? 0.0 : R; }
	inline TSharedPtr<FJsonValue> Triple(double A, double B, double C)
	{
		return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(Round(A)), MakeShared<FJsonValueNumber>(Round(B)), MakeShared<FJsonValueNumber>(Round(C)) });
	}
	inline bool ReadTriple(const TSharedPtr<FJsonObject>& O, const TCHAR* Field, TOptional<FVector>& Out, FString& Error, const FString& Where)
	{
		if (!O->HasField(Field)) return true;
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (!O->TryGetArrayField(Field, A) || A->Num() != 3) { Error = Where + TEXT(" : ") + Field + TEXT(" doit être une liste de 3 nombres"); return false; }
		double V[3];
		for (int32 I = 0; I < 3; ++I) if (!(*A)[I]->TryGetNumber(V[I])) { Error = Where + TEXT(" : ") + Field + TEXT(" doit être une liste de 3 nombres"); return false; }
		Out = FVector(V[0], V[1], V[2]); return true;
	}
	inline bool ReadTextMap(const TSharedPtr<FJsonObject>& O, TMap<FString, FString>& Out, FString& Error, const FString& Where)
	{
		for (const auto& Pair : O->Values)
		{
			FString Text;
			// Type check first: TryGetString also turns true / 5 into text, which would hide a typo.
			if (!Pair.Value.IsValid() || Pair.Value->Type != EJson::String || !Pair.Value->TryGetString(Text)) { Error = Where + TEXT(" : la valeur de ") + FString(*Pair.Key) + TEXT(" doit être un texte (format de l'export, ex. \"True\", \"5000.000000\", \"(R=1,G=0,B=0,A=1)\")"); return false; }
			Out.Add(FString(*Pair.Key), Text);
		}
		return true;
	}

	// Reads and checks a scene file; errors name the actor (index and label) and the field.
	inline bool Parse(const TSharedPtr<FJsonObject>& Root, FString& Level, TArray<FActorSpec>& Out, FString& Error)
	{
		FString Schema;
		if (!Root.IsValid() || !Root->TryGetStringField(TEXT("schema"), Schema) || Schema != TEXT("unrealclaude.scene")) { Error = TEXT("schema doit valoir \"unrealclaude.scene\" (partir d'un fichier produit par scene export)"); return false; }
		Root->TryGetStringField(TEXT("level"), Level);
		const TArray<TSharedPtr<FJsonValue>>* Actors = nullptr;
		if (!Root->TryGetArrayField(TEXT("actors"), Actors)) { Error = TEXT("actors manquant : liste d'acteurs"); return false; }
		if (Actors->Num() > 20000) { Error = TEXT("Plus de 20000 acteurs : découper la scène (filter)"); return false; }
		TSet<FString> Seen;
		for (int32 I = 0; I < Actors->Num(); ++I)
		{
			const TSharedPtr<FJsonObject>* A = nullptr; FActorSpec S;
			FString Where = FString::Printf(TEXT("acteur %d"), I);
			if (!(*Actors)[I]->TryGetObject(A)) { Error = Where + TEXT(" : objet attendu"); return false; }
			if (!(*A)->TryGetStringField(TEXT("label"), S.Label) || S.Label.TrimStartAndEnd().IsEmpty()) { Error = Where + TEXT(" : label manquant"); return false; }
			Where += TEXT(" « ") + S.Label + TEXT(" »");
			if (Seen.Contains(S.Label)) { Error = Where + TEXT(" : label en double dans le fichier (chaque acteur doit avoir un label unique)"); return false; }
			Seen.Add(S.Label);
			if (!(*A)->TryGetStringField(TEXT("class"), S.Class) || S.Class.IsEmpty()) { Error = Where + TEXT(" : class manquante (ex. /Script/Engine.StaticMeshActor)"); return false; }
			TOptional<FVector> Rot;
			if (!ReadTriple(*A, TEXT("location"), S.Location, Error, Where) || !ReadTriple(*A, TEXT("rotation"), Rot, Error, Where) || !ReadTriple(*A, TEXT("scale"), S.Scale, Error, Where)) return false;
			if (Rot) S.Rotation = FRotator(Rot->X, Rot->Y, Rot->Z);
			FString Text;
			if ((*A)->HasField(TEXT("mesh"))) { if (!(*A)->TryGetStringField(TEXT("mesh"), Text)) { Error = Where + TEXT(" : mesh doit être un chemin d'asset ou \"\""); return false; } S.Mesh = Text; }
			if ((*A)->HasField(TEXT("material"))) { if (!(*A)->TryGetStringField(TEXT("material"), Text)) { Error = Where + TEXT(" : material doit être un chemin d'asset ou \"\""); return false; } S.Material = Text; }
			if ((*A)->HasField(TEXT("tags")))
			{
				const TArray<TSharedPtr<FJsonValue>>* T = nullptr; TArray<FString> Tags;
				if (!(*A)->TryGetArrayField(TEXT("tags"), T)) { Error = Where + TEXT(" : tags doit être une liste de textes"); return false; }
				for (const auto& V : *T) { if (!V->TryGetString(Text)) { Error = Where + TEXT(" : tags doit être une liste de textes"); return false; } Tags.Add(Text); }
				S.Tags = Tags;
			}
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if ((*A)->HasField(TEXT("properties")))
			{
				if (!(*A)->TryGetObjectField(TEXT("properties"), Obj)) { Error = Where + TEXT(" : properties doit être un objet {nom: texte}"); return false; }
				TMap<FString, FString> Props; if (!ReadTextMap(*Obj, Props, Error, Where + TEXT(" properties"))) return false; S.Properties = Props;
			}
			if ((*A)->HasField(TEXT("components")))
			{
				if (!(*A)->TryGetObjectField(TEXT("components"), Obj)) { Error = Where + TEXT(" : components doit être un objet {composant: {nom: texte}}"); return false; }
				for (const auto& Pair : (*Obj)->Values)
				{
					const TSharedPtr<FJsonObject>* C = nullptr; TMap<FString, FString> Props;
					if (!Pair.Value->TryGetObject(C)) { Error = Where + TEXT(" : composant ") + FString(*Pair.Key) + TEXT(" doit être un objet {nom: texte}"); return false; }
					if (!ReadTextMap(*C, Props, Error, Where + TEXT(" composant ") + FString(*Pair.Key))) return false;
					S.Components.Add(FString(*Pair.Key), Props);
				}
			}
			Out.Add(MoveTemp(S));
		}
		return true;
	}
}
