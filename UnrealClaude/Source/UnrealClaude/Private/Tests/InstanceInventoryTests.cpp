// Copyright Natali Caggiano. MIT license; fork regression tests (lot 22).
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/InstanceInventory.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInstanceFingerprintOrderTest, "UnrealClaude.Instances.FingerprintOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FInstanceFingerprintOrderTest::RunTest(const FString& Parameters)
{
	const FTransform A(FRotator(0, 90, 0), FVector(100, 200, 30), FVector(1));
	const FTransform B(FRotator(0, 0, 0), FVector(-500, 40, 12), FVector(1.5));
	const FString AB = UnrealClaudeInstances::Fingerprint({ A, B });
	const FString BA = UnrealClaudeInstances::Fingerprint({ B, A });
	TestEqual(TEXT("same set, other order, same fingerprint"), AB, BA);
	TestEqual(TEXT("SHA-1 hex"), AB.Len(), 40);
	TestNotEqual(TEXT("one instance fewer changes the fingerprint"), UnrealClaudeInstances::Fingerprint({ A }), AB);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInstanceFingerprintRoundingTest, "UnrealClaude.Instances.FingerprintRounding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FInstanceFingerprintRoundingTest::RunTest(const FString& Parameters)
{
	const FTransform A(FRotator(0, 45, 0), FVector(1000, 2000, 300), FVector(1));
	// Float noise of a save / reload round trip: 0.2 mm, 0.001 degree, yaw 360 = 0.
	const FTransform Noise(FRotator(0, 45.001, 0), FVector(1000.002, 1999.998, 300.0), FVector(1.0000001));
	const FTransform Wrapped(FRotator(0, 405, 0), FVector(1000, 2000, 300), FVector(1));
	TestEqual(TEXT("noise below the rounding is ignored"), UnrealClaudeInstances::Fingerprint({ Noise }), UnrealClaudeInstances::Fingerprint({ A }));
	TestEqual(TEXT("yaw 405 = yaw 45"), UnrealClaudeInstances::Fingerprint({ Wrapped }), UnrealClaudeInstances::Fingerprint({ A }));
	const FTransform Moved(FRotator(0, 45, 0), FVector(1002, 2000, 300), FVector(1));
	TestNotEqual(TEXT("a 2 cm move changes the fingerprint"), UnrealClaudeInstances::Fingerprint({ Moved }), UnrealClaudeInstances::Fingerprint({ A }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointPackageFilterTest, "UnrealClaude.Instances.CheckpointPackageFilter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointPackageFilterTest::RunTest(const FString& Parameters)
{
	using UnrealClaudeInstances::IsCheckpointPackage;
	TestTrue(TEXT("map under /Game/"), IsCheckpointPackage(TEXT("/Game/Maps/Cite"), TEXT("/Game/")));
	TestTrue(TEXT("layer info, prefix without slash"), IsCheckpointPackage(TEXT("/Game/Landscape/Layers/LI_Herbe"), TEXT("/Game")));
	TestTrue(TEXT("external actor of a World Partition map"), IsCheckpointPackage(TEXT("/Game/__ExternalActors__/Maps/Cite/A/B/XYZ"), TEXT("/Game/")));
	TestFalse(TEXT("never-saved map in /Temp"), IsCheckpointPackage(TEXT("/Temp/Untitled_1"), TEXT("/Game/")));
	TestFalse(TEXT("engine content"), IsCheckpointPackage(TEXT("/Engine/BasicShapes/Cube"), TEXT("/Game/")));
	TestFalse(TEXT("outside the prefix"), IsCheckpointPackage(TEXT("/Game/Other/X"), TEXT("/Game/Maps/")));
	TestFalse(TEXT("prefix is a folder, not a name start"), IsCheckpointPackage(TEXT("/Game/MapsOld/X"), TEXT("/Game/Maps")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInstanceToleranceCompareTest, "UnrealClaude.Instances.ToleranceCompare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FInstanceToleranceCompareTest::RunTest(const FString& Parameters)
{
	using UnrealClaudeInstances::CountMismatches;
	const FTransform A(FRotator(0, 12.35, 0), FVector(1000, 2000, 300), FVector(2));
	const FTransform B(FRotator(0, 200, 0), FVector(-700, 50, 10), FVector(1));
	// Lot 23 case: yaw on a rounding edge (12.35) plus float noise -> the fingerprint flips, the comparison must not.
	const FTransform AEdge(FRotator(0, 12.3500001, 0), FVector(1000.003, 1999.997, 300.0), FVector(2.0000001));
	TestNotEqual(TEXT("the exact fingerprint does flip on the edge"), UnrealClaudeInstances::Fingerprint({ AEdge }), UnrealClaudeInstances::Fingerprint({ FTransform(FRotator(0, 12.3499999, 0), A.GetLocation(), A.GetScale3D()) }));
	TestEqual(TEXT("edge noise, other order: no mismatch"), CountMismatches({ A, B }, { B, AEdge }), 0);
	const FTransform AMoved(FRotator(0, 12.35, 0), FVector(1001, 2000, 300), FVector(2));
	TestEqual(TEXT("a 1 cm move is a mismatch"), CountMismatches({ A, B }, { AMoved, B }), 1);
	const FTransform ATurned(FRotator(0, 12.5, 0), FVector(1000, 2000, 300), FVector(2));
	TestEqual(TEXT("0.15 degree is a mismatch"), CountMismatches({ A, B }, { ATurned, B }), 1);
	TestEqual(TEXT("different counts"), CountMismatches({ A, B }, { A }), 2);
	return true;
}

#endif
