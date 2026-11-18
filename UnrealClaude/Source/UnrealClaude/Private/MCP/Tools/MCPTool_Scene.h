// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q4).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/SceneText.h"
#include "Verification/TextExportCommon.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "ActorEditorUtils.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// The open level as a readable text file, and back: export writes it, apply makes the
// level match a (modified) file - create, modify, delete - in one undoable transaction,
// dry_run lists the changes without making them, undo reverts the last apply.
class FMCPTool_Scene : public FMCPToolBase
{
	using FProps = TMap<FString, FString>;

	static bool Editable(const FProperty* P)
	{
		return P->ArrayDim == 1 && P->HasAnyPropertyFlags(CPF_Edit)
			&& !P->HasAnyPropertyFlags(CPF_EditConst | CPF_Transient | CPF_DuplicateTransient | CPF_Deprecated | CPF_DisableEditOnInstance | CPF_SkipSerialization)
			&& !P->ContainsInstancedObjectProperty();
	}
	// Fields written elsewhere in the entry (transform, mesh, material, tags).
	static bool Skipped(const UObject* Obj, const FProperty* P)
	{
		const FName N = P->GetFName();
		if (Obj->IsA<AActor>()) return N == TEXT("Tags");
		if (const USceneComponent* S = Cast<USceneComponent>(Obj))
			if (S->GetOwner() && S->GetOwner()->GetRootComponent() == S && (N == TEXT("RelativeLocation") || N == TEXT("RelativeRotation") || N == TEXT("RelativeScale3D"))) return true;
		if (Obj->IsA<UStaticMeshComponent>() && (N == TEXT("StaticMesh") || N == TEXT("OverrideMaterials"))) return true;
		return false;
	}
	// ExportTextItem_Direct, like the level export: ExportText_InContainer without a delta writes
	// nothing for a value equal to zero (a false bool came out as "").
	static FString Text(const FProperty* P, UObject* Obj) { FString T; P->ExportTextItem_Direct(T, P->ContainerPtrToValuePtr<void>(Obj), nullptr, Obj, PPF_None); return T; }
	// Editable properties whose value differs from the archetype (class default or component template).
	static FProps Diffs(UObject* Obj)
	{
		FProps Out; UObject* Arch = Obj->GetArchetype();
		for (TFieldIterator<FProperty> It(Obj->GetClass()); It; ++It)
			if (Editable(*It) && !Skipped(Obj, *It) && !(Arch && It->Identical_InContainer(Obj, Arch, 0, PPF_None))) Out.Add(It->GetName(), Text(*It, Obj));
		return Out;
	}
	static TSharedRef<FJsonObject> PropsJson(const FProps& P) { auto O = MakeShared<FJsonObject>(); for (const auto& Pair : P) O->SetStringField(Pair.Key, Pair.Value); return O; }
	static UStaticMeshComponent* MeshOf(AActor* A) { return A->FindComponentByClass<UStaticMeshComponent>(); }
	static FString PathOf(const UObject* O) { return O ? O->GetPathName() : FString(); }
	static FString MaterialOf(UStaticMeshComponent* M) { return M && M->OverrideMaterials.Num() > 0 ? PathOf(M->OverrideMaterials[0]) : FString(); }
	static FString TripleText(const FVector& V) { using namespace UnrealClaudeScene; return FString::Printf(TEXT("[%g, %g, %g]"), Round(V.X), Round(V.Y), Round(V.Z)); }
	static bool SameTriple(const FVector& A, const FVector& B) { using namespace UnrealClaudeScene; return Round(A.X) == Round(B.X) && Round(A.Y) == Round(B.Y) && Round(A.Z) == Round(B.Z); }
	static FVector RotVec(const FRotator& R) { return FVector(R.Pitch, R.Yaw, R.Roll); }

	// Actors the scene covers: persistent level, listed in the Outliner, not the world
	// settings nor the builder brush; optionally only labels starting with Filter.
	static bool InScope(AActor* A, const FString& Filter)
	{
		return IsValid(A) && !A->HasAnyFlags(RF_Transient) && !A->IsA<AWorldSettings>() && !FActorEditorUtils::IsABuilderBrush(A)
			&& A->IsListedInSceneOutliner() && (Filter.IsEmpty() || A->GetActorLabel().StartsWith(Filter));
	}
	static bool Collect(UWorld* World, const FString& Filter, TMap<FString, AActor*>& Out, FString& Error)
	{
		TArray<FString> Dups;
		for (AActor* A : World->PersistentLevel->Actors)
			if (A && InScope(A, Filter)) { if (Out.Contains(A->GetActorLabel())) Dups.AddUnique(A->GetActorLabel()); else Out.Add(A->GetActorLabel(), A); }
		if (Dups.Num()) { Error = TEXT("Labels en double dans le niveau : ") + FString::Join(Dups, TEXT(", ")) + TEXT(" (renommer ces acteurs : le label identifie l'acteur dans le fichier)"); return false; }
		return true;
	}
	static TSharedRef<FJsonObject> Describe(AActor* A)
	{
		using namespace UnrealClaudeScene;
		auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("label"), A->GetActorLabel()); O->SetStringField(TEXT("class"), A->GetClass()->GetPathName());
		const FVector L = A->GetActorLocation(), S = A->GetActorScale3D(); const FRotator R = A->GetActorRotation();
		O->SetField(TEXT("location"), Triple(L.X, L.Y, L.Z)); O->SetField(TEXT("rotation"), Triple(R.Pitch, R.Yaw, R.Roll)); O->SetField(TEXT("scale"), Triple(S.X, S.Y, S.Z));
		if (UStaticMeshComponent* M = MeshOf(A)) { O->SetStringField(TEXT("mesh"), PathOf(M->GetStaticMesh())); O->SetStringField(TEXT("material"), MaterialOf(M)); }
		TArray<TSharedPtr<FJsonValue>> Tags; for (const FName& T : A->Tags) Tags.Add(MakeShared<FJsonValueString>(T.ToString()));
		O->SetArrayField(TEXT("tags"), Tags);
		O->SetObjectField(TEXT("properties"), PropsJson(Diffs(A)));
		auto Comps = MakeShared<FJsonObject>();
		TInlineComponentArray<UActorComponent*> Cs; A->GetComponents(Cs);
		for (UActorComponent* C : Cs) if (C && !C->IsEditorOnly()) { const FProps D = Diffs(C); if (D.Num()) Comps->SetObjectField(C->GetName(), PropsJson(D)); }
		O->SetObjectField(TEXT("components"), Comps);
		return O;
	}
	static TSharedRef<FJsonObject> Scene(UWorld* World, const TMap<FString, AActor*>& Actors)
	{
		auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("schema"), TEXT("unrealclaude.scene")); O->SetNumberField(TEXT("schema_version"), 1);
		O->SetStringField(TEXT("level"), World->GetOutermost()->GetName());
		O->SetStringField(TEXT("coverage"), TEXT("Actors of the persistent level listed in the Outliner, by label: class, transform, static mesh and material slot 0, tags, editable properties that differ from the class defaults (actor and components, as export text). Not covered: streaming/World Partition cells, components added on one instance, other material slots, object references to subobjects."));
		TArray<FString> Labels; Actors.GetKeys(Labels); Labels.Sort();
		TArray<TSharedPtr<FJsonValue>> Rows; for (const FString& L : Labels) Rows.Add(MakeShared<FJsonValueObject>(Describe(Actors[L])));
		O->SetArrayField(TEXT("actors"), Rows); return O;
	}
	// Same canonical writer as the level export; numbers are written as rounded ("-22.99",
	// not "-22.989999999999998"): a line holding only a number is rewritten.
	static FString SceneText(const TSharedRef<FJsonObject>& S)
	{
		FString All = UnrealClaudeText::Canonical(S); All.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
		TArray<FString> Lines; All.ParseIntoArray(Lines, TEXT("\n"), false);
		for (FString& L : Lines)
		{
			FString Body = L.TrimStartAndEnd(); const bool bComma = Body.EndsWith(TEXT(",")); if (bComma) Body.LeftChopInline(1);
			if (Body.IsEmpty() || !Body.IsNumeric() || !Body.Contains(TEXT("."))) continue;
			FString Clean = FString::Printf(TEXT("%.3f"), UnrealClaudeScene::Round(FCString::Atod(*Body)));
			while (Clean.EndsWith(TEXT("0"))) Clean.LeftChopInline(1);
			if (Clean.EndsWith(TEXT("."))) Clean.LeftChopInline(1);
			if (Clean == TEXT("-0")) Clean = TEXT("0");
			L = L.Left(L.Len() - L.TrimStart().Len()) + Clean + (bComma ? TEXT(",") : TEXT(""));
		}
		// Same line ends as the other text exports (the platform's: CRLF on Windows).
		return FString::Join(Lines, LINE_TERMINATOR);
	}
	static bool WriteText(const FString& File, const FString& Text, FString& Error)
	{
		FString Existing; if (FFileHelper::LoadFileToString(Existing, *File) && Existing == Text) return true;
		if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true) || !FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { Error = TEXT("Écriture impossible : ") + File; return false; }
		return true;
	}
	static bool ProjectPath(const FString& In, const FString& Default, FString& Out, FString& Error)
	{
		Out = In.IsEmpty() ? Default : (FPaths::IsRelative(In) ? FPaths::Combine(FPaths::ProjectDir(), In) : In);
		Out = FPaths::ConvertRelativePathToFull(Out); FPaths::NormalizeFilename(Out);
		FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()); FPaths::NormalizeDirectoryName(Root); Root += TEXT("/");
		if (!Out.StartsWith(Root) || Out.Contains(TEXT(".."))) { Error = TEXT("Le fichier de scène doit être dans le dossier du projet"); return false; }
		return true;
	}

	struct FPlan
	{
		TArray<TSharedPtr<FJsonValue>> Changes; int32 Created = 0, Updated = 0, Deleted = 0;
		void Add(const FString& Action, const FString& Label, const FString& Field = FString(), const FString& From = FString(), const FString& To = FString())
		{
			auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("action"), Action); O->SetStringField(TEXT("label"), Label);
			if (!Field.IsEmpty()) { O->SetStringField(TEXT("field"), Field); O->SetStringField(TEXT("from"), From.Left(300)); O->SetStringField(TEXT("to"), To.Left(300)); }
			Changes.Add(MakeShared<FJsonValueObject>(O));
		}
	};

	// Sets one object's properties to exactly Wanted (others back to the archetype value).
	static bool SyncProps(UObject* Obj, const FProps& Wanted, const FString& Label, const FString& Prefix, bool bApply, FPlan& Plan, FString& Error)
	{
		const FProps Now = Diffs(Obj); UObject* Arch = Obj->GetArchetype();
		for (const auto& W : Wanted)
		{
			FProperty* P = Obj->GetClass()->FindPropertyByName(FName(*W.Key));
			if (!P || !Editable(P) || Skipped(Obj, P)) { Error = Label + TEXT(" : propriété ") + Prefix + W.Key + TEXT(" inconnue ou non modifiable ici"); return false; }
			const FString Cur = Text(P, Obj);
			if (Cur == W.Value) continue;
			Plan.Add(TEXT("update"), Label, Prefix + W.Key, Cur, W.Value);
			if (bApply)
			{
				Obj->Modify(); Obj->PreEditChange(P);
				if (!P->ImportText_Direct(*W.Value, P->ContainerPtrToValuePtr<void>(Obj), Obj, PPF_None)) { Error = Label + TEXT(" : valeur refusée pour ") + Prefix + W.Key + TEXT(" : ") + W.Value; return false; }
				FPropertyChangedEvent E(P, EPropertyChangeType::ValueSet); Obj->PostEditChangeProperty(E);
			}
		}
		for (const auto& N : Now)
		{
			if (Wanted.Contains(N.Key) || !Arch) continue;
			FProperty* P = Obj->GetClass()->FindPropertyByName(FName(*N.Key));
			Plan.Add(TEXT("update"), Label, Prefix + N.Key, N.Value, TEXT("(valeur par défaut) ") + Text(P, Arch));
			if (bApply) { Obj->Modify(); Obj->PreEditChange(P); P->CopyCompleteValue_InContainer(Obj, Arch); FPropertyChangedEvent E(P, EPropertyChangeType::ValueSet); Obj->PostEditChangeProperty(E); }
		}
		return true;
	}

	// Compares the level with the file; with bApply, also makes the changes (inside the caller's transaction).
	bool Sync(UWorld* World, const TArray<UnrealClaudeScene::FActorSpec>& Specs, const FString& Filter, bool bDeleteMissing, bool bApply, FPlan& Plan, FString& Error) const
	{
		TMap<FString, AActor*> Actors; if (!Collect(World, Filter, Actors, Error)) return false;
		TSet<FString> InFile;
		for (const UnrealClaudeScene::FActorSpec& S : Specs)
		{
			InFile.Add(S.Label);
			if (!Filter.IsEmpty() && !S.Label.StartsWith(Filter)) { Error = S.Label + TEXT(" : label hors du filtre « ") + Filter + TEXT(" »"); return false; }
			AActor* A = Actors.FindRef(S.Label);
			TOptional<FMCPToolResult> ClassError;
			UClass* Class = LoadActorClass(S.Class, ClassError);
			if (!Class) { Error = S.Label + TEXT(" : classe introuvable ") + S.Class; return false; }
			UStaticMesh* Mesh = nullptr; UMaterialInterface* Material = nullptr;
			if (S.Mesh && !S.Mesh->IsEmpty() && !(Mesh = LoadObject<UStaticMesh>(nullptr, **S.Mesh))) { Error = S.Label + TEXT(" : mesh introuvable ") + *S.Mesh; return false; }
			if (S.Material && !S.Material->IsEmpty() && !(Material = LoadObject<UMaterialInterface>(nullptr, **S.Material))) { Error = S.Label + TEXT(" : material introuvable ") + *S.Material; return false; }
			if (A && A->GetClass() != Class)
			{
				Plan.Add(TEXT("replace"), S.Label, TEXT("class"), A->GetClass()->GetPathName(), S.Class); ++Plan.Deleted;
				if (bApply) { A->Modify(); World->EditorDestroyActor(A, true); }
				A = nullptr;
			}
			if (!A)
			{
				Plan.Add(TEXT("create"), S.Label, TEXT("class"), FString(), S.Class); ++Plan.Created;
				if (!bApply) continue;
				World->PersistentLevel->Modify();
				FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; SP.OverrideLevel = World->PersistentLevel;
				A = World->SpawnActor<AActor>(Class, FTransform(S.Rotation.Get(FRotator::ZeroRotator), S.Location.Get(FVector::ZeroVector), S.Scale.Get(FVector::OneVector)), SP);
				if (!A) { Error = S.Label + TEXT(" : création impossible (classe ") + S.Class + TEXT(")"); return false; }
				A->SetActorLabel(S.Label);
				if (A->GetActorLabel() != S.Label) { Error = S.Label + TEXT(" : label refusé par l'éditeur (") + A->GetActorLabel() + TEXT(")"); return false; }
			}
			else ++Plan.Updated;
			const int32 Before = Plan.Changes.Num();
			const FVector L = A->GetActorLocation(), Sc = A->GetActorScale3D(); const FRotator R = A->GetActorRotation();
			const FVector NewL = S.Location.Get(L), NewSc = S.Scale.Get(Sc); const FRotator NewR = S.Rotation.Get(R);
			const bool bMove = !SameTriple(L, NewL) || !R.Equals(NewR, 0.001) || !SameTriple(Sc, NewSc);
			if (!SameTriple(L, NewL)) Plan.Add(TEXT("update"), S.Label, TEXT("location"), TripleText(L), TripleText(NewL));
			if (!R.Equals(NewR, 0.001)) Plan.Add(TEXT("update"), S.Label, TEXT("rotation"), TripleText(RotVec(R)), TripleText(RotVec(NewR)));
			if (!SameTriple(Sc, NewSc)) Plan.Add(TEXT("update"), S.Label, TEXT("scale"), TripleText(Sc), TripleText(NewSc));
			if (bApply && bMove) { A->Modify(); A->SetActorTransform(FTransform(NewR, NewL, NewSc)); A->PostEditMove(true); }
			if (S.Mesh || S.Material)
			{
				UStaticMeshComponent* M = MeshOf(A);
				if (!M) { Error = S.Label + TEXT(" : pas de StaticMeshComponent, mesh/material impossibles"); return false; }
				if (S.Mesh && PathOf(M->GetStaticMesh()) != PathOf(Mesh))
				{
					Plan.Add(TEXT("update"), S.Label, TEXT("mesh"), PathOf(M->GetStaticMesh()), PathOf(Mesh));
					if (bApply) { M->Modify(); M->SetStaticMesh(Mesh); }
				}
				if (S.Material && MaterialOf(M) != PathOf(Material))
				{
					Plan.Add(TEXT("update"), S.Label, TEXT("material"), MaterialOf(M), PathOf(Material));
					if (bApply) { M->Modify(); if (Material) M->SetMaterial(0, Material); else M->OverrideMaterials.Empty(); M->MarkRenderStateDirty(); }
				}
			}
			if (S.Tags)
			{
				TArray<FName> Wanted; for (const FString& T : *S.Tags) Wanted.Add(FName(*T));
				if (Wanted != A->Tags)
				{
					TArray<FString> Cur; for (const FName& T : A->Tags) Cur.Add(T.ToString());
					Plan.Add(TEXT("update"), S.Label, TEXT("tags"), FString::Join(Cur, TEXT(", ")), FString::Join(*S.Tags, TEXT(", ")));
					if (bApply) { A->Modify(); A->Tags = Wanted; }
				}
			}
			if (S.Properties && !SyncProps(A, *S.Properties, S.Label, FString(), bApply, Plan, Error)) return false;
			TInlineComponentArray<UActorComponent*> Cs; A->GetComponents(Cs);
			for (const auto& C : S.Components)
			{
				UActorComponent* const* Found = Cs.FindByPredicate([&](UActorComponent* X) { return X && X->GetName() == C.Key; });
				if (!Found) { Error = S.Label + TEXT(" : composant ") + C.Key + TEXT(" introuvable sur cet acteur"); return false; }
				if (!SyncProps(*Found, C.Value, S.Label, C.Key + TEXT("."), bApply, Plan, Error)) return false;
			}
			// Components with changed values that the file no longer lists go back to their defaults.
			if (S.Properties)
				for (UActorComponent* C : Cs)
					if (C && !C->IsEditorOnly() && !S.Components.Contains(C->GetName()) && Diffs(C).Num() && !SyncProps(C, FProps(), S.Label, C->GetName() + TEXT("."), bApply, Plan, Error)) return false;
			if (Plan.Changes.Num() == Before && Actors.Contains(S.Label) && Actors[S.Label]->GetClass() == Class) --Plan.Updated;
			if (bApply && Plan.Changes.Num() != Before) A->MarkComponentsRenderStateDirty();
		}
		if (bDeleteMissing)
		{
			TArray<FString> Labels; Actors.GetKeys(Labels); Labels.Sort();
			for (const FString& L : Labels)
				if (!InFile.Contains(L))
				{
					Plan.Add(TEXT("delete"), L, TEXT("class"), Actors[L]->GetClass()->GetPathName(), FString()); ++Plan.Deleted;
					if (bApply) { Actors[L]->Modify(); World->EditorDestroyActor(Actors[L], true); }
				}
		}
		return true;
	}

	inline static FString LastContext;

public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("scene");
		I.Description = TEXT("Open level as a readable JSON file (schema unrealclaude.scene: actors by label with class, location/rotation/scale, mesh, material, tags, changed properties and component properties). export: write it (compare_with: say if identical to a file). apply: make the level match a file - create, modify, delete - in ONE undoable transaction; dry_run:true only lists the changes. undo: revert the last apply.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("export, apply, undo"), true},
			{TEXT("file"), TEXT("string"), TEXT("scene file in the project (default Saved/UnrealClaude/Scenes/<map>.scene.json)"), false},
			{TEXT("dry_run"), TEXT("boolean"), TEXT("apply: list the changes without making them"), false},
			{TEXT("delete_missing"), TEXT("boolean"), TEXT("apply: delete actors absent from the file (default true)"), false},
			{TEXT("filter"), TEXT("string"), TEXT("only actors whose label starts with this text (export and apply)"), false},
			{TEXT("compare_with"), TEXT("string"), TEXT("export: another scene file to compare with (identical, first different line)"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		UWorld* World = nullptr;
		if (auto E = ValidateEditorContext(World)) return E.GetValue();
		if (GEditor && GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Une partie est en cours : l'arrêter (play_session stop) avant scene"));
		FString Op, FileIn, Filter, Error, File; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("file"), FileIn); P->TryGetStringField(TEXT("filter"), Filter);
		const FString Default = FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Scenes") / (FPackageName::GetShortName(World->GetOutermost()->GetName()) + TEXT(".scene.json"));
		if (Op == TEXT("undo"))
		{
			if (LastContext.IsEmpty()) return FMCPToolResult::Error(TEXT("Aucune application de scène à annuler dans cette session"));
			if (!GEditor->Trans || GEditor->IsTransactionActive() || GEditor->Trans->GetUndoContext(false).Context != LastContext)
				return FMCPToolResult::Error(TEXT("La dernière action de l'éditeur n'est pas l'application de scène : rien n'est annulé (utiliser Ctrl+Z dans l'éditeur)"));
			const bool bOk = GEditor->UndoTransaction(false); LastContext.Empty();
			return bOk ? FMCPToolResult::Success(TEXT("Application de scène annulée")) : FMCPToolResult::Error(TEXT("Annulation refusée par l'éditeur"));
		}
		if (!ProjectPath(FileIn, Default, File, Error)) return FMCPToolResult::Error(Error);
		if (Op == TEXT("export"))
		{
			TMap<FString, AActor*> Actors; if (!Collect(World, Filter, Actors, Error)) return FMCPToolResult::Error(Error);
			TSharedRef<FJsonObject> S = Scene(World, Actors);
			const FString Out = SceneText(S);
			if (!WriteText(File, Out, Error)) return FMCPToolResult::Error(Error);
			auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("file"), File); Data->SetNumberField(TEXT("actors"), Actors.Num()); Data->SetStringField(TEXT("level"), World->GetOutermost()->GetName());
			FString Other;
			if (P->TryGetStringField(TEXT("compare_with"), Other) && !Other.IsEmpty())
			{
				FString OtherFile, A, B;
				if (!ProjectPath(Other, Default, OtherFile, Error)) return FMCPToolResult::Error(Error);
				if (!FFileHelper::LoadFileToString(B, *OtherFile)) return FMCPToolResult::Error(TEXT("compare_with : fichier illisible ") + OtherFile);
				A = Out; A.ReplaceInline(TEXT("\r\n"), TEXT("\n")); B.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
				Data->SetBoolField(TEXT("identical"), A == B); Data->SetStringField(TEXT("compare_with"), OtherFile);
				if (A != B)
				{
					TArray<FString> LA, LB; A.ParseIntoArray(LA, TEXT("\n"), false); B.ParseIntoArray(LB, TEXT("\n"), false);
					int32 I = 0; while (I < LA.Num() && I < LB.Num() && LA[I] == LB[I]) ++I;
					Data->SetNumberField(TEXT("first_different_line"), I + 1);
					Data->SetStringField(TEXT("export_line"), LA.IsValidIndex(I) ? LA[I].TrimStartAndEnd() : TEXT("(fin)"));
					Data->SetStringField(TEXT("other_line"), LB.IsValidIndex(I) ? LB[I].TrimStartAndEnd() : TEXT("(fin)"));
				}
			}
			return FMCPToolResult::Success(FString::Printf(TEXT("Scène exportée : %d acteurs"), Actors.Num()), Data);
		}
		if (Op != TEXT("apply")) return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : export, apply, undo"));
		FString Json; TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Json, *File)) return FMCPToolResult::Error(TEXT("Fichier de scène illisible : ") + File + TEXT(" (scene export d'abord)"));
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid()) return FMCPToolResult::Error(TEXT("JSON invalide dans ") + File);
		FString Level; TArray<UnrealClaudeScene::FActorSpec> Specs;
		if (!UnrealClaudeScene::Parse(Root, Level, Specs, Error)) return FMCPToolResult::Error(Error);
		if (!Level.IsEmpty() && Level != World->GetOutermost()->GetName()) return FMCPToolResult::Error(TEXT("Le fichier décrit ") + Level + TEXT(" mais le niveau ouvert est ") + World->GetOutermost()->GetName() + TEXT(" (open_level d'abord)"));
		bool bDry = false, bDelete = true; P->TryGetBoolField(TEXT("dry_run"), bDry); P->TryGetBoolField(TEXT("delete_missing"), bDelete);
		FPlan Plan;
		// Always check first: a file that cannot be applied changes nothing.
		if (!Sync(World, Specs, Filter, bDelete, false, Plan, Error)) return FMCPToolResult::Error(Error);
		auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("file"), File); Data->SetArrayField(TEXT("changes"), Plan.Changes);
		Data->SetNumberField(TEXT("change_count"), Plan.Changes.Num()); Data->SetNumberField(TEXT("create"), Plan.Created); Data->SetNumberField(TEXT("update"), Plan.Updated); Data->SetNumberField(TEXT("delete"), Plan.Deleted);
		Data->SetBoolField(TEXT("dry_run"), bDry);
		if (bDry) return FMCPToolResult::Success(FString::Printf(TEXT("Simulation : %d changement(s), rien n'a été modifié"), Plan.Changes.Num()), Data);
		if (Plan.Changes.IsEmpty()) return FMCPToolResult::Success(TEXT("Le niveau correspond déjà au fichier : rien à faire"), Data);
		if (!GEditor->Trans || !GEditor->CanTransact() || GEditor->IsTransactionActive()) return FMCPToolResult::Error(TEXT("Tampon d'annulation indisponible ou transaction déjà ouverte"));
		const FString Context = TEXT("UnrealClaude.Scene.") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
		if (GEditor->BeginTransaction(*Context, FText::FromString(FString::Printf(TEXT("AI scene: %d changes"), Plan.Changes.Num())), nullptr) < 0) return FMCPToolResult::Error(TEXT("Impossible d'ouvrir la transaction"));
		FPlan Done; const bool bOk = Sync(World, Specs, Filter, bDelete, true, Done, Error);
		GEditor->EndTransaction();
		// Read back: the level must now match the file exactly.
		FPlan Left; FString CheckError;
		const bool bChecked = bOk && Sync(World, Specs, Filter, bDelete, false, Left, CheckError);
		if (bOk && bChecked && Left.Changes.IsEmpty())
		{
			LastContext = Context; MarkWorldDirty(World);
			Data->SetBoolField(TEXT("verified"), true); Data->SetBoolField(TEXT("undoable_as_one_step"), true);
			return FMCPToolResult::Success(FString::Printf(TEXT("Scène appliquée : %d changement(s) en une transaction ; le niveau relu correspond au fichier"), Plan.Changes.Num()), Data);
		}
		bool bUndone = false;
		if (!GEditor->IsTransactionActive() && GEditor->Trans->GetUndoContext(false).Context == Context) bUndone = GEditor->UndoTransaction(false);
		Data->SetBoolField(TEXT("rolled_back"), bUndone);
		if (bOk && bChecked) { Data->SetArrayField(TEXT("not_matching_after_apply"), Left.Changes); Error = TEXT("après application, le niveau ne correspond pas au fichier (voir not_matching_after_apply)"); }
		else if (bOk) Error = CheckError;
		FMCPToolResult R = FMCPToolResult::Error(TEXT("Application échouée : ") + Error + (bUndone ? TEXT(". Tout a été annulé.") : TEXT(". ANNULATION INCOMPLÈTE : vérifier le niveau."))); R.Data = Data; return R;
	}
};
