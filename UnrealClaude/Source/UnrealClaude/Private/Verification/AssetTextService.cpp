// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/AssetTextService.h"
#include "Verification/TextExportCommon.h"
#include "Verification/BlueprintTextService.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "UObject/UObjectHash.h"
#include "UObject/Package.h"
#include "HAL/FileManager.h"
#include "Verification/EngineCompat.h"

namespace UnrealClaudeAssetText
{
TSharedRef<FJsonObject> DescribeObject(UObject* Object)
{
	auto O = MakeShared<FJsonObject>();
	O->SetStringField(TEXT("object_path"), Object->GetPathName());
	O->SetStringField(TEXT("class"), Object->GetClass()->GetPathName());
	O->SetObjectField(TEXT("properties"), UnrealClaudeText::Properties(Object));
	return O;
}
TSharedRef<FJsonObject> DescribeLevel(UWorld* World)
{
	auto O = DescribeObject(World); O->SetStringField(TEXT("schema"), TEXT("unrealclaude.level")); O->SetNumberField(TEXT("schema_version"), 1);
	O->SetBoolField(TEXT("world_partition"), World->IsPartitionedWorld());
	O->SetStringField(TEXT("coverage"), TEXT("Loaded levels and actors only, reflected properties, components and embedded level Blueprint source. Unloaded streaming/World Partition cells, bulk/native unreflected data and external dependencies are excluded. Not a lossless level reconstruction format."));
	TArray<ULevel*> Levels = World->GetLevels();
	Levels.RemoveAll([](ULevel* L) { return !L; }); Levels.Sort([](const ULevel& A, const ULevel& B) { return A.GetPathName() < B.GetPathName(); });
	TArray<TSharedPtr<FJsonValue>> Rows;
	for (ULevel* Level : Levels)
	{
		auto L = DescribeObject(Level); TArray<AActor*> Actors;
		for (AActor* Actor : Level->Actors) if (IsValid(Actor) && !Actor->HasAnyFlags(RF_Transient)) Actors.Add(Actor);
		Actors.Sort([](const AActor& A, const AActor& B) { return A.GetPathName() < B.GetPathName(); });
		TArray<TSharedPtr<FJsonValue>> ActorRows;
		for (AActor* Actor : Actors)
		{
			auto A = DescribeObject(Actor); A->SetStringField(TEXT("label"), Actor->GetActorLabel());
			A->SetStringField(TEXT("transform"), Actor->GetActorTransform().ToString());
			TInlineComponentArray<UActorComponent*> Components; Actor->GetComponents(Components);
			Components.Sort([](const UActorComponent& X, const UActorComponent& Y) { return X.GetPathName() < Y.GetPathName(); });
			TArray<TSharedPtr<FJsonValue>> CR; for (auto* C : Components) if (C) CR.Add(MakeShared<FJsonValueObject>(DescribeObject(C)));
			A->SetArrayField(TEXT("components"), CR); ActorRows.Add(MakeShared<FJsonValueObject>(A));
		}
		L->SetArrayField(TEXT("actors"), ActorRows);
		if (UBlueprint* BP = Level->GetLevelScriptBlueprint(true)) L->SetObjectField(TEXT("level_blueprint"), FBlueprintTextService::Describe(BP));
		Rows.Add(MakeShared<FJsonValueObject>(L));
	}
	O->SetArrayField(TEXT("levels"), Rows); return O;
}
TSharedPtr<FJsonObject> Export(UObject* Object, FString& Error)
{
	if (!Object) { Error = TEXT("Object was not found"); return nullptr; }
	FString File, Relative, Hash;
	if (!UnrealClaudeText::ProjectFile(Object->GetOutermost()->GetName(), File, Relative, Error, true, Cast<UWorld>(Object) != nullptr)) return nullptr;
	const bool bBinaryExists = IFileManager::Get().FileExists(*File);
	if (bBinaryExists && !UnrealClaudeText::HashFile(File, Hash, Error)) return nullptr;
	TSharedRef<FJsonObject> O = Cast<UWorld>(Object) ? DescribeLevel(CastChecked<UWorld>(Object)) : DescribeObject(Object);
	if (!Cast<UWorld>(Object))
	{
		O->SetStringField(TEXT("schema"), TEXT("unrealclaude.asset")); O->SetNumberField(TEXT("schema_version"), 1);
		O->SetStringField(TEXT("coverage"), TEXT("Reflected serializable properties and owned subobjects only; native unreflected and bulk data, external resources, cooked data and shader code are not reconstructed. Object references are paths."));
		TArray<UObject*> Children; UnrealClaudeCompat::GetNestedObjectsWithOuter(Object, Children, RF_Transient);
		if (Children.Num() > 10000) { Error = TEXT("Asset exceeds 10000 owned subobjects; use targeted property inspection"); return nullptr; }
		Children.Sort([](const UObject& A, const UObject& B) { return A.GetPathName() < B.GetPathName(); });
		TArray<TSharedPtr<FJsonValue>> Rows; for (UObject* Child : Children) Rows.Add(MakeShared<FJsonValueObject>(DescribeObject(Child)));
		O->SetArrayField(TEXT("subobjects"), Rows);
		if (UBlueprint* BP = Cast<UBlueprint>(Object)) O->SetObjectField(TEXT("blueprint"), FBlueprintTextService::Describe(BP));
	}
	auto A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("file"), Relative); A->SetStringField(TEXT("hash_algorithm"), TEXT("SHA1"));
	if (bBinaryExists) A->SetStringField(TEXT("hash"), Hash); else A->SetField(TEXT("hash"), MakeShared<FJsonValueNull>());
	bool bDirty = Object->GetOutermost()->IsDirty();
	if (auto* World = Cast<UWorld>(Object)) for (ULevel* L : World->GetLevels()) if (L && L->GetOutermost()->IsDirty()) bDirty = true;
	O->SetObjectField(TEXT("asset"), A); O->SetStringField(TEXT("snapshot_state"), !bBinaryExists ? TEXT("unsaved") : bDirty ? TEXT("dirty") : TEXT("saved"));
	const FString Sidecar = File + (Cast<UWorld>(Object) ? TEXT(".json") : TEXT(".asset.json"));
	if (!UnrealClaudeText::Write(Sidecar, O, Error)) return nullptr;
	auto Result = MakeShared<FJsonObject>(); Result->SetStringField(TEXT("file"), Sidecar); Result->SetObjectField(TEXT("snapshot"), O); return Result;
}
}
