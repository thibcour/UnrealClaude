// Copyright Natali Caggiano. MIT license; fork additions (lot 22).
// Pure helpers of lot 22, kept apart so they can be unit tested without an editor:
// - Fingerprint: order-independent digest of instance transforms, rounded (1 cm, 0.1 degree,
//   0.001 scale) so a save / reload round trip gives the same value;
// - IsCheckpointPackage: which dirty packages asset save_all writes (project content under a
//   prefix; never transient, /Temp, /Engine or /Script packages).
#pragma once
#include "CoreMinimal.h"
#include "Misc/SecureHash.h"

namespace UnrealClaudeInstances
{
	inline FString TransformLine(const FTransform& T)
	{
		const FVector L = T.GetLocation(), S = T.GetScale3D();
		const FRotator R = T.Rotator();
		auto Cm = [](double V) { return FMath::RoundToInt64(V); };
		auto Deg = [](double V) { double D = FMath::Fmod(V, 360.0); if (D < 0) D += 360.0; return FMath::RoundToInt64(D * 10.0) % 3600; };
		auto Sc = [](double V) { return FMath::RoundToInt64(V * 1000.0); };
		return FString::Printf(TEXT("%lld,%lld,%lld|%lld,%lld,%lld|%lld,%lld,%lld"),
			Cm(L.X), Cm(L.Y), Cm(L.Z), Deg(R.Pitch), Deg(R.Yaw), Deg(R.Roll), Sc(S.X), Sc(S.Y), Sc(S.Z));
	}

	/** SHA-1 (hex) of the sorted rounded transforms: same set of instances = same value, whatever the order. */
	inline FString Fingerprint(const TArray<FTransform>& Transforms)
	{
		TArray<FString> Lines; Lines.Reserve(Transforms.Num());
		for (const FTransform& T : Transforms) Lines.Add(TransformLine(T));
		Lines.Sort();
		const FString All = FString::Join(Lines, TEXT("\n"));
		FTCHARToUTF8 Utf8(*All);
		FSHAHash Hash; FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), Hash.Hash);
		return Hash.ToString().ToLower();
	}

	/**
	 * Lot 23: same instances within a tolerance (0.5 cm, 0.05 degree, 0.001 scale), whatever the order.
	 * The fingerprint is an exact match of rounded values: one of thousands of random yaws can sit on a
	 * rounding edge and flip after a transform (lot 23, 20 000 trees moved by an offset). Compare
	 * transformed copies with this instead. Returns the number of instances that do not match.
	 */
	inline int32 CountMismatches(TArray<FTransform> A, TArray<FTransform> B)
	{
		if (A.Num() != B.Num()) return FMath::Max(A.Num(), B.Num());
		auto ByPlace = [](const FTransform& X, const FTransform& Y)
		{
			const FVector P = X.GetLocation(), Q = Y.GetLocation();
			return P.X != Q.X ? P.X < Q.X : P.Y != Q.Y ? P.Y < Q.Y : P.Z < Q.Z;
		};
		A.Sort(ByPlace); B.Sort(ByPlace);
		int32 Bad = 0;
		for (int32 I = 0; I < A.Num(); ++I)
		{
			const bool bPlace = FVector::DistSquared(A[I].GetLocation(), B[I].GetLocation()) <= 0.25;
			const bool bTurn = FMath::RadiansToDegrees(A[I].GetRotation().AngularDistance(B[I].GetRotation())) <= 0.05;
			const bool bSize = (A[I].GetScale3D() - B[I].GetScale3D()).GetAbsMax() <= 0.001;
			if (!(bPlace && bTurn && bSize)) ++Bad;
		}
		return Bad;
	}

	/** True for a package asset save_all may write: under Prefix (e.g. /Game/), not a temporary or engine package. */
	inline bool IsCheckpointPackage(const FString& PackageName, const FString& Prefix)
	{
		if (PackageName.IsEmpty() || Prefix.IsEmpty()) return false;
		if (PackageName.StartsWith(TEXT("/Temp/")) || PackageName.StartsWith(TEXT("/Engine/")) || PackageName.StartsWith(TEXT("/Script/"))) return false;
		FString P = Prefix; if (!P.EndsWith(TEXT("/"))) P += TEXT("/");
		return PackageName.StartsWith(P);
	}
}
