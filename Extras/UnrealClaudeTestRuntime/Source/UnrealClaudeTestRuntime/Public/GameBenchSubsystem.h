// Copyright Natali Caggiano. MIT license; fork additions (lot 15).
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameBenchSubsystem.generated.h"

// Packaged-game performance measurement, active only with -GameBench=<seconds>
// (never in Shipping). Loads the map given on the command line, warms up, measures
// N runs, writes a JSON report with the same keys as the editor benchmark_scene,
// then quits: 0 = measured, 1 = measurement failed, 2 = bad arguments, 124 = deadline.
//   -GameBench=<1..120 s per run>  -GameBenchWarmup=<1..30>  -GameBenchRuns=<1..10>
//   -GameBenchReport=<file.json>   -GameBenchQuality=bas|moyen|haut|epique|cinematique
//   -GameBenchPath=<file.json with {"points":[{position,target},...]}>
//   -GameBenchStatUnit             -GameBenchTimeout=<real seconds>
//   Resolution and window: the engine's own -ResX= -ResY= -windowed / -fullscreen.
UCLASS()
class UNREALCLAUDETESTRUNTIME_API UGameBenchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
private:
	struct FState;
	void EndFrame();
	void Finish(uint8 Code, const FString& Message);
	TSharedPtr<FState> State;
	FDelegateHandle FrameHandle;
};
