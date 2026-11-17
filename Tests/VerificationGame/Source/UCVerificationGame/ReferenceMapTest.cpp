// Copyright Natali Caggiano. MIT license; fork test fixture.
#include "CoreMinimal.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "FileHelpers.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"

namespace
{
void AddReferenceView(UWorld* World)
{
    for (TActorIterator<APlayerStart> It(World);It;++It) if (It->GetActorLabel()==TEXT("FixturePlayerStart")) return;
    auto* Start=World->SpawnActor<APlayerStart>();
    if (Start) { const FVector Position(500,-500,350); Start->SetActorLabel(TEXT("FixturePlayerStart")); Start->SetActorLocation(Position); Start->SetActorRotation((FVector(0,0,50)-Position).Rotation()); }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCreateReferenceMapTest,"UCFixture.CreateReferenceMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCreateReferenceMapTest::RunTest(const FString& Parameters)
{
	if (!FApp::IsUnattended() || FString(FApp::GetProjectName()) != TEXT("UCVerificationGame"))
	{ AddError(TEXT("Map creation is restricted to the dedicated unattended UCVerificationGame fixture")); return false; }
	const FString Package = TEXT("/Game/Maps/Reference");
	const FString File = FPackageName::LongPackageNameToFilename(Package,FPackageName::GetMapPackageExtension());
	if (IFileManager::Get().FileExists(*File)) { AddError(TEXT("Reference map exists; use a fresh disposable fixture copy")); return false; }
	UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
	if (!TestNotNull(TEXT("Reference world created"),World)) return false;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("Engine cube loaded"),Cube)) return false;
	auto* Actor = World->SpawnActor<AStaticMeshActor>();
	if (!TestNotNull(TEXT("Cube actor spawned"),Actor)) return false;
	TestTrue(TEXT("Cube mesh assigned"),Actor->GetStaticMeshComponent()->SetStaticMesh(Cube));
	Actor->SetActorLabel(TEXT("FixtureCube")); Actor->SetActorLocation(FVector(0,0,50)); Actor->SetActorScale3D(FVector(2,2,1));
	auto* Light = World->SpawnActor<ADirectionalLight>();
	if (!TestNotNull(TEXT("Directional light spawned"),Light)) return false;
	Light->SetActorRotation(FRotator(-50,-30,0));
	AddReferenceView(World);
	TestTrue(TEXT("Reference map saved"),UEditorLoadingAndSavingUtils::SaveMap(World,Package)); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpgradeReferenceViewTest,"UCFixture.UpgradeReferenceView",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FUpgradeReferenceViewTest::RunTest(const FString& Parameters)
{
    if (!FApp::IsUnattended() || FString(FApp::GetProjectName())!=TEXT("UCVerificationGame"))
    {AddError(TEXT("Only the dedicated unattended verification fixture is accepted"));return false;}
    const FString Package=TEXT("/Game/Maps/Reference");
    const FString File=FPackageName::LongPackageNameToFilename(Package,FPackageName::GetMapPackageExtension());
    UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(File);
    if (!TestNotNull(TEXT("Owned reference map loaded"),World)) return false;
    AddReferenceView(World);
    return TestTrue(TEXT("Owned map saved with a reproducible player view"),UEditorLoadingAndSavingUtils::SaveMap(World,Package));
}
#endif
