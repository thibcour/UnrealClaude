// Copyright Natali Caggiano. MIT license; disposable integration fixture only.
#include "CoreMinimal.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

// Intentionally outside the normal UnrealClaude suite. These are selected only
// by the integration harness to verify failed/cancelled/timed-out results.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVerificationIntentionalFailure,
    "UCFixture.AutomationFailure", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FVerificationIntentionalFailure::RunTest(const FString& Parameters)
{
    AddError(TEXT("UCFixture expected failure: verify structured errors are returned"));
    return false;
}

class FVerificationSlowCommand : public IAutomationLatentCommand
{
    const double Until = FPlatformTime::Seconds() + 60.;
public:
    virtual bool Update() override { return FPlatformTime::Seconds() >= Until; }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVerificationIntentionalSlowTest,
    "UCFixture.AutomationSlow", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FVerificationIntentionalSlowTest::RunTest(const FString& Parameters)
{
    AddCommand(new FVerificationSlowCommand()); // AddCommand takes ownership.
    return true;
}
#endif
