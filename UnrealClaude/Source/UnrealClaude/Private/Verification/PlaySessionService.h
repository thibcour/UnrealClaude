// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "VerificationActivity.h"

class FPlaySessionService
{
public:
	explicit FPlaySessionService(TSharedRef<FVerificationActivity> InActivity);
	~FPlaySessionService();
	TSharedPtr<FJsonObject> Request(const FString& Operation, double Seconds, int32 Frames,
		bool bSimulationTime, double TimeoutSeconds, FString& OutError);
	TSharedPtr<FJsonObject> Status(const FString& RequestId, FString& OutError) const;
	static bool WaitSatisfied(double SecondsElapsed, int64 FramesElapsed, double Seconds, int32 Frames);
private:
	struct FRequest
	{
		FString Id, Operation, Status = TEXT("running"), Message;
		double Started = 0, Finished = 0, Deadline = 0, Seconds = 0, SimulationStart = 0;
		int64 FirstFrame = 0;
		int32 Frames = 0;
		bool bSimulationTime = false;
		TWeakObjectPtr<UWorld> World;
	};
	bool Tick(float DeltaTime);
	void WorldTicked(UWorld* World, ELevelTick TickType, float DeltaSeconds);
	TSharedPtr<FJsonObject> ToJson(const FRequest& Request) const;
	bool IsLifecycleBusy() const;
	void TrimHistory();
	TMap<FString,FRequest> Requests;
	TSharedRef<FVerificationActivity> Activity;
	TWeakObjectPtr<UWorld> ObservedWorld;
	int64 SimulationFrames = 0;
	FDelegateHandle WorldTickHandle;
	FTSTicker::FDelegateHandle TickerHandle;
};
