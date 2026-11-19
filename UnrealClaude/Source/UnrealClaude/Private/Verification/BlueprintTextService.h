// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "UObject/WeakObjectPtr.h"
#include "Engine/Blueprint.h"
class UBlueprint;
class UPackage;
class FObjectPostSaveContext;

class FBlueprintTextService
{
public:
	FBlueprintTextService();
	~FBlueprintTextService();
	static TSharedRef<FJsonObject> Describe(UBlueprint* Blueprint);
	TSharedPtr<FJsonObject> Export(UBlueprint* Blueprint, FString& Error);
	TSharedPtr<FJsonObject> Manifest(bool bExportAll, FString& Error);
	TArray<FString> Flush(bool bIncludeDirty = false);
private:
	void Modified(UObject* Object);
	void Saved(const FString& Filename, UPackage* Package, FObjectPostSaveContext Context);
	bool Tick(float Delta);
	TSet<TWeakObjectPtr<UBlueprint>> Pending;
	FDelegateHandle ModifiedHandle, SavedHandle;
	FTSTicker::FDelegateHandle Ticker;
	bool bExporting = false;
};
