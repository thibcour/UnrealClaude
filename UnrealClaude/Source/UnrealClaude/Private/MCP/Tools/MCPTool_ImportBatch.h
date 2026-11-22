// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q7).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/TextExportCommon.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "AssetImportTask.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshCompiler.h"
#include "StaticMeshOperations.h"
#include "MeshDescription.h"
#include "FileHelpers.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// Imports a whole folder (GLB / glTF / FBX / OBJ / textures) with the same settings for every
// file, and keeps a manifest (source SHA-1 + settings hash + produced assets) so a second run
// only reimports what changed. Report per file: created, reimported, unchanged, error.
// Native import tasks: no script, no dialog. dry_run lists the plan without importing.
class FMCPTool_ImportBatch : public FMCPToolBase
{
	static FString ManifestPath(const FString& Destination)
	{
		FString Safe = Destination; Safe.ReplaceInline(TEXT("/"), TEXT("_"));
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/ImportManifests") / (Safe + TEXT(".json")));
	}
	static bool AssetsStillThere(const TArray<TSharedPtr<FJsonValue>>& Assets)
	{
		if (Assets.IsEmpty()) return false;
		for (const auto& A : Assets) if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(A->AsString()))) return false;
		return true;
	}
	// The same settings applied after import to whatever the file produced.
	static TArray<FString> Apply(UObject* O, const TSharedPtr<FJsonObject>& S)
	{
		TArray<FString> Done; double N = 0; bool B = false; FString Str;
		if (UStaticMesh* M = Cast<UStaticMesh>(O))
		{
			M->Modify(); bool bBuild = false;
			if (M->GetNumSourceModels() > 0)
			{
				FStaticMeshSourceModel& Src = M->GetSourceModel(0);
				// Scale applied to the imported geometry itself: BuildScale3D was ignored for meshes imported by
				// Interchange (measured in lot 16). Every import starts again from the source file, so it never stacks.
				if (S->TryGetNumberField(TEXT("scale"), N) && N > 0 && !FMath::IsNearlyEqual(N, 1.0))
				{
					if (FMeshDescription* Desc = M->GetMeshDescription(0))
					{
						FStaticMeshOperations::ApplyTransform(*Desc, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(N)));
						M->CommitMeshDescription(0); bBuild = true; Done.Add(FString::Printf(TEXT("scale=%g"), N));
					}
				}
				else if (S->TryGetNumberField(TEXT("scale"), N) && N > 0) Done.Add(TEXT("scale=1"));
				if (S->TryGetBoolField(TEXT("lightmap_uv"), B)) { Src.BuildSettings.bGenerateLightmapUVs = B; bBuild = true; Done.Add(FString::Printf(TEXT("lightmap_uv=%d"), B)); }
			}
			if (S->TryGetBoolField(TEXT("nanite"), B)) { M->GetNaniteSettings().bEnabled = B; bBuild = true; Done.Add(FString::Printf(TEXT("nanite=%d"), B)); }
			// Meshes build asynchronously in UE 5: wait, so the reply (and the next tool) sees the new size.
			if (bBuild) { M->Build(false); FStaticMeshCompilingManager::Get().FinishCompilation({ M }); }
			if (S->TryGetBoolField(TEXT("collision_box"), B) && B)
			{
				M->CreateBodySetup(); UBodySetup* Body = M->GetBodySetup();
				if (Body)
				{
					Body->Modify(); Body->RemoveSimpleCollision();
					const FBox Box = M->GetBoundingBox(); FKBoxElem Elem(Box.GetSize().X, Box.GetSize().Y, Box.GetSize().Z); Elem.Center = Box.GetCenter();
					Body->AggGeom.BoxElems.Add(Elem); Body->InvalidatePhysicsData(); Body->CreatePhysicsMeshes(); Done.Add(TEXT("collision_box"));
				}
			}
			M->PostEditChange(); FStaticMeshCompilingManager::Get().FinishCompilation({ M }); M->MarkPackageDirty();
			Done.Add(FString::Printf(TEXT("size_cm=%.0f x %.0f x %.0f"), M->GetBoundingBox().GetSize().X, M->GetBoundingBox().GetSize().Y, M->GetBoundingBox().GetSize().Z));
		}
		else if (UTexture2D* T = Cast<UTexture2D>(O))
		{
			T->Modify();
			if (S->TryGetBoolField(TEXT("srgb"), B)) { T->SRGB = B; Done.Add(FString::Printf(TEXT("srgb=%d"), B)); }
			if (S->TryGetStringField(TEXT("texture_compression"), Str))
			{
				T->CompressionSettings = Str == TEXT("normalmap") ? TC_Normalmap : Str == TEXT("masks") ? TC_Masks : TC_Default; Done.Add(TEXT("compression=") + Str);
			}
			T->PostEditChange(); T->MarkPackageDirty();
		}
		return Done;
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("import_batch");
		I.Description = TEXT("Import a folder (glb, gltf, fbx, obj, png, jpg, tga, exr) with the same settings for all files; a manifest (source SHA-1 + settings) makes later runs reimport only what changed. Report per file: created, reimported, unchanged, error. dry_run lists the plan.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("folder"), true},
			{TEXT("source"), TEXT("string"), TEXT("folder on disk"), true},
			{TEXT("destination"), TEXT("string"), TEXT("content folder, e.g. /Game/Imports/Props"), true},
			{TEXT("settings"), TEXT("object"), TEXT("scale, collision_box, lightmap_uv, nanite (meshes); srgb, texture_compression default|normalmap|masks (textures)"), false},
			{TEXT("recursive"), TEXT("boolean"), TEXT("include sub-folders (default true)"), false},
			{TEXT("dry_run"), TEXT("boolean"), TEXT("list what would happen, import nothing"), false},
			{TEXT("save"), TEXT("boolean"), TEXT("save imported assets (default true)"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Source, Destination; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("source"), Source); P->TryGetStringField(TEXT("destination"), Destination);
		if (Op != TEXT("folder")) return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : folder"));
		if (GEditor && GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Une partie est en cours : l'arrêter avant l'import"));
		Source = FPaths::ConvertRelativePathToFull(FPaths::IsRelative(Source) ? FPaths::Combine(FPaths::ProjectDir(), Source) : Source); FPaths::NormalizeDirectoryName(Source);
		if (!IFileManager::Get().DirectoryExists(*Source)) return FMCPToolResult::Error(TEXT("Dossier source introuvable : ") + Source);
		Destination.RemoveFromEnd(TEXT("/"));
		if (!Destination.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(Destination + TEXT("/x"))) return FMCPToolResult::Error(TEXT("destination : dossier de contenu /Game/..."));
		bool bRecursive = true, bDry = false, bSave = true; P->TryGetBoolField(TEXT("recursive"), bRecursive); P->TryGetBoolField(TEXT("dry_run"), bDry); P->TryGetBoolField(TEXT("save"), bSave);
		const TSharedPtr<FJsonObject>* SettingsIn = nullptr; TSharedRef<FJsonObject> Settings = MakeShared<FJsonObject>();
		if (P->TryGetObjectField(TEXT("settings"), SettingsIn)) Settings = (*SettingsIn).ToSharedRef();
		for (const auto& Pair : Settings->Values)
		{
			const FString K(*Pair.Key);
			if (K != TEXT("scale") && K != TEXT("collision_box") && K != TEXT("lightmap_uv") && K != TEXT("nanite") && K != TEXT("srgb") && K != TEXT("texture_compression"))
				return FMCPToolResult::Error(TEXT("réglage « ") + K + TEXT(" » inconnu : scale, collision_box, lightmap_uv, nanite, srgb, texture_compression"));
		}
		const FString SettingsHash = FMD5::HashAnsiString(*UnrealClaudeText::Canonical(Settings));

		TArray<FString> Files;
		const TArray<FString> Exts = { TEXT("glb"), TEXT("gltf"), TEXT("fbx"), TEXT("obj"), TEXT("png"), TEXT("jpg"), TEXT("jpeg"), TEXT("tga"), TEXT("exr") };
		if (bRecursive) IFileManager::Get().FindFilesRecursive(Files, *Source, TEXT("*.*"), true, false);
		else { IFileManager::Get().FindFiles(Files, *(Source / TEXT("*.*")), true, false); for (FString& F : Files) F = Source / F; }
		Files.RemoveAll([&](const FString& F) { return !Exts.Contains(FPaths::GetExtension(F).ToLower()); });
		Files.Sort();
		if (Files.IsEmpty()) return FMCPToolResult::Error(TEXT("Aucun fichier importable dans ") + Source + TEXT(" (glb, gltf, fbx, obj, png, jpg, tga, exr)"));
		if (Files.Num() > 500) return FMCPToolResult::Error(TEXT("Plus de 500 fichiers : importer par sous-dossiers"));

		// Manifest of the previous runs into this destination.
		const FString Manifest = ManifestPath(Destination); TSharedPtr<FJsonObject> Previous; FString Text;
		if (FFileHelper::LoadFileToString(Text, *Manifest)) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Previous);
		const TSharedPtr<FJsonObject>* PrevFiles = nullptr; if (Previous) Previous->TryGetObjectField(TEXT("files"), PrevFiles);
		TSharedRef<FJsonObject> NewFiles = MakeShared<FJsonObject>();
		if (PrevFiles) for (const auto& Pair : (*PrevFiles)->Values) NewFiles->SetField(FString(*Pair.Key), Pair.Value);

		IAssetTools& Tools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
		TArray<TSharedPtr<FJsonValue>> Report; TMap<FString, int32> Count; TArray<UPackage*> ToSave;
		// Lot 22: files imported in this run, to put their previous manifest entry back if the save fails.
		TArray<FString> ImportedRels;
		for (const FString& File : Files)
		{
			FString Rel = File; FPaths::MakePathRelativeTo(Rel, *(Source + TEXT("/")));
			auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("file"), Rel);
			FString Hash, Error;
			if (!UnrealClaudeText::HashFile(File, Hash, Error)) { Row->SetStringField(TEXT("status"), TEXT("error")); Row->SetStringField(TEXT("message"), Error); Report.Add(MakeShared<FJsonValueObject>(Row)); Count.FindOrAdd(TEXT("error"))++; continue; }
			const TSharedPtr<FJsonObject>* Old = nullptr; const bool bKnown = PrevFiles && (*PrevFiles)->TryGetObjectField(Rel, Old);
			const TArray<TSharedPtr<FJsonValue>>* OldAssets = nullptr; if (bKnown) (*Old)->TryGetArrayField(TEXT("assets"), OldAssets);
			FString OldHash, OldSettings; if (bKnown) { (*Old)->TryGetStringField(TEXT("sha1"), OldHash); (*Old)->TryGetStringField(TEXT("settings_hash"), OldSettings); }
			const bool bThere = OldAssets && AssetsStillThere(*OldAssets);
			FString Status = !bKnown || !bThere ? TEXT("created") : (OldHash != Hash || OldSettings != SettingsHash) ? TEXT("reimported") : TEXT("unchanged");
			if (Status == TEXT("reimported")) Row->SetStringField(TEXT("reason"), OldHash != Hash ? TEXT("source modifiée") : TEXT("réglages modifiés"));
			if (bKnown && !bThere) Row->SetStringField(TEXT("reason"), TEXT("assets du manifeste absents : import complet"));
			if (Status == TEXT("unchanged") || bDry)
			{
				Row->SetStringField(TEXT("status"), bDry && Status != TEXT("unchanged") ? TEXT("would_be_") + Status : Status);
				if (OldAssets) Row->SetArrayField(TEXT("assets"), *OldAssets);
				Report.Add(MakeShared<FJsonValueObject>(Row)); Count.FindOrAdd(Row->GetStringField(TEXT("status")))++; continue;
			}
			FString SubDir = FPaths::GetPath(Rel); SubDir.ReplaceInline(TEXT("\\"), TEXT("/"));
			UAssetImportTask* Task = NewObject<UAssetImportTask>(GetTransientPackage(), NAME_None, RF_Transient);
			Task->Filename = File; Task->DestinationPath = SubDir.IsEmpty() ? Destination : Destination / SubDir;
			Task->bAutomated = true; Task->bReplaceExisting = true; Task->bReplaceExistingSettings = false; Task->bSave = false;
			Tools.ImportAssetTasks({ Task });
			const TArray<UObject*> Objects = Task->GetObjects();
			if (Objects.IsEmpty()) { Row->SetStringField(TEXT("status"), TEXT("error")); Row->SetStringField(TEXT("message"), TEXT("l'import n'a produit aucun asset (fichier illisible ou format refusé : voir le journal de l'éditeur)")); Report.Add(MakeShared<FJsonValueObject>(Row)); Count.FindOrAdd(TEXT("error"))++; continue; }
			TArray<TSharedPtr<FJsonValue>> Assets, Applied;
			for (UObject* O : Objects)
			{
				if (!O) continue;
				Assets.Add(MakeShared<FJsonValueString>(O->GetPathName()));
				for (const FString& D : Apply(O, Settings)) Applied.AddUnique(MakeShared<FJsonValueString>(O->GetName() + TEXT(": ") + D));
				ToSave.AddUnique(O->GetOutermost());
			}
			Row->SetStringField(TEXT("status"), Status); Row->SetArrayField(TEXT("assets"), Assets); if (Applied.Num()) Row->SetArrayField(TEXT("settings_applied"), Applied);
			auto Entry = MakeShared<FJsonObject>(); Entry->SetStringField(TEXT("sha1"), Hash); Entry->SetStringField(TEXT("settings_hash"), SettingsHash);
			Entry->SetArrayField(TEXT("assets"), Assets); Entry->SetStringField(TEXT("imported_utc"), FDateTime::UtcNow().ToIso8601());
			NewFiles->SetObjectField(Rel, Entry); ImportedRels.Add(Rel);
			Report.Add(MakeShared<FJsonValueObject>(Row)); Count.FindOrAdd(Status)++;
		}
		bool bSaved = false;
		// Lot 22: the save is read back (package clean, file on disk); a failed save does not advance the manifest.
		TArray<TSharedPtr<FJsonValue>> SaveFailed;
		if (!bDry && bSave && ToSave.Num())
		{
			UEditorLoadingAndSavingUtils::SavePackages(ToSave, true);
			for (UPackage* Pkg : ToSave)
				if (Pkg && (Pkg->IsDirty() || !FPackageName::DoesPackageExist(Pkg->GetName()))) SaveFailed.Add(MakeShared<FJsonValueString>(Pkg->GetName()));
			bSaved = SaveFailed.IsEmpty();
			if (!bSaved)
				for (const FString& Rel : ImportedRels)
				{
					const TSharedPtr<FJsonObject>* Old = nullptr;
					if (PrevFiles && (*PrevFiles)->TryGetObjectField(Rel, Old)) NewFiles->SetObjectField(Rel, *Old); else NewFiles->RemoveField(Rel);
				}
		}
		if (!bDry)
		{
			auto Out = MakeShared<FJsonObject>(); Out->SetStringField(TEXT("schema"), TEXT("unrealclaude.import_manifest")); Out->SetNumberField(TEXT("schema_version"), 1);
			Out->SetStringField(TEXT("destination"), Destination); Out->SetStringField(TEXT("source"), Source); Out->SetObjectField(TEXT("settings"), Settings); Out->SetObjectField(TEXT("files"), NewFiles);
			FString Err; if (!UnrealClaudeText::Write(Manifest, Out, Err)) return FMCPToolResult::Error(TEXT("Manifeste non écrit : ") + Err);
		}
		auto Data = MakeShared<FJsonObject>(); Data->SetArrayField(TEXT("files"), Report); Data->SetStringField(TEXT("manifest"), Manifest);
		auto Totals = MakeShared<FJsonObject>(); for (const auto& C : Count) Totals->SetNumberField(C.Key, C.Value); Data->SetObjectField(TEXT("counts"), Totals);
		Data->SetBoolField(TEXT("dry_run"), bDry); Data->SetBoolField(TEXT("saved"), bSaved);
		const int32 Errors = Count.FindRef(TEXT("error"));
		FString Summary; for (const auto& C : Count) Summary += FString::Printf(TEXT("%s%s %d"), Summary.IsEmpty() ? TEXT("") : TEXT(", "), *C.Key, C.Value);
		if (SaveFailed.Num())
		{
			Data->SetArrayField(TEXT("save_failed"), SaveFailed);
			FMCPToolResult R = FMCPToolResult::Error(FString::Printf(TEXT("Import fait mais %d paquet(s) non enregistré(s) (fichier en lecture seule ?) : le manifeste n'a pas avancé pour ces fichiers. %s"), SaveFailed.Num(), *Summary));
			R.Data = Data; return R;
		}
		if (Errors) { FMCPToolResult R = FMCPToolResult::Error(TEXT("Import terminé avec erreur(s) : ") + Summary + TEXT(" (les autres fichiers sont importés)")); R.Data = Data; return R; }
		return FMCPToolResult::Success((bDry ? TEXT("Simulation : ") : TEXT("Import : ")) + Summary, Data);
	}
};
