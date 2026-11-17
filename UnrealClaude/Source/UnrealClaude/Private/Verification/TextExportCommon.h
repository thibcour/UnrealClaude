// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

namespace UnrealClaudeText
{
	FString Canonical(const TSharedRef<FJsonObject>& Object);
	TSharedRef<FJsonObject> Properties(const UObject* Object);
	bool ProjectFile(const FString& PackageName, FString& Absolute, FString& Relative, FString& Error, bool bAllowUnsaved = false, bool bMap = false);
	bool HashFile(const FString& Filename, FString& Hash, FString& Error);
	bool Write(const FString& Filename, const TSharedRef<FJsonObject>& Object, FString& Error);
}
