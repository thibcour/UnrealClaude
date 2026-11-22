// Copyright Natali Caggiano. MIT license; fork additions (lot 23).
// Duplicate one level actor, like Ctrl+D in the editor (Epic's toolsets add, move and remove
// actors but cannot duplicate one). Instanced meshes (ISM / HISM, scatter groups) keep every
// instance. Optional: new label, offset, and another static mesh for the copy (e.g. a light
// far-view version of the same 2 000 points). The reply reads the copy back: instance count
// and fingerprint per component, and checks every instance against the source moved by the offset.
#pragma once
#include "MCP/MCPToolBase.h"
#include "MCP/MCPParamValidator.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ScopedTransaction.h"
#include "Verification/InstanceInventory.h"

class FMCPTool_ActorCopy : public FMCPToolBase
{
	struct FGroup { FString Component, Mesh; TArray<FTransform> World; FString Fingerprint; };

	// World-space transforms; Shift moves them (the source moved by the copy's offset).
	static TArray<FGroup> InstanceGroups(AActor* A, const FVector& Shift = FVector::ZeroVector)
	{
		TArray<FGroup> Out; TInlineComponentArray<UInstancedStaticMeshComponent*> Comps; A->GetComponents(Comps);
		for (UInstancedStaticMeshComponent* C : Comps)
		{
			if (!C) continue;
			FGroup G; G.Component = C->GetName(); G.Mesh = C->GetStaticMesh() ? C->GetStaticMesh()->GetPathName() : FString();
			const int32 N = C->GetInstanceCount(); G.World.Reserve(N);
			for (int32 I = 0; I < N; ++I) { FTransform T; if (C->GetInstanceTransform(I, T, true)) { T.AddToTranslation(Shift); G.World.Add(T); } }
			G.Fingerprint = UnrealClaudeInstances::Fingerprint(G.World); Out.Add(MoveTemp(G));
		}
		return Out;
	}
	static TArray<TSharedPtr<FJsonValue>> GroupsJson(const TArray<FGroup>& Groups, const TArray<int32>* Mismatch = nullptr)
	{
		TArray<TSharedPtr<FJsonValue>> Rows;
		for (int32 I = 0; I < Groups.Num(); ++I)
		{
			const FGroup& G = Groups[I];
			auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("component"), G.Component); O->SetStringField(TEXT("mesh"), G.Mesh);
			O->SetNumberField(TEXT("count"), G.World.Num()); O->SetStringField(TEXT("fingerprint"), G.Fingerprint);
			if (Mismatch && Mismatch->IsValidIndex(I)) O->SetNumberField(TEXT("instances_not_matching_source"), (*Mismatch)[I]);
			Rows.Add(MakeShared<FJsonValueObject>(O));
		}
		return Rows;
	}
	static int64 Total(const TArray<FGroup>& Groups) { int64 N = 0; for (const FGroup& G : Groups) N += G.World.Num(); return N; }

public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("actor_copy");
		I.Description = TEXT("Duplicate a level actor (like Ctrl+D). Instanced meshes keep every instance. Optional new label (name), offset {x,y,z} in cm, and mesh: another static mesh for every mesh component of the copy (same instances, e.g. a light far-view model). Reply: copy label, instance count and fingerprint per component, every instance checked against the source moved by the offset.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("duplicate"), true},
			{TEXT("actor_name"), TEXT("string"), TEXT("label or name of the actor to copy"), true},
			{TEXT("name"), TEXT("string"), TEXT("label of the copy (must be free; default: given by the editor)"), false},
			{TEXT("offset"), TEXT("object"), TEXT("{x,y,z} in cm (default: same place)"), false},
			{TEXT("mesh"), TEXT("string"), TEXT("static mesh for the copy's mesh components"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}

	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op; P->TryGetStringField(TEXT("operation"), Op);
		if (Op != TEXT("duplicate")) return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : duplicate"));
		UWorld* World = nullptr; if (auto E = ValidateEditorContext(World)) return E.GetValue();
		if (GEditor && GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Une partie est en cours : l'arrêter d'abord"));
		FString ActorName; TOptional<FMCPToolResult> Error;
		if (!ExtractActorName(P, TEXT("actor_name"), ActorName, Error)) return Error.GetValue();
		AActor* Source = FindActorByNameOrLabel(World, ActorName);
		if (!Source) return ActorNotFoundError(ActorName);

		// Everything is checked before the copy exists.
		FString NewLabel; P->TryGetStringField(TEXT("name"), NewLabel);
		if (!NewLabel.IsEmpty())
			for (TActorIterator<AActor> It(World); It; ++It)
				if (It->GetActorLabel() == NewLabel) return FMCPToolResult::Error(TEXT("Le nom « ") + NewLabel + TEXT(" » est déjà pris dans la carte (rien n'a été copié)"));
		FVector Offset = FVector::ZeroVector; const TSharedPtr<FJsonObject>* OffsetObj = nullptr;
		if (P->TryGetObjectField(TEXT("offset"), OffsetObj)) { (*OffsetObj)->TryGetNumberField(TEXT("x"), Offset.X); (*OffsetObj)->TryGetNumberField(TEXT("y"), Offset.Y); (*OffsetObj)->TryGetNumberField(TEXT("z"), Offset.Z); }
		FString MeshPath; UStaticMesh* Mesh = nullptr;
		if (P->TryGetStringField(TEXT("mesh"), MeshPath) && !MeshPath.IsEmpty())
		{
			FString PathError;
			if (!FMCPParamValidator::ValidateReadableAssetPath(MeshPath, PathError)) return FMCPToolResult::Error(TEXT("mesh : ") + PathError);
			Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath);
			if (!Mesh) return FMCPToolResult::Error(TEXT("mesh introuvable : ") + MeshPath + TEXT(" (rien n'a été copié)"));
		}
		UEditorActorSubsystem* Actors = GEditor ? GEditor->GetEditorSubsystem<UEditorActorSubsystem>() : nullptr;
		if (!Actors) return FMCPToolResult::Error(TEXT("Sous-système d'acteurs de l'éditeur indisponible"));

		const TArray<FGroup> SourceGroups = InstanceGroups(Source);
		const TArray<FGroup> Expected = InstanceGroups(Source, Offset);
		FScopedTransaction Tx(FText::FromString(TEXT("AI duplicate actor")));
		AActor* Copy = Actors->DuplicateActor(Source, World, Offset);
		if (!Copy) return FMCPToolResult::Error(TEXT("La copie a échoué (acteur non duplicable ?)"));
		if (!NewLabel.IsEmpty()) Copy->SetActorLabel(NewLabel);
		int32 MeshChanged = 0;
		if (Mesh)
		{
			TInlineComponentArray<UStaticMeshComponent*> Comps; Copy->GetComponents(Comps);
			for (UStaticMeshComponent* C : Comps) if (C) { C->Modify(); C->SetStaticMesh(Mesh); ++MeshChanged; }
		}
		MarkActorDirty(Copy);

		const TArray<FGroup> CopyGroups = InstanceGroups(Copy);
		TArray<int32> Mismatch; int64 BadTotal = 0;
		bool bSame = Expected.Num() == CopyGroups.Num();
		for (int32 I = 0; I < CopyGroups.Num(); ++I)
		{
			const int32 Bad = Expected.IsValidIndex(I) ? UnrealClaudeInstances::CountMismatches(Expected[I].World, CopyGroups[I].World) : CopyGroups[I].World.Num();
			Mismatch.Add(Bad); BadTotal += Bad; if (Bad) bSame = false;
		}
		auto Data = MakeShared<FJsonObject>();
		Data->SetStringField(TEXT("source"), Source->GetActorLabel()); Data->SetStringField(TEXT("actor"), Copy->GetActorLabel()); Data->SetStringField(TEXT("class"), Copy->GetClass()->GetPathName());
		const FVector L = Copy->GetActorLocation();
		Data->SetStringField(TEXT("location_cm"), FString::Printf(TEXT("%.0f,%.0f,%.0f"), L.X, L.Y, L.Z));
		Data->SetNumberField(TEXT("mesh_components_changed"), MeshChanged);
		Data->SetArrayField(TEXT("source_instances"), GroupsJson(SourceGroups)); Data->SetArrayField(TEXT("instances"), GroupsJson(CopyGroups, &Mismatch));
		Data->SetNumberField(TEXT("total_instances"), static_cast<double>(Total(CopyGroups)));
		Data->SetBoolField(TEXT("same_instances_as_source"), bSame);
		Data->SetStringField(TEXT("comparison"), TEXT("every instance of the copy against the source moved by the offset, within 0.5 cm, 0.05 degree, 0.001 scale (world space)"));
		FString Msg = FString::Printf(TEXT("Copie « %s » de « %s »"), *Copy->GetActorLabel(), *Source->GetActorLabel());
		if (CopyGroups.Num()) Msg += FString::Printf(TEXT(", %lld instance(s)%s"), Total(CopyGroups), bSame ? TEXT(", mêmes positions que la source") : *FString::Printf(TEXT(" ; ATTENTION %lld instance(s) différente(s) de la source"), BadTotal));
		if (MeshChanged) Msg += FString::Printf(TEXT(", modèle remplacé sur %d composant(s)"), MeshChanged);
		if (!bSame && SourceGroups.Num()) { FMCPToolResult R = FMCPToolResult::Error(Msg); R.Data = Data; return R; }
		return FMCPToolResult::Success(Msg, Data);
	}
};
