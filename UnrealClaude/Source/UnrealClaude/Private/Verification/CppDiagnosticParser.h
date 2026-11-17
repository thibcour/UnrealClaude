// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

namespace UnrealClaudeDiagnostics
{
	// Read-only extraction. Parsing success never implies a successful compilation.
	TSharedPtr<FJsonObject> ParseCppLog(const FString& Text, int32 MaxDiagnostics = 1000);
}
