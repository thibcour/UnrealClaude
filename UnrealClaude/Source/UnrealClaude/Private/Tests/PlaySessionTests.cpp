// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/PlaySessionService.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayWaitContractTest, "UnrealClaude.Verification.PlayWaitContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FPlayWaitContractTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Time alone cannot satisfy a frame target"), FPlaySessionService::WaitSatisfied(5, 1, 2, 3));
	TestFalse(TEXT("Frames alone cannot satisfy a time target"), FPlaySessionService::WaitSatisfied(1, 10, 2, 3));
	TestTrue(TEXT("Both requested thresholds must be reached"), FPlaySessionService::WaitSatisfied(2, 3, 2, 3));
	TestTrue(TEXT("Frame-only wait"), FPlaySessionService::WaitSatisfied(0, 3, 0, 3));
	TestTrue(TEXT("Time-only wait"), FPlaySessionService::WaitSatisfied(2, 0, 2, 0));
	return true;
}
#endif
