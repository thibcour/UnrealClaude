// Copyright Natali Caggiano. MIT license; fork additions.
// Explicit save of the open editor level (B8), the counterpart of asset save_asset.
// Never saves while a play session runs, never invents a file name for an unsaved map.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "Engine/World.h"

class FMCPTool_SaveLevel : public FMCPToolBase
{
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("save_level");
		I.Description = TEXT("Save the level open in the editor to its existing map file (like save_asset for assets). Refused during play and for a never-saved map. The result is read back (package no longer dirty).");
		I.Parameters = {};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		if (!GEditor) return FMCPToolResult::Error(TEXT("Éditeur indisponible"));
		if (GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Une partie est en cours : l'arrêter (play_session stop) avant save_level"));
		UWorld* World = GEditor->GetEditorWorldContext().World();
		if (!World) return FMCPToolResult::Error(TEXT("Aucune carte ouverte"));
		UPackage* Package = World->GetOutermost();
		FString File;
		if (!FPackageName::DoesPackageExist(Package->GetName(), &File))
			return FMCPToolResult::Error(TEXT("Carte jamais enregistrée : l'enregistrer une première fois dans l'éditeur (Fichier > Enregistrer sous)"));
		const bool bWasDirty = Package->IsDirty();
		bool bAllLevels = true;
		for (ULevel* Level : World->GetLevels()) if (Level && Level->GetOutermost()->IsDirty() && !FEditorFileUtils::SaveLevel(Level)) bAllLevels = false;
		if (!bAllLevels || Package->IsDirty())
			return FMCPToolResult::Error(TEXT("La sauvegarde de la carte a échoué ou la carte reste modifiée (fichier en lecture seule ou contrôle de version ?)"));
		auto Data = MakeShared<FJsonObject>();
		Data->SetStringField(TEXT("map"), Package->GetName());
		Data->SetStringField(TEXT("file"), FPaths::ConvertRelativePathToFull(File));
		Data->SetBoolField(TEXT("was_dirty"), bWasDirty);
		Data->SetBoolField(TEXT("dirty_after"), Package->IsDirty());
		return FMCPToolResult::Success(bWasDirty ? TEXT("Carte enregistrée") : TEXT("Carte déjà à jour, rien à enregistrer"), Data);
	}
};
