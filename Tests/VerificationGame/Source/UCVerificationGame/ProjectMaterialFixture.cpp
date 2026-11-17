// Copyright Natali Caggiano. MIT license; fork test fixture.
// Creates one known project material with parameter expressions, so MCP text
// export can be checked on project content. Engine content stays read-only.
#include "CoreMinimal.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "MaterialEditingLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCreateProjectMaterialTest,"UCFixture.CreateProjectMaterial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCreateProjectMaterialTest::RunTest(const FString& Parameters)
{
	if (!FApp::IsUnattended() || FString(FApp::GetProjectName()) != TEXT("UCVerificationGame"))
	{ AddError(TEXT("Material creation is restricted to the dedicated unattended UCVerificationGame fixture")); return false; }
	const FString PackageName = TEXT("/Game/Fixture/M_FixtureBase");
	const FString ObjectPath = PackageName + TEXT(".M_FixtureBase");
	const FString File = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	if (IFileManager::Get().FileExists(*File))
	{
		// Idempotent: keep the existing fixture, only check it is the expected material.
		UMaterial* Existing = LoadObject<UMaterial>(nullptr, *ObjectPath);
		return TestNotNull(TEXT("Existing fixture material loads"), Existing);
	}
	UPackage* Package = CreatePackage(*PackageName);
	if (!TestNotNull(TEXT("Fixture material package created"), Package)) return false;
	UMaterial* Material = NewObject<UMaterial>(Package, TEXT("M_FixtureBase"), RF_Public | RF_Standalone | RF_Transactional);
	if (!TestNotNull(TEXT("Fixture material created"), Material)) return false;
	auto* Tint = Cast<UMaterialExpressionVectorParameter>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass(), -400, 0));
	auto* Rough = Cast<UMaterialExpressionScalarParameter>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionScalarParameter::StaticClass(), -400, 250));
	if (!TestNotNull(TEXT("Tint expression"), Tint) || !TestNotNull(TEXT("Roughness expression"), Rough)) return false;
	Tint->ParameterName = TEXT("Tint"); Tint->DefaultValue = FLinearColor(0.8f, 0.2f, 0.1f, 1.f);
	Rough->ParameterName = TEXT("Roughness"); Rough->DefaultValue = 0.35f;
	TestTrue(TEXT("Tint drives base colour"), UMaterialEditingLibrary::ConnectMaterialProperty(Tint, TEXT(""), MP_BaseColor));
	TestTrue(TEXT("Scalar drives roughness"), UMaterialEditingLibrary::ConnectMaterialProperty(Rough, TEXT(""), MP_Roughness));
	UMaterialEditingLibrary::RecompileMaterial(Material);
	FAssetRegistryModule::AssetCreated(Material);
	Package->MarkPackageDirty();
	FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
	return TestTrue(TEXT("Fixture material saved"), UPackage::SavePackage(Package, Material, *File, Args));
}
#endif
