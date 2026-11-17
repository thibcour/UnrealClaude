// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/AssetTextService.h"
#include "Verification/CrashReportParser.h"
#include "Verification/BlueprintBatchValidation.h"
#include "Engine/StaticMesh.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAssetReflectionTest, "UnrealClaude.Text.AssetProperties",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FAssetReflectionTest::RunTest(const FString& Parameters)
{
	UStaticMesh* Mesh = NewObject<UStaticMesh>(); auto O = UnrealClaudeAssetText::DescribeObject(Mesh);
	TestEqual(TEXT("Class is identified"), O->GetStringField(TEXT("class")), UStaticMesh::StaticClass()->GetPathName());
	TestTrue(TEXT("Properties included even without a saved package"), O->HasTypedField<EJson::Object>(TEXT("properties"))); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrashParserTest, "UnrealClaude.Diagnostics.CrashContext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCrashParserTest::RunTest(const FString& Parameters)
{
	FString Error; auto O = UnrealClaudeCrash::Parse(TEXT("<FGenericCrashContext><RuntimeProperties><ErrorMessage>Failure</ErrorMessage><CallStack>Game!Tick</CallStack><UserName>PRIVATE_FIXTURE</UserName></RuntimeProperties></FGenericCrashContext>"), Error);
	TestTrue(TEXT("Known context parsed"), O.IsValid());
	if (O) { TestEqual(TEXT("One stack frame"), O->GetArrayField(TEXT("frames")).Num(), 1); TestFalse(TEXT("Machine data omitted"), O->HasField(TEXT("UserName"))); }
	// Real 5.7.4 reports separate frames with line breaks; FXmlNode content folds them.
	auto M = UnrealClaudeCrash::Parse(TEXT("<FGenericCrashContext><RuntimeProperties><ErrorMessage>A &amp; B</ErrorMessage><CrashType>Ensure</CrashType><IsEnsure>true</IsEnsure><CallStack>Game_A\nGame_B\nGame_C</CallStack><PCallStack>\n\nGame 0x1 + 2 \nGame 0x1 + 3 </PCallStack></RuntimeProperties></FGenericCrashContext>"), Error);
	TestTrue(TEXT("Multi-line context parsed"), M.IsValid());
	if (M)
	{
		TestEqual(TEXT("One frame per line"), M->GetArrayField(TEXT("frames")).Num(), 3);
		TestEqual(TEXT("Portable frames kept per line"), M->GetArrayField(TEXT("portable_frames")).Num(), 2);
		TestEqual(TEXT("Entities decoded"), M->GetStringField(TEXT("error_message")), FString(TEXT("A & B")));
		TestTrue(TEXT("Ensure flagged"), M->GetBoolField(TEXT("is_ensure")));
	}
	TestFalse(TEXT("DTD refused"), UnrealClaudeCrash::Parse(TEXT("<!DOCTYPE x><FGenericCrashContext/>"), Error).IsValid());
	TestFalse(TEXT("Invalid XML refused"), UnrealClaudeCrash::Parse(TEXT("<broken"), Error).IsValid()); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintBatchInputTest, "UnrealClaude.Blueprint.BatchPrevalidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintBatchInputTest::RunTest(const FString& Parameters)
{
	auto P = MakeShared<FJsonObject>(); auto N = MakeShared<FJsonObject>(); N->SetStringField(TEXT("type"), TEXT("Branch"));
	P->SetArrayField(TEXT("nodes"), {MakeShared<FJsonValueObject>(N)});
	auto C = MakeShared<FJsonObject>(); C->SetNumberField(TEXT("from_node"), 0); C->SetNumberField(TEXT("to_node"), .5);
	P->SetArrayField(TEXT("connections"), {MakeShared<FJsonValueObject>(C)}); FString Error;
	TestFalse(TEXT("Fractional node indices rejected before any edit"), UnrealClaudeBlueprintBatch::Validate(P, Error));
	C->SetNumberField(TEXT("to_node"), 2); TestFalse(TEXT("Out-of-range node index rejected"), UnrealClaudeBlueprintBatch::Validate(P, Error));
	C->SetNumberField(TEXT("to_node"), 0); TestTrue(TEXT("Well-formed local references accepted"), UnrealClaudeBlueprintBatch::Validate(P, Error)); return true;
}
#endif
