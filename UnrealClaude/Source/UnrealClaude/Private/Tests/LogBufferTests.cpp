// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/LogBufferService.h"
#include "Async/Async.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLogCursorContractTest, "UnrealClaude.Verification.LogCursorContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLogCursorContractTest::RunTest(const FString& Parameters)
{
	FLogBufferService Buffer(16, false);
	for (int32 Index = 0; Index < 20; ++Index) Buffer.Serialize(*FString::FromInt(Index), ELogVerbosity::Log, FName(TEXT("Fixture")));
	FString Error;
	const auto Data = Buffer.Read(0, 100, TEXT(""), TEXT(""), Error);
	TestTrue(TEXT("Dropped entries are explicit"), Data->GetBoolField(TEXT("dropped_before_cursor")));
	TestEqual(TEXT("Bounded retention"), Data->GetArrayField(TEXT("entries")).Num(), 16);
	TestEqual(TEXT("Monotonic cursor"), Data->GetNumberField(TEXT("next_cursor")), 20.0);
	const auto Empty = Buffer.Read(20, 100, TEXT(""), Data->GetStringField(TEXT("session_id")), Error);
	TestEqual(TEXT("No entries repeated"), Empty->GetArrayField(TEXT("entries")).Num(), 0);
	TestFalse(TEXT("Wrong session is refused"), Buffer.Read(0, 100, TEXT(""), TEXT("old-session"), Error).IsValid());
	TestFalse(TEXT("Future cursor is refused"), Buffer.Read(100, 100, TEXT(""), TEXT(""), Error).IsValid());
	const auto Filtered = Buffer.Read(0, 100, TEXT("19"), TEXT(""), Error);
	TestEqual(TEXT("Filter preserves scan cursor"), Filtered->GetNumberField(TEXT("next_cursor")), 20.0);
	TestEqual(TEXT("Filter selects matching message"), Filtered->GetArrayField(TEXT("entries")).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLogConcurrencyContractTest, "UnrealClaude.Verification.LogConcurrency",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLogConcurrencyContractTest::RunTest(const FString& Parameters)
{
	FLogBufferService Buffer(256, false);
	auto Write = [&Buffer]() { for (int32 Index = 0; Index < 100; ++Index) Buffer.Serialize(TEXT("parallel"), ELogVerbosity::Log, FName(TEXT("Fixture"))); };
	auto A = Async(EAsyncExecution::ThreadPool, Write);
	auto B = Async(EAsyncExecution::ThreadPool, Write);
	A.Get(); B.Get();
	FString Error;
	const auto Data = Buffer.Read(0, 1000, TEXT(""), TEXT(""), Error);
	TestEqual(TEXT("All parallel entries receive a cursor"), Data->GetNumberField(TEXT("next_cursor")), 200.0);
	TestEqual(TEXT("No parallel entry lost within capacity"), Data->GetArrayField(TEXT("entries")).Num(), 200);
	return true;
}
#endif
