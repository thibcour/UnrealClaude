// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "GameTestRegistry.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace
{
class FSeedScenario : public IGameTestScenario
{
public:
	virtual EGameTestState Tick(FGameTestContext& C, float Delta, FString& Detail) override
	{
		FRandomStream Reference(C.Seed); const auto Expected = Reference.RandRange(0, 1000000);
		return C.Random.RandRange(0, 1000000) == Expected ? EGameTestState::Passed : EGameTestState::Failed;
	}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameTestRegistryTest, "UnrealClaude.Runtime.RegistryAndSeed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGameTestRegistryTest::RunTest(const FString& Parameters)
{
	const FString Name = TEXT("Registry.FixtureSeed");
	TestTrue(TEXT("Game registers its factory"), FGameTestRegistry::Register(Name, [] { return MakeUnique<FSeedScenario>(); }));
	TestFalse(TEXT("Duplicate registration rejected"), FGameTestRegistry::Register(Name, [] { return MakeUnique<FSeedScenario>(); }));
	TestFalse(TEXT("Unknown scenario is not fabricated"), FGameTestRegistry::Create(TEXT("Unknown")).IsValid());
	FGameTestContext C; C.Seed = 7031; C.Random.Initialize(C.Seed); FString Detail;
	auto S = FGameTestRegistry::Create(Name); TestTrue(TEXT("Fixed seed is reproducible in this fixture"), S && S->Tick(C, .01f, Detail) == EGameTestState::Passed);
	FGameTestRegistry::Unregister(Name); TestFalse(TEXT("Factory removed"), FGameTestRegistry::Create(Name).IsValid()); return true;
}
#endif
