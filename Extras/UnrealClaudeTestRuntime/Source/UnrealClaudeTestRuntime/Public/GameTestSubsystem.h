// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "GameTestRegistry.h"
#include "GameTestSubsystem.generated.h"

UCLASS()
class UNREALCLAUDETESTRUNTIME_API UGameTestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
private:
	bool Tick(float DeltaSeconds);
	void Finish(bool bPassed, uint8 Code, const FString& Message);
	FTSTicker::FDelegateHandle Handle;
	TUniquePtr<IGameTestScenario> Scenario;
	FGameTestContext Context;
	FString Name, ReportFile, InitialError;
	double StartTime = 0, Timeout = 60;
	uint64 Frames = 0;
	bool bFinished = false, bStarted = false;
};
