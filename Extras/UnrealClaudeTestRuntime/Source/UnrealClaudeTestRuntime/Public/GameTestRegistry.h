// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Math/RandomStream.h"
class UWorld;

enum class EGameTestState : uint8 { Running, Passed, Failed };
struct FGameTestContext
{
	UWorld* World = nullptr;
	int32 Seed = 7031;
	double SimSpeed = 1;
	FRandomStream Random;
};
class IGameTestScenario
{
public:
	virtual ~IGameTestScenario() = default;
	// Called on the game thread only after a game world begins play. Deadline is
	// measured in real time. The game owns how SimSpeed affects its simulation.
	virtual EGameTestState Tick(FGameTestContext& Context, float DeltaSeconds, FString& Detail) = 0;
};
class UNREALCLAUDETESTRUNTIME_API FGameTestRegistry
{
public:
	using FFactory = TFunction<TUniquePtr<IGameTestScenario>()>;
	static bool Register(const FString& Name, FFactory Factory);
	static void Unregister(const FString& Name);
	static TUniquePtr<IGameTestScenario> Create(const FString& Name);
};
