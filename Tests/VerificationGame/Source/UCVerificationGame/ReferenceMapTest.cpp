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
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/SkyLight.h"
#include "Components/LightComponent.h"

namespace
{
void AddReferenceView(UWorld* World)
{
    for (TActorIterator<APlayerStart> It(World);It;++It) if (It->GetActorLabel()==TEXT("FixturePlayerStart")) return;
    auto* Start=World->SpawnActor<APlayerStart>();
    if (Start) { const FVector Position(500,-500,350); Start->SetActorLabel(TEXT("FixturePlayerStart")); Start->SetActorLocation(Position); Start->SetActorRotation((FVector(0,0,50)-Position).Rotation()); }
}
template<typename T> T* FindLabelled(UWorld* World, const TCHAR* Label)
{
    for (TActorIterator<T> It(World);It;++It) if (It->GetActorLabel()==Label) return *It;
    return nullptr;
}
// Lot 14 (B9): a readable scene for captures. Floor, sky, sky light and a sun.
// Idempotent: each element is found by its label before being created.
bool AddReferenceEnvironment(UWorld* World, FString& Error)
{
    if (!FindLabelled<AStaticMeshActor>(World,TEXT("FixtureFloor")))
    {
        UStaticMesh* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Floor=Plane?World->SpawnActor<AStaticMeshActor>():nullptr;
        if (!Floor || !Floor->GetStaticMeshComponent()->SetStaticMesh(Plane)) { Error=TEXT("Floor"); return false; }
        Floor->SetActorLabel(TEXT("FixtureFloor")); Floor->SetActorLocation(FVector::ZeroVector); Floor->SetActorScale3D(FVector(40,40,1));
    }
    ADirectionalLight* Sun=FindLabelled<ADirectionalLight>(World,TEXT("FixtureSun"));
    if (!Sun) for (TActorIterator<ADirectionalLight> It(World);It;++It) { Sun=*It; break; }
    if (!Sun) Sun=World->SpawnActor<ADirectionalLight>();
    if (!Sun) { Error=TEXT("Sun"); return false; }
    Sun->SetActorLabel(TEXT("FixtureSun")); Sun->SetActorRotation(FRotator(-50,-30,0));
    if (UDirectionalLightComponent* C=Cast<UDirectionalLightComponent>(Sun->GetLightComponent())) { C->SetAtmosphereSunLight(true); C->SetIntensity(6.f); }
    if (!FindLabelled<AActor>(World,TEXT("FixtureSky")))
    {
        AActor* Sky=World->SpawnActor<AActor>();
        if (!Sky) { Error=TEXT("Sky"); return false; }
        auto* Atmosphere=NewObject<USkyAtmosphereComponent>(Sky,TEXT("SkyAtmosphere"),RF_Transactional);
        Sky->SetRootComponent(Atmosphere); Sky->AddInstanceComponent(Atmosphere); Atmosphere->RegisterComponent();
        Sky->SetActorLabel(TEXT("FixtureSky"));
    }
    if (!FindLabelled<ASkyLight>(World,TEXT("FixtureSkyLight")))
    {
        auto* SkyLight=World->SpawnActor<ASkyLight>();
        if (!SkyLight) { Error=TEXT("SkyLight"); return false; }
        SkyLight->SetActorLabel(TEXT("FixtureSkyLight"));
        if (USkyLightComponent* C=SkyLight->GetLightComponent()) { C->SetMobility(EComponentMobility::Movable); C->bRealTimeCapture=true; C->SetIntensity(1.f); }
    }
    return true;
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
	FString EnvError; TestTrue(TEXT("Reference environment added"),AddReferenceEnvironment(World,EnvError));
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
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLightReferenceMapTest,"UCFixture.LightReferenceMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLightReferenceMapTest::RunTest(const FString& Parameters)
{
    if (!FApp::IsUnattended() || FString(FApp::GetProjectName())!=TEXT("UCVerificationGame"))
    {AddError(TEXT("Only the dedicated unattended verification fixture is accepted"));return false;}
    const FString Package=TEXT("/Game/Maps/Reference");
    const FString File=FPackageName::LongPackageNameToFilename(Package,FPackageName::GetMapPackageExtension());
    UWorld* World=UEditorLoadingAndSavingUtils::LoadMap(File);
    if (!TestNotNull(TEXT("Owned reference map loaded"),World)) return false;
    FString Error;
    if (!TestTrue(TEXT("Floor, sky, sky light and sun present"),AddReferenceEnvironment(World,Error))) { AddError(Error); return false; }
    TestNotNull(TEXT("FixtureFloor"),FindLabelled<AStaticMeshActor>(World,TEXT("FixtureFloor")));
    TestNotNull(TEXT("FixtureSun"),FindLabelled<ADirectionalLight>(World,TEXT("FixtureSun")));
    TestNotNull(TEXT("FixtureSkyLight"),FindLabelled<ASkyLight>(World,TEXT("FixtureSkyLight")));
    TestNotNull(TEXT("FixtureSky"),FindLabelled<AActor>(World,TEXT("FixtureSky")));
    return TestTrue(TEXT("Owned map saved with its environment"),UEditorLoadingAndSavingUtils::SaveMap(World,Package));
}
#endif
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "InputTestFixture.h"
#include "GameFramework/WorldSettings.h"
#include "Camera/CameraActor.h"
// Lot 16: /Game/Maps/InputTest, a top-down map for simulated input (click places,
// Delete removes, K clears). Replayable: the map is created once, then reused.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCreateInputTestMapTest,"UCFixture.CreateInputTestMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCreateInputTestMapTest::RunTest(const FString& Parameters)
{
    if (!FApp::IsUnattended() || FString(FApp::GetProjectName())!=TEXT("UCVerificationGame"))
    {AddError(TEXT("Only the dedicated unattended verification fixture is accepted"));return false;}
    const FString Package=TEXT("/Game/Maps/InputTest");
    const FString File=FPackageName::LongPackageNameToFilename(Package,FPackageName::GetMapPackageExtension());
    UWorld* World=IFileManager::Get().FileExists(*File) ? UEditorLoadingAndSavingUtils::LoadMap(File) : UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!TestNotNull(TEXT("Input test world"),World)) return false;
    FString Error;
    if (!TestTrue(TEXT("Floor, sky and lights"),AddReferenceEnvironment(World,Error))) { AddError(Error); return false; }
    if (AStaticMeshActor* Floor=FindLabelled<AStaticMeshActor>(World,TEXT("FixtureFloor"))) Floor->SetActorScale3D(FVector(30,30,1));
    if (!FindLabelled<ACameraActor>(World,TEXT("InputCamera")))
    {
        ACameraActor* Camera=World->SpawnActor<ACameraActor>(FVector(0,0,1600),FRotator(-90,0,0));
        if (!TestNotNull(TEXT("Camera"),Camera)) return false;
        Camera->SetActorLabel(TEXT("InputCamera"));
    }
    World->GetWorldSettings()->DefaultGameMode=AUCInputTestGameMode::StaticClass();
    return TestTrue(TEXT("Input test map saved"),UEditorLoadingAndSavingUtils::SaveMap(World,Package));
}
#endif
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
// Lot 16 (Q8): /Game/Fixture/M_UCShaderErreur, a material whose Custom node holds invalid
// HLSL, so the shaders tool can be checked on a real compile error. Saved WITHOUT being
// compiled here (the error is meant to be found by the tool).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCreateBrokenMaterialTest,"UCFixture.CreateBrokenMaterial",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCreateBrokenMaterialTest::RunTest(const FString& Parameters)
{
    if (!FApp::IsUnattended() || FString(FApp::GetProjectName())!=TEXT("UCVerificationGame"))
    {AddError(TEXT("Only the dedicated unattended verification fixture is accepted"));return false;}
    const FString Package=TEXT("/Game/Fixture/M_UCShaderErreur");
    // Replayable: an existing broken material is kept (recreating it over the loaded one crashed).
    if (FPackageName::DoesPackageExist(Package))
        return TestNotNull(TEXT("Existing broken material"),LoadObject<UMaterial>(nullptr,TEXT("/Game/Fixture/M_UCShaderErreur.M_UCShaderErreur")));
    UPackage* Pkg=CreatePackage(*Package);
    UMaterial* Mat=NewObject<UMaterial>(Pkg,TEXT("M_UCShaderErreur"),RF_Public|RF_Standalone|RF_Transactional);
    UMaterialExpressionCustom* Custom=NewObject<UMaterialExpressionCustom>(Mat);
    Custom->Code=TEXT("return 1 +;");
    Custom->OutputType=CMOT_Float3;
    Mat->GetExpressionCollection().AddExpression(Custom);
    Mat->GetEditorOnlyData()->BaseColor.Expression=Custom;
    FAssetRegistryModule::AssetCreated(Mat); Mat->MarkPackageDirty();
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    const FString File=FPackageName::LongPackageNameToFilename(Package,FPackageName::GetAssetPackageExtension());
    return TestTrue(TEXT("Broken material saved"),UPackage::SavePackage(Pkg,Mat,*File,Args));
}
#endif
