// Copyright Natali Caggiano. MIT license; fork additions.
#include "GameTestSubsystem.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/DefaultValueHelper.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

bool UGameTestSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	FString Requested; return FParse::Value(FCommandLine::Get(), TEXT("GameTest="), Requested);
#endif
}
void UGameTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection); StartTime = FPlatformTime::Seconds();
	FParse::Value(FCommandLine::Get(), TEXT("GameTest="), Name);
	if (Name.IsEmpty() || Name.Len() > 128) InitialError = TEXT("GameTest requires a scenario name of 1..128 characters");
	for (TCHAR C : Name) if (!FChar::IsAlnum(C) && C != TEXT('.') && C != TEXT('_')) InitialError = TEXT("Invalid GameTest scenario name");
	FString Text;
	if (FParse::Value(FCommandLine::Get(), TEXT("Seed="), Text) && !FDefaultValueHelper::ParseInt(Text, Context.Seed)) InitialError = TEXT("Seed must be a signed 32-bit integer");
	if (FParse::Value(FCommandLine::Get(), TEXT("SimSpeed="), Text) && (!FDefaultValueHelper::ParseDouble(Text, Context.SimSpeed) || !FMath::IsFinite(Context.SimSpeed) || Context.SimSpeed < .01 || Context.SimSpeed > 16)) InitialError = TEXT("SimSpeed must be finite and between 0.01 and 16");
	if (FParse::Value(FCommandLine::Get(), TEXT("GameTestTimeout="), Text) && (!FDefaultValueHelper::ParseDouble(Text, Timeout) || !FMath::IsFinite(Timeout) || Timeout < 1 || Timeout > 3600)) InitialError = TEXT("GameTestTimeout must be between 1 and 3600 real seconds");
	Context.Random.Initialize(Context.Seed);
	if (!FParse::Value(FCommandLine::Get(), TEXT("GameTestReport="), ReportFile)) ReportFile = FPaths::ProjectSavedDir() / TEXT("GameTests") / (FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".json"));
	ReportFile = FPaths::ConvertRelativePathToFull(ReportFile);
	if (IFileManager::Get().FileExists(*ReportFile)) InitialError = TEXT("GameTestReport already exists; fresh output is required");
	Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UGameTestSubsystem::Tick));
}
void UGameTestSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Handle); Scenario.Reset(); Super::Deinitialize();
}
bool UGameTestSubsystem::Tick(float DeltaSeconds)
{
	if (bFinished) return false;
	if (!InitialError.IsEmpty()) { Finish(false, 2, InitialError); return false; }
	if (FPlatformTime::Seconds() - StartTime > Timeout) { Finish(false, 124, TEXT("Scenario exceeded real-time deadline, including world startup")); return false; }
	UWorld* World = GetWorld(); if (!World || !World->HasBegunPlay() || !World->IsGameWorld()) return true;
	Context.World = World;
	if (!bStarted)
	{
		bStarted = true; Scenario = FGameTestRegistry::Create(Name);
		if (!Scenario) { Finish(false, 2, TEXT("Scenario is not registered by the game")); return false; }
	}
	++Frames; FString Detail; const auto State = Scenario->Tick(Context, DeltaSeconds, Detail);
	if (State != EGameTestState::Running) { Finish(State == EGameTestState::Passed, State == EGameTestState::Passed ? 0 : 1, Detail); return false; }
	return true;
}
void UGameTestSubsystem::Finish(bool bPassed, uint8 Code, const FString& Message)
{
	bFinished = true; auto O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("schema_version"), 1);
	O->SetStringField(TEXT("scenario"), Name); O->SetBoolField(TEXT("passed"), bPassed); O->SetNumberField(TEXT("exit_code"), Code);
	O->SetStringField(TEXT("detail"), Message.Left(8192)); O->SetNumberField(TEXT("seed"), Context.Seed); O->SetNumberField(TEXT("sim_speed_requested"), Context.SimSpeed);
	O->SetNumberField(TEXT("duration_seconds"), FPlatformTime::Seconds() - StartTime); O->SetNumberField(TEXT("ticks"), Frames);
	O->SetStringField(TEXT("simulation_contract"), TEXT("The game scenario consumes SimSpeed and the seeded random stream; global determinism or speedup is not assumed"));
	FString Json; FJsonSerializer::Serialize(O, TJsonWriterFactory<>::Create(&Json));
	const FString Temp = ReportFile + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	const bool Written = !IFileManager::Get().FileExists(*ReportFile) && IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportFile), true) &&
		FFileHelper::SaveStringToFile(Json, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && IFileManager::Get().Move(*ReportFile, *Temp, false);
	if (!Written) { IFileManager::Get().Delete(*Temp); Code = 2; bPassed = false; }
	UE_LOG(LogTemp, Display, TEXT("[test] %s : %s"), *Name, bPassed ? TEXT("true") : TEXT("false"));
	UE_LOG(LogTemp, Display, TEXT("GameTest report: %s; exit=%u; %s"), *ReportFile, Code, *Message.Left(8192));
	// Observed in UE 5.7.4 on Windows: a non-forced RequestExitWithStatus ignores
	// ReturnCode and the process returns 0. Only the forced path passes the code to
	// TerminateProcess (the engine's own Automation Quit relies on the same path).
	// Success keeps the normal shutdown; a failure code is forced after the report
	// was moved into place, and the forced path flushes the log first.
	FPlatformMisc::RequestExitWithStatus(Code != 0, Code, TEXT("UnrealClaude GameTest"));
}
