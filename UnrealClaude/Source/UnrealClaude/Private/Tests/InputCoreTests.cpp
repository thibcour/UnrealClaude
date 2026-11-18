// Copyright Natali Caggiano. MIT license; fork tests (lot 16).
// Simulated input: every step is validated before anything is sent.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#ifndef UCPERF_NAMESPACE
#define UCPERF_NAMESPACE UCPerfEditor
#endif
#include "Verification/UCInputCore.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputStepValidationTest, "UnrealClaude.Input.StepValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FInputStepValidationTest::RunTest(const FString& Parameters)
{
	auto Parse = [](const TCHAR* Json) { TArray<TSharedPtr<FJsonValue>> A; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), A); return A; };
	UCPERF_NAMESPACE::FInputScript Script; FString Error;
	TestTrue(TEXT("Valid steps accepted"), Script.Start(Parse(TEXT("[{\"key\":\"X\"},{\"click\":{\"screen\":[1,2]}},{\"wheel\":1},{\"move\":{\"delta\":[3,4]}},{\"input_action\":\"IA_Test\"},{\"wait\":0.5}]")), Error));
	TestEqual(TEXT("Six steps"), Script.Total(), 6);
	TestFalse(TEXT("Unknown key refused before sending"), Script.Start(Parse(TEXT("[{\"key\":\"X\"},{\"key\":\"PasUneTouche\"}]")), Error));
	TestTrue(TEXT("Error names the step and the key"), Error.Contains(TEXT("étape 1")) && Error.Contains(TEXT("PasUneTouche")));
	TestFalse(TEXT("Unknown step kind refused"), Script.Start(Parse(TEXT("[{\"sauter\":true}]")), Error));
	TestFalse(TEXT("Empty list refused"), Script.Start(Parse(TEXT("[]")), Error));
	FString TickError; TestTrue(TEXT("Without a game viewport a step fails clearly"), Script.Start(Parse(TEXT("[{\"key\":\"X\"}]")), Error) && Script.Tick(nullptr, 1e9, TickError) && TickError.Contains(TEXT("viewport")));
	return true;
}
#endif
