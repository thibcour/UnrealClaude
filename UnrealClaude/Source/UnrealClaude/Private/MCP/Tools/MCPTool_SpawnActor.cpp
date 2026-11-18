// Copyright Natali Caggiano. All Rights Reserved.

#include "MCPTool_SpawnActor.h"
#include "MCP/MCPParamValidator.h"
#include "UnrealClaudeModule.h"
#include "UnrealClaudeUtils.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/Blueprint.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Level.h"

FMCPToolResult FMCPTool_SpawnActor::Execute(const TSharedRef<FJsonObject>& Params)
{
	UWorld* World = nullptr;
	if (auto Error = ValidateEditorContext(World))
	{
		return Error.GetValue();
	}

	FString ClassPath;
	TOptional<FMCPToolResult> ParamError;
	// With only a "mesh", a StaticMeshActor is the obvious class (one-call placement).
	if (!Params->HasField(TEXT("class")) && Params->HasField(TEXT("mesh")))
	{
		ClassPath = TEXT("/Script/Engine.StaticMeshActor");
	}
	else if (!ExtractRequiredString(Params, TEXT("class"), ClassPath, ParamError))
	{
		return ParamError.GetValue();
	}

	FString ValidationError;
	if (!FMCPParamValidator::ValidateClassPath(ClassPath, ValidationError))
	{
		return FMCPToolResult::Error(ValidationError);
	}

	UClass* ActorClass = LoadActorClass(ClassPath, ParamError);
	if (!ActorClass)
	{
		return ParamError.GetValue();
	}

	FVector Location = ExtractVectorParam(Params, TEXT("location"));
	FRotator Rotation = ExtractRotatorParam(Params, TEXT("rotation"));
	FVector Scale = ExtractScaleParam(Params, TEXT("scale"));

	// Accept actor_name as alias for name — every other actor tool (move_actor,
	// set_property, delete_actors) uses actor_name, so LLMs naturally reach for it.
	TArray<FString> Warnings;
	FString ActorName = ExtractOptionalString(Params, TEXT("name"));
	FString ActorNameAlias;
	const bool bAliasPresent = ActorName.IsEmpty()
		&& Params->TryGetStringField(TEXT("actor_name"), ActorNameAlias)
		&& !ActorNameAlias.IsEmpty();
	if (bAliasPresent)
	{
		ActorName = ActorNameAlias;
		Warnings.Add(TEXT("Parameter 'actor_name' is not the canonical input for 'spawn_actor' — use 'name'. Treating as alias for this call (other actor tools use 'actor_name'; spawn_actor uses 'name' for historical reasons)."));
	}

	auto WithWarnings = [&Warnings](FMCPToolResult R) -> FMCPToolResult
	{
		R.Warnings = Warnings;
		return R;
	};

	if (!ActorName.IsEmpty())
	{
		if (!FMCPParamValidator::ValidateActorName(ActorName, ValidationError))
		{
			return WithWarnings(FMCPToolResult::Error(ValidationError));
		}
	}

	FActorSpawnParameters SpawnParams;
	if (!ActorName.IsEmpty())
	{
		SpawnParams.Name = FName(*ActorName);
	}
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	FTransform SpawnTransform(Rotation, Location, Scale);

	// Optional model in the same call (B5): resolve everything before spawning so a bad
	// path never leaves a half-configured actor behind.
	const FString MeshPath = ExtractOptionalString(Params, TEXT("mesh"));
	const FString MaterialPath = ExtractOptionalString(Params, TEXT("material"));
	UStaticMesh* Mesh = nullptr;
	UMaterialInterface* Material = nullptr;
	if (!MeshPath.IsEmpty() && !(Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath)))
		return WithWarnings(FMCPToolResult::Error(FString::Printf(TEXT("mesh introuvable : %s (ex. /Engine/BasicShapes/Cylinder.Cylinder)"), *MeshPath)));
	if (!MaterialPath.IsEmpty() && !(Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath)))
		return WithWarnings(FMCPToolResult::Error(FString::Printf(TEXT("material introuvable : %s"), *MaterialPath)));

	// Level::Modify records the spawn for undo, so a transaction (e.g. the batch tool) can revert it.
	if (ULevel* Level = World->GetCurrentLevel()) Level->Modify();
	AActor* SpawnedActor = World->SpawnActor<AActor>(ActorClass, SpawnTransform, SpawnParams);

	if (!SpawnedActor)
	{
		return WithWarnings(FMCPToolResult::Error(FString::Printf(TEXT("Failed to spawn actor of class: %s"), *ClassPath)));
	}

	// The requested name is also the label shown in the editor Outliner (A8).
	if (!ActorName.IsEmpty())
	{
		SpawnedActor->SetActorLabel(ActorName);
	}

	if (Mesh || Material)
	{
		UStaticMeshComponent* MeshComponent = SpawnedActor->FindComponentByClass<UStaticMeshComponent>();
		if (!MeshComponent)
		{
			World->EditorDestroyActor(SpawnedActor, false);
			return WithWarnings(FMCPToolResult::Error(FString::Printf(TEXT("La classe %s n'a pas de StaticMeshComponent : mesh/material impossibles (utiliser /Script/Engine.StaticMeshActor)"), *ClassPath)));
		}
		if (Mesh) MeshComponent->SetStaticMesh(Mesh);
		if (Material) MeshComponent->SetMaterial(0, Material);
		MeshComponent->MarkRenderStateDirty();
		if ((Mesh && MeshComponent->GetStaticMesh() != Mesh) || (Material && MeshComponent->GetMaterial(0) != Material))
		{
			World->EditorDestroyActor(SpawnedActor, false);
			return WithWarnings(FMCPToolResult::Error(TEXT("Le maillage ou le matériau relu ne correspond pas à la demande : objet retiré")));
		}
	}

	MarkWorldDirty(World);

	TSharedPtr<FJsonObject> ResultData = MakeShared<FJsonObject>();
	ResultData->SetStringField(TEXT("actorName"), SpawnedActor->GetName());
	ResultData->SetStringField(TEXT("actorClass"), ActorClass->GetName());
	ResultData->SetStringField(TEXT("actorLabel"), SpawnedActor->GetActorLabel());
	ResultData->SetObjectField(TEXT("location"), UnrealClaudeJsonUtils::VectorToJson(Location));
	if (Mesh) ResultData->SetStringField(TEXT("mesh"), Mesh->GetPathName());
	if (Material) ResultData->SetStringField(TEXT("material"), Material->GetPathName());

	return WithWarnings(FMCPToolResult::Success(
		FString::Printf(TEXT("Spawned actor '%s' of class '%s'"), *SpawnedActor->GetName(), *ActorClass->GetName()),
		ResultData
	));
}
