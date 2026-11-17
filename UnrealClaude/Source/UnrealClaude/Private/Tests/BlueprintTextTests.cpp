// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/BlueprintTextService.h"
#include "Verification/TextExportCommon.h"
#include "Engine/Blueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Algo/Reverse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintTextOrderTest, "UnrealClaude.Text.BlueprintDeterminism",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintTextOrderTest::RunTest(const FString& Parameters)
{
	UBlueprint* BP = NewObject<UBlueprint>(GetTransientPackage());
	UEdGraph* G = NewObject<UEdGraph>(BP); G->GraphGuid = FGuid::NewGuid(); BP->UbergraphPages.Add(G);
	UEdGraphNode* A = NewObject<UEdGraphNode>(G); A->NodeGuid = FGuid::NewGuid(); G->Nodes.Add(A);
	UEdGraphNode* B = NewObject<UEdGraphNode>(G); B->NodeGuid = FGuid::NewGuid(); G->Nodes.Add(B);
	auto* Out = A->CreatePin(EGPD_Output, FName(TEXT("string")), FName(TEXT("Result")));
	auto* In = B->CreatePin(EGPD_Input, FName(TEXT("string")), FName(TEXT("Value")));
	Out->MakeLinkTo(In);
	const FString First = UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
	Algo::Reverse(G->Nodes);
	const FString Second = UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
	TestEqual(TEXT("Graph insertion order does not affect snapshot"), First, Second);
	In->DefaultValue = TEXT("Changed");
	TestNotEqual(TEXT("Changing a default changes the readable snapshot"), Second, UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTextFileBindingTest, "UnrealClaude.Text.FileBinding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTextFileBindingTest::RunTest(const FString& Parameters)
{
	const FString File = FPaths::ProjectSavedDir() / TEXT("UnrealClaudeTests") / (FGuid::NewGuid().ToString() + TEXT(".txt"));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
	FString Error, First, Second;
	TestTrue(TEXT("Fixture written"), FFileHelper::SaveStringToFile(TEXT("first"), *File));
	TestTrue(TEXT("Hash read"), UnrealClaudeText::HashFile(File, First, Error));
	TestTrue(TEXT("Changed fixture written"), FFileHelper::SaveStringToFile(TEXT("second"), *File));
	TestTrue(TEXT("Changed hash read"), UnrealClaudeText::HashFile(File, Second, Error));
	TestNotEqual(TEXT("Binary changes invalidate text binding"), First, Second);
	IFileManager::Get().Delete(*File);
	TestFalse(TEXT("Missing package cannot be hashed"), UnrealClaudeText::HashFile(File, First, Error));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintUnsavedExportTest, "UnrealClaude.Text.UnsavedBlueprint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintUnsavedExportTest::RunTest(const FString& Parameters)
{
	const FString Name = TEXT("/Game/UnrealClaudeTests/Unsaved_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	UPackage* Package = CreatePackage(*Name);
	UBlueprint* BP = NewObject<UBlueprint>(Package, FName(TEXT("Blueprint")), RF_Transient);
	BP->MarkPackageDirty(); FBlueprintTextService Service; FString Error;
	auto O = Service.Export(BP,Error);
	if (!O) { AddError(Error); return false; }
	TestEqual(TEXT("Unsaved state is explicit"),O->GetStringField(TEXT("snapshot_state")),FString(TEXT("unsaved")));
	TestTrue(TEXT("No binary hash invented"),O->GetObjectField(TEXT("asset"))->HasTypedField<EJson::Null>(TEXT("hash")));
	const FString File = FPaths::ProjectDir() / O->GetObjectField(TEXT("asset"))->GetStringField(TEXT("file"));
	TestFalse(TEXT("Exporter did not save the binary"),IFileManager::Get().FileExists(*File));
	TestTrue(TEXT("Readable sidecar exists before binary save"),IFileManager::Get().FileExists(*(File+TEXT(".json"))));
	IFileManager::Get().Delete(*(File+TEXT(".json"))); return true;
}
#endif
