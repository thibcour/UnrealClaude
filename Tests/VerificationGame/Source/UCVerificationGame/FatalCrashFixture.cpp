// Copyright Natali Caggiano. MIT license; fork test fixture.
// Deliberate, real fatal crash used to validate crash-report reading with symbols.
// Triple guard: unattended run, the dedicated UCVerificationGame fixture, and the
// explicit environment variable UC_ALLOW_FATAL_CRASH=1. It is outside the normal
// UnrealClaude.* prefix and never runs in a regular suite.
#include "CoreMinimal.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "HAL/PlatformMisc.h"

namespace
{
	// Not inlined, so the crash frame carries this exact function name and source line.
	FORCENOINLINE void UCFixtureDeliberateNullWrite(volatile int32* Target)
	{
		*Target = 0x0DEAD; // access violation: a genuine fatal crash, not an assert message
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUCFixtureFatalCrashTest, "UCFixture.FatalCrash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FUCFixtureFatalCrashTest::RunTest(const FString& Parameters)
{
	if (!FApp::IsUnattended() || FString(FApp::GetProjectName()) != TEXT("UCVerificationGame")
		|| FPlatformMisc::GetEnvironmentVariable(TEXT("UC_ALLOW_FATAL_CRASH")) != TEXT("1"))
	{
		AddError(TEXT("Refused: deliberate crash needs -unattended, the UCVerificationGame fixture and UC_ALLOW_FATAL_CRASH=1"));
		return false;
	}
	volatile int32* Null = nullptr;
	UCFixtureDeliberateNullWrite(Null);
	return false;
}
#endif
