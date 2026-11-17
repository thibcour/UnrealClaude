// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"

namespace ClaudePermissionPolicy
{
	// Preserve the explicit legacy opt-in for callers; the editor never enables it.
	inline FString Arguments(bool bSkipPermissions)
	{
		return bSkipPermissions
			? TEXT("--dangerously-skip-permissions ")
			: TEXT("--permission-mode default --disallowedTools \"Bash\" ");
	}

	inline bool CanPrompt(bool bUnattended, bool bSlateInitialized)
	{
		return !bUnattended && bSlateInitialized;
	}
}
