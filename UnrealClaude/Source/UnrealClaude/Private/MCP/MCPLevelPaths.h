// Copyright Natali Caggiano. MIT license; fork additions (lot 18).
// Package names of levels, normalised before comparing: "/Game/Maps/X", "/Game/Maps/X.X",
// "/game/maps/x/" and " /Game/Maps/X " all name the same package.
#pragma once

#include "CoreMinimal.h"

namespace UnrealClaudeLevelPath
{
	/** Long package name: no object part (".X" or ":Sub"), no trailing slash, no spaces around. */
	inline FString PackageName(const FString& Path)
	{
		FString P = Path.TrimStartAndEnd();
		P.ReplaceInline(TEXT("\\"), TEXT("/"));
		int32 Colon = INDEX_NONE;
		if (P.FindChar(TEXT(':'), Colon)) P.LeftInline(Colon);
		int32 LastSlash = INDEX_NONE, Dot = INDEX_NONE;
		P.FindLastChar(TEXT('/'), LastSlash);
		if (P.FindLastChar(TEXT('.'), Dot) && Dot > LastSlash) P.LeftInline(Dot);
		while (P.Len() > 1 && P.EndsWith(TEXT("/"))) P.LeftChopInline(1);
		return P;
	}

	/** Same package, whatever the form and the letter case (Unreal package names ignore case). */
	inline bool SamePackage(const FString& A, const FString& B)
	{
		return PackageName(A).Equals(PackageName(B), ESearchCase::IgnoreCase);
	}
}
