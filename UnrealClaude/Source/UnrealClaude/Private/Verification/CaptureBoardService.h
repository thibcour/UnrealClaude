// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "UObject/StrongObjectPtr.h"
#include "VerificationActivity.h"
class UWorld;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

class FCaptureBoardService
{
public:
	explicit FCaptureBoardService(TSharedRef<FVerificationActivity> In);
	~FCaptureBoardService();
	TSharedPtr<FJsonObject> Start(const TSharedRef<FJsonObject>& Params, FString& Error);
	TSharedPtr<FJsonObject> Status(const FString& Id, FString& Error) const;
	TSharedPtr<FJsonObject> Cancel(const FString& Id, FString& Error);
	static bool Validate(const TSharedRef<FJsonObject>& Params, FString& Error);
private:
	bool Tick(float Delta);
	void Finish(const FString& State, const FString& Message);
	void Cleanup();
	TSharedRef<FVerificationActivity> Activity;
	FTSTicker::FDelegateHandle Ticker;
	TWeakObjectPtr<UWorld> World;
	TStrongObjectPtr<USceneCaptureComponent2D> Capture;
	TStrongObjectPtr<UTextureRenderTarget2D> Target;
	TArray<TSharedPtr<FJsonValue>> Views, Images;
	TSharedPtr<FJsonObject> Result;
	FString RunDir, RequestId;
	int32 Width = 1920, Height = 1080, Warmup = 8, Current = 0, Warmed = 0;
	double Deadline = 0;
	bool bRunning = false;
};
