// Copyright Natali Caggiano. MIT license; fork test fixture.
// Creates one deliberately broken Blueprint in the disposable fixture, so MCP
// diagnostics can be checked on a real compiler error with a known node. It never
// touches a user asset. The break mirrors the lot 3 regression test: a reachable
// call (connected to BeginPlay) to a function that does not exist.
#include "CoreMinimal.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "Engine/Blueprint.h"
#include "GameFramework/Actor.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCreateBrokenBlueprintTest,"UCFixture.CreateBrokenBlueprint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCreateBrokenBlueprintTest::RunTest(const FString& Parameters)
{
	if (!FApp::IsUnattended() || FString(FApp::GetProjectName()) != TEXT("UCVerificationGame"))
	{ AddError(TEXT("Broken fixture creation is restricted to the dedicated unattended UCVerificationGame fixture")); return false; }
	AddExpectedErrorPlain(TEXT("UnrealClaudeMissingFunction"), EAutomationExpectedErrorFlags::Contains, 0);
	const FString PackageName = TEXT("/Game/Fixture/BP_FixtureBroken");
	const FString File = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	if (IFileManager::Get().FileExists(*File))
	{
		// Idempotent: keep the existing fixture and only check it still fails to compile.
		UBlueprint* Existing = LoadObject<UBlueprint>(nullptr, *(PackageName + TEXT(".BP_FixtureBroken")));
		if (!TestNotNull(TEXT("Existing broken fixture loads"), Existing)) return false;
		FKismetEditorUtilities::CompileBlueprint(Existing);
		return TestEqual(TEXT("Existing fixture still fails to compile"), (int32)Existing->Status, (int32)BS_Error);
	}
	UPackage* Package = CreatePackage(*PackageName);
	UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), Package, FName(TEXT("BP_FixtureBroken")), BPTYPE_Normal);
	if (!TestNotNull(TEXT("Blueprint created"), BP)) return false;
	UEdGraph* G = FBlueprintEditorUtils::FindEventGraph(BP);
	if (!TestNotNull(TEXT("Event graph"), G)) return false;
	auto* Event = NewObject<UK2Node_Event>(G, NAME_None, RF_Transactional); Event->CreateNewGuid();
	Event->EventReference.SetExternalMember(FName(TEXT("ReceiveBeginPlay")), AActor::StaticClass());
	Event->bOverrideFunction = true; G->Nodes.Add(Event); Event->AllocateDefaultPins();
	auto* Call = NewObject<UK2Node_CallFunction>(G, NAME_None, RF_Transactional); Call->CreateNewGuid();
	Call->SetFromFunction(UKismetSystemLibrary::StaticClass()->FindFunctionByName(FName(TEXT("PrintString"))));
	Call->NodePosX = 400; Call->NodeComment = TEXT("UCFixture deliberate missing function");
	G->Nodes.Add(Call); Call->AllocateDefaultPins();
	Call->FunctionReference.SetExternalMember(FName(TEXT("UnrealClaudeMissingFunction")), UKismetSystemLibrary::StaticClass());
	UEdGraphPin* Then = Event->FindPin(UEdGraphSchema_K2::PN_Then);
	UEdGraphPin* Execute = Call->FindPin(UEdGraphSchema_K2::PN_Execute);
	if (!TestNotNull(TEXT("Event execution output"), Then) || !TestNotNull(TEXT("Call execution input"), Execute)) return false;
	TestTrue(TEXT("Invalid call is reachable"), G->GetSchema()->TryCreateConnection(Then, Execute));
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (!TestEqual(TEXT("Fixture really fails to compile"), (int32)BP->Status, (int32)BS_Error)) return false;
	FAssetRegistryModule::AssetCreated(BP);
	Package->MarkPackageDirty();
	FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
	AddInfo(TEXT("Broken call node: ") + Call->GetName());
	return TestTrue(TEXT("Broken fixture saved"), UPackage::SavePackage(Package, BP, *File, Args));
}
#endif
