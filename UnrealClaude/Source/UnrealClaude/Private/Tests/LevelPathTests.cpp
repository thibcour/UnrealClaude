// Copyright Natali Caggiano. MIT license; fork tests (lot 18).
// save_as compares level package names: every spelling of one package must match.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "MCP/MCPLevelPaths.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLevelPathNormalizeTest, "UnrealClaude.LevelPath.Normalize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLevelPathNormalizeTest::RunTest(const FString& Parameters)
{
	using namespace UnrealClaudeLevelPath;
	TestEqual(TEXT("Object path to package"), PackageName(TEXT("/Game/Maps/X.X")), FString(TEXT("/Game/Maps/X")));
	TestEqual(TEXT("Sub-object removed"), PackageName(TEXT("/Game/Maps/X.X:PersistentLevel")), FString(TEXT("/Game/Maps/X")));
	TestEqual(TEXT("Trailing slash and spaces removed"), PackageName(TEXT("  /Game/Maps/X/ ")), FString(TEXT("/Game/Maps/X")));
	TestEqual(TEXT("Backslashes"), PackageName(TEXT("\\Game\\Maps\\X")), FString(TEXT("/Game/Maps/X")));
	TestEqual(TEXT("A dot in a folder is not an object part"), PackageName(TEXT("/Game/v1.2/X")), FString(TEXT("/Game/v1.2/X")));
	TestTrue(TEXT("Package and object path"), SamePackage(TEXT("/Game/Maps/X"), TEXT("/Game/Maps/X.X")));
	TestTrue(TEXT("Letter case ignored"), SamePackage(TEXT("/Game/Maps/InputTest"), TEXT("/game/maps/inputtest")));
	TestFalse(TEXT("Different maps differ"), SamePackage(TEXT("/Game/Maps/InputTest"), TEXT("/Game/Maps/InputTestLourd")));
	TestFalse(TEXT("Prefix is not the same package"), SamePackage(TEXT("/Game/Maps/X"), TEXT("/Game/Maps/X2.X2")));
	return true;
}
#endif
