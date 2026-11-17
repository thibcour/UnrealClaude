// Copyright Natali Caggiano. MIT license; fork additions.
// The only engine-version conditions of the fork live here (UE 5.7.4 and 5.8.4).
// Each one is backed by a real compile in both engines; see PORTAGE_5.8.md.
#pragma once
#include "CoreMinimal.h"
#include "Misc/EngineVersionComparison.h"
#include "UObject/UObjectHash.h"

namespace UnrealClaudeCompat
{
	// 5.8 deprecates the bool overload (UE_INCLUDENESTEDOBJECTS_BOOL_DEPRECATED) in
	// favour of EGetObjectsFlags, which does not exist in 5.7.
	inline void GetNestedObjectsWithOuter(const UObjectBase* Outer, TArray<UObject*>& Results, EObjectFlags ExclusionFlags = RF_NoFlags)
	{
#if UE_VERSION_NEWER_THAN_OR_EQUAL(5, 8, 0)
		GetObjectsWithOuter(Outer, Results, EGetObjectsFlags::IncludeNestedObjects, ExclusionFlags);
#else
		GetObjectsWithOuter(Outer, Results, true, ExclusionFlags);
#endif
	}
}
