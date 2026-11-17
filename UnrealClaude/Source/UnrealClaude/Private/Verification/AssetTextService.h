// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
class UWorld;
namespace UnrealClaudeAssetText
{
	TSharedRef<FJsonObject> DescribeObject(UObject* Object);
	TSharedRef<FJsonObject> DescribeLevel(UWorld* World);
	TSharedPtr<FJsonObject> Export(UObject* Object, FString& Error);
}
