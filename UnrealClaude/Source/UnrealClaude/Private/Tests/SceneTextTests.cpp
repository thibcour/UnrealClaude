// Copyright Natali Caggiano. MIT license; fork tests (lot 16, Q4).
// Scene file: a file that cannot be applied is refused before the level is touched,
// with the actor and the field named.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/SceneText.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSceneFormatValidationTest, "UnrealClaude.Scene.FormatValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSceneFormatValidationTest::RunTest(const FString& Parameters)
{
	auto Run = [](const TCHAR* Json, TArray<UnrealClaudeScene::FActorSpec>& Out, FString& Error)
	{
		TSharedPtr<FJsonObject> Root; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root);
		FString Level; Out.Reset(); return UnrealClaudeScene::Parse(Root, Level, Out, Error);
	};
	TArray<UnrealClaudeScene::FActorSpec> A; FString Error;
	TestTrue(TEXT("Valid file accepted"), Run(TEXT("{\"schema\":\"unrealclaude.scene\",\"actors\":[{\"label\":\"Cube\",\"class\":\"/Script/Engine.StaticMeshActor\",\"location\":[1,2,3],\"rotation\":[0,90,0],\"mesh\":\"\",\"tags\":[\"a\"],\"properties\":{\"bHidden\":\"True\"},\"components\":{\"StaticMeshComponent0\":{\"CastShadow\":\"False\"}}}]}"), A, Error));
	TestTrue(TEXT("Fields read"), A.Num() == 1 && A[0].Location.IsSet() && A[0].Location->Y == 2 && A[0].Rotation->Yaw == 90 && !A[0].Scale.IsSet() && A[0].Mesh.IsSet() && A[0].Properties->FindRef(TEXT("bHidden")) == TEXT("True") && A[0].Components.Contains(TEXT("StaticMeshComponent0")));
	TestFalse(TEXT("Wrong schema refused"), Run(TEXT("{\"schema\":\"autre\",\"actors\":[]}"), A, Error));
	TestFalse(TEXT("Duplicate label refused"), Run(TEXT("{\"schema\":\"unrealclaude.scene\",\"actors\":[{\"label\":\"X\",\"class\":\"C\"},{\"label\":\"X\",\"class\":\"C\"}]}"), A, Error));
	TestTrue(TEXT("Error names the actor"), Error.Contains(TEXT("acteur 1")) && Error.Contains(TEXT("X")));
	TestFalse(TEXT("Bad location refused"), Run(TEXT("{\"schema\":\"unrealclaude.scene\",\"actors\":[{\"label\":\"X\",\"class\":\"C\",\"location\":[1,2]}]}"), A, Error));
	TestTrue(TEXT("Error names the field"), Error.Contains(TEXT("location")));
	TestFalse(TEXT("Non-text property refused"), Run(TEXT("{\"schema\":\"unrealclaude.scene\",\"actors\":[{\"label\":\"X\",\"class\":\"C\",\"properties\":{\"bHidden\":true}}]}"), A, Error));
	TestFalse(TEXT("Missing class refused"), Run(TEXT("{\"schema\":\"unrealclaude.scene\",\"actors\":[{\"label\":\"X\"}]}"), A, Error));
	TestEqual(TEXT("Rounding keeps 1/1000 and drops -0"), UnrealClaudeScene::Round(-0.0001) + UnrealClaudeScene::Round(12.34567), 12.346);
	return true;
}
#endif
