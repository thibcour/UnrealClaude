// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "IAutomationControllerManager.h"
#include "VerificationActivity.h"

class FJsonObject;

class FAutomationRunService
{
public:
	explicit FAutomationRunService(TSharedRef<FVerificationActivity> InActivity);
	~FAutomationRunService();
	TSharedPtr<FJsonObject> Start(const FString& Prefix, const TArray<FString>& Expected, double TimeoutSeconds, FString& OutError);
	TSharedPtr<FJsonObject> Status(const FString& Id, FString& OutError) const;
	TSharedPtr<FJsonObject> Cancel(const FString& Id, FString& OutError);
private:
	bool OwnsSelection() const;
	bool Tick(float DeltaTime);
	void TestsRefreshed();
	void TestsComplete();
	void CollectResults();
	void Finish(const FString& Status, const FString& Message, bool bStopOwnedTests);
	TSharedPtr<FJsonObject> Snapshot() const;
	TSharedRef<FVerificationActivity> Activity;
	IAutomationControllerManagerPtr Controller;
	TArray<FString> PreviousEnabled, Selected, Expected;
	int32 PreviousPasses = 1;
	FString Id, Prefix, Phase;
	double Started = 0, Deadline = 0;
	bool bCatalogReady = false, bCompletedSignal = false;
	bool bChangedSelection = false;
	TSharedPtr<FJsonObject> Current;
	TMap<FString,TSharedPtr<FJsonObject>> History;
	TArray<FString> HistoryOrder;
	FDelegateHandle RefreshedHandle, CompleteHandle;
	FTSTicker::FDelegateHandle TickerHandle;
};
