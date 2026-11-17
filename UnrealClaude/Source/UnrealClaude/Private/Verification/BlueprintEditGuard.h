// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "MCP/MCPToolBase.h"
class UBlueprint;
namespace UnrealClaudeBlueprintEdit
{
	// Existing Blueprint edits only. Creating/saving a new asset is a separate
	// operation; this guard never removes a file or undoes a foreign transaction.
	FMCPToolResult Run(UBlueprint* Blueprint, const FString& Operation, TFunctionRef<FMCPToolResult()> Work);
}
