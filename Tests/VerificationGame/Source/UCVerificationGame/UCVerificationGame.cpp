// Copyright Natali Caggiano. MIT license; fork test fixture.
#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "GameTestRegistry.h"
#include "VerificationSave.h"
#include "Kismet/GameplayStatics.h"

namespace
{
class FFixtureScenario : public IGameTestScenario
{
	FString Mode; double Progress = 0;
public:
	explicit FFixtureScenario(const FString& In) : Mode(In) {}
	virtual EGameTestState Tick(FGameTestContext& C, float Delta, FString& Detail) override
	{
		if (Mode == TEXT("Timeout")) return EGameTestState::Running;
		if (Mode == TEXT("Fail")) { Detail = TEXT("Expected fixture failure"); return EGameTestState::Failed; }
		if (Mode == TEXT("Seed"))
		{
			FRandomStream Reference(C.Seed); const int32 Value = C.Random.RandRange(0,1000000);
			Detail = FString::Printf(TEXT("seed=%d value=%d"),C.Seed,Value);
			return Value == Reference.RandRange(0,1000000) ? EGameTestState::Passed : EGameTestState::Failed;
		}
		if (Mode == TEXT("Speed"))
		{
			Progress += C.SimSpeed; Detail = FString::Printf(TEXT("fixture simulation progress=%f"),Progress);
			return Progress >= 16 ? EGameTestState::Passed : EGameTestState::Running;
		}
		if (Mode == TEXT("SaveRoundtrip"))
		{
			auto* Save = Cast<UVerificationSave>(UGameplayStatics::CreateSaveGameObject(UVerificationSave::StaticClass()));
			if (!Save) { Detail = TEXT("CreateSaveGameObject failed"); return EGameTestState::Failed; }
			Save->StoredValue = C.Seed; TArray<uint8> Data;
			if (!UGameplayStatics::SaveGameToMemory(Save,Data)) { Detail = TEXT("SaveGameToMemory failed"); return EGameTestState::Failed; }
			auto* Restored = Cast<UVerificationSave>(UGameplayStatics::LoadGameFromMemory(Data));
			Detail = TEXT("Engine save serialization in memory; no user save file touched");
			return Restored && Restored->StoredValue == C.Seed ? EGameTestState::Passed : EGameTestState::Failed;
		}
		Detail = TEXT("Expected fixture success"); return EGameTestState::Passed;
	}
};
class FVerificationGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if !UE_BUILD_SHIPPING
		for (const FString Mode : {TEXT("Pass"),TEXT("Fail"),TEXT("Seed"),TEXT("Speed"),TEXT("Timeout"),TEXT("SaveRoundtrip")})
			FGameTestRegistry::Register(TEXT("Fixture.")+Mode,[Mode] { return MakeUnique<FFixtureScenario>(Mode); });
#endif
	}
	virtual void ShutdownModule() override
	{
#if !UE_BUILD_SHIPPING
		for (const FString Mode : {TEXT("Pass"),TEXT("Fail"),TEXT("Seed"),TEXT("Speed"),TEXT("Timeout"),TEXT("SaveRoundtrip")}) FGameTestRegistry::Unregister(TEXT("Fixture.")+Mode);
#endif
	}
};
}
IMPLEMENT_PRIMARY_GAME_MODULE(FVerificationGameModule, UCVerificationGame, "UCVerificationGame")
