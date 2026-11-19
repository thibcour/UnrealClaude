// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
// Built-in GameTest scenario "UC.Input": plays simulated input steps in the packaged
// game (same engine path as the editor tool simulate_input), then checks the actors.
//   -GameTest=UC.Input -GameTestInput=<file.json>
//   {"steps":[...UCInputCore.h steps...], "settle_seconds":0.5,
//    "expect":{"tag":"UCInputPlaced","count":2}}
// The scenario detail is a JSON text: steps log, then every actor carrying the tag
// (name, location, scale). Passed when the count matches (or no expectation is set).
#ifndef UCPERF_NAMESPACE
#define UCPERF_NAMESPACE UCPerfGame // also set by the Build.cs; kept here for shared-PCH builds
#endif
#include "UCInputCore.h"
#include "GameTestRegistry.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "Serialization/JsonSerializer.h"

namespace
{
class FInputScenario : public IGameTestScenario
{
	UCPERF_NAMESPACE::FInputScript Script; TSharedPtr<FJsonObject> Spec; FString Error;
	double Settle = 0.5, DoneAt = -1; bool bStarted = false;
	static FString Json(const TSharedRef<FJsonObject>& O) { FString S; FJsonSerializer::Serialize(O, TJsonWriterFactory<>::Create(&S)); return S; }
public:
	virtual EGameTestState Tick(FGameTestContext& C, float, FString& Detail) override
	{
		const double Now = FPlatformTime::Seconds();
		if (!bStarted)
		{
			bStarted = true; FString File, Text; const TArray<TSharedPtr<FJsonValue>>* Steps = nullptr;
			if (!FParse::Value(FCommandLine::Get(), TEXT("GameTestInput="), File) || !FFileHelper::LoadFileToString(Text, *File) ||
				!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Spec) || !Spec || !Spec->TryGetArrayField(TEXT("steps"), Steps))
			{ Detail = TEXT("UC.Input : -GameTestInput=<fichier JSON {\"steps\":[...]}> illisible"); return EGameTestState::Failed; }
			Spec->TryGetNumberField(TEXT("settle_seconds"), Settle);
			if (!Script.Start(*Steps, Error)) { Detail = Error; return EGameTestState::Failed; }
		}
		if (DoneAt < 0)
		{
			if (!Script.Tick(C.World, Now, Error)) return EGameTestState::Running;
			if (!Error.IsEmpty()) { Script.ReleaseAll(); Detail = Error; return EGameTestState::Failed; }
			DoneAt = Now;
		}
		if (Now - DoneAt < Settle) return EGameTestState::Running; // let the game react
		FString Tag = TEXT("UCInputPlaced"); double Expected = -1; const TSharedPtr<FJsonObject>* Expect = nullptr;
		if (Spec->TryGetObjectField(TEXT("expect"), Expect)) { (*Expect)->TryGetStringField(TEXT("tag"), Tag); (*Expect)->TryGetNumberField(TEXT("count"), Expected); }
		TArray<TSharedPtr<FJsonValue>> Actors;
		for (TActorIterator<AActor> It(C.World); It; ++It)
			if (It->Tags.Contains(FName(*Tag)))
			{
				auto A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("name"), It->GetName());
				A->SetField(TEXT("location"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(It->GetActorLocation().X), MakeShared<FJsonValueNumber>(It->GetActorLocation().Y), MakeShared<FJsonValueNumber>(It->GetActorLocation().Z) }));
				A->SetNumberField(TEXT("scale"), It->GetActorScale3D().X); Actors.Add(MakeShared<FJsonValueObject>(A));
			}
		auto Out = MakeShared<FJsonObject>(); Out->SetArrayField(TEXT("log"), Script.Log); Out->SetStringField(TEXT("tag"), Tag);
		Out->SetNumberField(TEXT("count"), Actors.Num()); Out->SetNumberField(TEXT("expected"), Expected); Out->SetArrayField(TEXT("actors"), Actors);
		Detail = Json(Out);
		return Expected < 0 || Actors.Num() == static_cast<int32>(Expected) ? EGameTestState::Passed : EGameTestState::Failed;
	}
};
}

void RegisterCaptureGameTest(); // GameTestCaptureScenario.cpp (lot 16, Q11)
void UnregisterCaptureGameTest();
void RegisterBuiltInGameTests()
{
#if !UE_BUILD_SHIPPING
	FGameTestRegistry::Register(TEXT("UC.Input"), [] { return MakeUnique<FInputScenario>(); });
#endif
	RegisterCaptureGameTest();
}
void UnregisterBuiltInGameTests()
{
#if !UE_BUILD_SHIPPING
	FGameTestRegistry::Unregister(TEXT("UC.Input"));
#endif
	UnregisterCaptureGameTest();
}
