// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "BlueprintGraphEditor.h"
#include "MCP/Tools/MCPTool_BlueprintModify.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Blueprint.h"
#include "GameFramework/Actor.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "UObject/Package.h"
#include "Verification/BlueprintBatchValidation.h"
#include "Verification/BlueprintEditGuard.h"
#include "Verification/BlueprintTextService.h"
#include "Verification/TextExportCommon.h"
#include "BlueprintLoader.h"
#include "Editor.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
	UBlueprint* Fixture()
	{
		UPackage* Package = CreatePackage(*(TEXT("/Game/UnrealClaudeTests/BP_") + FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), Package, FName(TEXT("Fixture")), BPTYPE_Normal);
        if (BP) BP->SetFlags(RF_Transient);
        return BP;
	}
	UEdGraph* Graph(UBlueprint* BP)
	{
		UEdGraph* G = FBlueprintEditorUtils::CreateNewGraph(BP, FName(TEXT("RegressionGraph")), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
		BP->UbergraphPages.Add(G); return G;
	}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintSchemaConnectionTest, "UnrealClaude.Blueprint.SchemaConnectionReplacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintSchemaConnectionTest::RunTest(const FString& Parameters)
{
	UBlueprint* BP = Fixture(); if (!TestNotNull(TEXT("Blueprint created in memory"), BP)) return false;
	UEdGraph* G = Graph(BP);
	auto Make = [&](const TCHAR* Name)
	{
		auto* N = NewObject<UK2Node_IfThenElse>(G); N->CreateNewGuid(); G->Nodes.Add(N);
		FBlueprintGraphEditor::SetNodeId(N, Name); return N;
	};
	auto* A = Make(TEXT("A")); auto* B = Make(TEXT("B")); auto* C = Make(TEXT("C"));
	auto* AP = A->CreatePin(EGPD_Output, UEdGraphSchema_K2::PC_Boolean, FName(TEXT("Value")));
	auto* BPIn = B->CreatePin(EGPD_Input, UEdGraphSchema_K2::PC_Boolean, FName(TEXT("Value")));
	auto* CP = C->CreatePin(EGPD_Output, UEdGraphSchema_K2::PC_Boolean, FName(TEXT("Value")));
	FString Error;
	TestTrue(TEXT("First connection"), FBlueprintGraphEditor::ConnectPins(G, TEXT("A"), TEXT("Value"), TEXT("B"), TEXT("Value"), Error));
	TestTrue(TEXT("Replacement connection"), FBlueprintGraphEditor::ConnectPins(G, TEXT("C"), TEXT("Value"), TEXT("B"), TEXT("Value"), Error));
	TestEqual(TEXT("Input has exactly one source"), BPIn->LinkedTo.Num(), 1);
	TestTrue(TEXT("New source retained"), BPIn->LinkedTo.Contains(CP));
	TestFalse(TEXT("Previous source removed symmetrically"), AP->LinkedTo.Contains(BPIn));
	TestFalse(TEXT("Deleted or unknown node id is rejected"), FBlueprintGraphEditor::ConnectPins(G, TEXT("missing"), TEXT("Value"), TEXT("B"), TEXT("Value"), Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintEmptyDefaultTest, "UnrealClaude.Blueprint.EmptyAndReadonlyDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintEmptyDefaultTest::RunTest(const FString& Parameters)
{
	UBlueprint* BP = Fixture(); if (!TestNotNull(TEXT("Blueprint created"), BP)) return false;
	UEdGraph* G = Graph(BP);
	auto* N = NewObject<UK2Node_CallFunction>(G); N->CreateNewGuid(); G->Nodes.Add(N);
	N->SetFromFunction(UKismetSystemLibrary::StaticClass()->FindFunctionByName(FName(TEXT("PrintString")))); N->AllocateDefaultPins();
	FBlueprintGraphEditor::SetNodeId(N, TEXT("printer"));
	UEdGraphPin* Pin = N->FindPin(FName(TEXT("InString"))); if (!TestNotNull(TEXT("String input exists"), Pin)) return false;
	Pin->DefaultValue = TEXT("Before");
	auto P = MakeShared<FJsonObject>(); P->SetStringField(TEXT("operation"), TEXT("set_pin_value")); P->SetStringField(TEXT("blueprint_path"), BP->GetPathName());
	P->SetStringField(TEXT("graph_name"), G->GetName()); P->SetStringField(TEXT("node_id"), TEXT("printer")); P->SetStringField(TEXT("pin_name"), TEXT("InString")); P->SetStringField(TEXT("pin_value"), TEXT(""));
	FMCPTool_BlueprintModify Tool; auto Result = Tool.Execute(P);
	TestTrue(TEXT("MCP accepts an explicit empty string"), Result.bSuccess);
	TestEqual(TEXT("String was cleared"), Pin->DefaultValue, FString());
	Pin->bDefaultValueIsReadOnly = true; FString Error;
	TestFalse(TEXT("Read-only default rejected"), FBlueprintGraphEditor::SetPinDefaultValue(G, TEXT("printer"), TEXT("InString"), TEXT("Changed"), Error));
	TestEqual(TEXT("Rejected edit preserves prior value"), Pin->DefaultValue, FString());
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintBatchRollbackTest, "UnrealClaude.Blueprint.FailedBatchRestoresSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintBatchRollbackTest::RunTest(const FString& Parameters)
{
    UBlueprint* BP = Fixture(); if (!TestNotNull(TEXT("Blueprint created"), BP)) return false;
    UEdGraph* G = Graph(BP);
    if (!TestTrue(TEXT("Initial fixture compiles"), FBlueprintLoader::CompileBlueprintWithResult(BP).bSuccess)) return false;
    BP->GetOutermost()->SetDirtyFlag(false);
    const FString Before = UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
    auto P = MakeShared<FJsonObject>(); P->SetStringField(TEXT("operation"), TEXT("add_nodes"));
    P->SetStringField(TEXT("blueprint_path"), BP->GetPathName()); P->SetStringField(TEXT("graph_name"), G->GetName());
    TArray<TSharedPtr<FJsonValue>> Nodes;
    for (int32 I=0; I<2; ++I) { auto N=MakeShared<FJsonObject>(); N->SetStringField(TEXT("type"),TEXT("Branch")); Nodes.Add(MakeShared<FJsonValueObject>(N)); }
    P->SetArrayField(TEXT("nodes"),Nodes);
    auto C=MakeShared<FJsonObject>(); C->SetNumberField(TEXT("from_node"),0); C->SetNumberField(TEXT("to_node"),1);
    C->SetStringField(TEXT("from_pin"),TEXT("MissingPin")); C->SetStringField(TEXT("to_pin"),TEXT("execute"));
    P->SetArrayField(TEXT("connections"),{MakeShared<FJsonValueObject>(C)});
    FMCPTool_BlueprintModify Tool; const auto R=Tool.Execute(P);
    TestFalse(TEXT("Failed connection remains a failure"),R.bSuccess);
    TestEqual(TEXT("Entire source restored after failed batch"),UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP)),Before);
    if (!TestTrue(TEXT("Failure contains rollback details"),R.Data && R.Data->HasField(TEXT("rollback")))) return false;
    TestTrue(TEXT("Rollback verified"),R.Data->GetObjectField(TEXT("rollback"))->GetBoolField(TEXT("restored")));
    TestFalse(TEXT("No partial modification"),R.Data->GetBoolField(TEXT("partial_modification")));
    TestFalse(TEXT("Original clean package state restored"),BP->GetOutermost()->IsDirty()); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintCompileRollbackTest, "UnrealClaude.Blueprint.FailedCompileRestoresSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintCompileRollbackTest::RunTest(const FString& Parameters)
{
    UBlueprint* BP=Fixture(); if (!TestNotNull(TEXT("Blueprint created"),BP)) return false;
    UEdGraph* G=Graph(BP);
    if (!TestTrue(TEXT("Initial fixture compiles"),FBlueprintLoader::CompileBlueprintWithResult(BP).bSuccess)) return false;
    const FString Before=UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP));
    AddExpectedErrorPlain(TEXT("UnrealClaudeMissingFunction"),EAutomationExpectedErrorFlags::Contains,0);
    const auto R=UnrealClaudeBlueprintEdit::Run(BP,TEXT("compile-failure-regression"),[&]()
    {
        auto* Event=NewObject<UK2Node_Event>(G,NAME_None,RF_Transactional); Event->CreateNewGuid();
        Event->EventReference.SetExternalMember(FName(TEXT("ReceiveBeginPlay")),AActor::StaticClass());
        Event->bOverrideFunction=true; G->Nodes.Add(Event); Event->AllocateDefaultPins();
        auto* N=NewObject<UK2Node_CallFunction>(G,NAME_None,RF_Transactional); N->CreateNewGuid();
        N->SetFromFunction(UKismetSystemLibrary::StaticClass()->FindFunctionByName(FName(TEXT("PrintString"))));
        G->Nodes.Add(N); N->AllocateDefaultPins();
        // Keep real execution pins, then break the referenced function. An
        // unconnected invalid call is pruned and does not test compile failure.
        N->FunctionReference.SetExternalMember(FName(TEXT("UnrealClaudeMissingFunction")),UKismetSystemLibrary::StaticClass());
        UEdGraphPin* Then=Event->FindPin(UEdGraphSchema_K2::PN_Then);
        UEdGraphPin* Execute=N->FindPin(UEdGraphSchema_K2::PN_Execute);
        if (!TestNotNull(TEXT("Event execution output"),Then) || !TestNotNull(TEXT("Call execution input"),Execute)) return FMCPToolResult::Error(TEXT("Fixture pins missing"));
        TestTrue(TEXT("Invalid call is reachable"),G->GetSchema()->TryCreateConnection(Then,Execute));
        const auto Compilation=FBlueprintLoader::CompileBlueprintWithResult(BP);
        TestFalse(TEXT("Injected missing function really fails compilation"),Compilation.bSuccess);
        TestTrue(TEXT("Compiler identifies an error"),Compilation.ErrorCount>0);
        return FMCPToolResult::Error(TEXT("Expected injected compile failure"));
    });
    TestFalse(TEXT("Original operation remains failed"),R.bSuccess);
    TestEqual(TEXT("Source restored after actual failed compilation"),UnrealClaudeText::Canonical(FBlueprintTextService::Describe(BP)),Before);
    TestTrue(TEXT("Restored Blueprint compiles"),FBlueprintLoader::CompileBlueprintWithResult(BP).bSuccess);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintForeignTransactionTest, "UnrealClaude.Blueprint.ForeignTransactionPreserved",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlueprintForeignTransactionTest::RunTest(const FString& Parameters)
{
    UBlueprint* BP=Fixture(); if (!TestNotNull(TEXT("Blueprint created"),BP) || !GEditor) return false;
    const int32 Transaction=GEditor->BeginTransaction(TEXT("UnrealClaude.TestUser"),FText::FromString(TEXT("Simulated user operation")),BP);
    if (!TestTrue(TEXT("User transaction began"),Transaction>=0)) return false;
    bool bWorkCalled=false;
    const auto R=UnrealClaudeBlueprintEdit::Run(BP,TEXT("must-not-run"),[&]() {bWorkCalled=true;return FMCPToolResult::Success(TEXT("Unexpected"));});
    const bool bStillActive=GEditor->IsTransactionActive();
    GEditor->EndTransaction();
    TestFalse(TEXT("Concurrent edit refused"),R.bSuccess);
    TestFalse(TEXT("No edit executed"),bWorkCalled);
    TestTrue(TEXT("User transaction stayed open and was not undone"),bStillActive); return true;
}
#endif
