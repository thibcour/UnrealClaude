// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
namespace UnrealClaudeCrash
{
	TSharedPtr<FJsonObject> Parse(const FString& Xml, FString& Error);
	TSharedPtr<FJsonObject> Last(FString& Error);
}
