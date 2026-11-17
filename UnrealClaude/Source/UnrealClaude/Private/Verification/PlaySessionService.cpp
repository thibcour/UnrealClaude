// Copyright Natali Caggiano. MIT license; fork additions.
#include "PlaySessionService.h"
#include "Editor.h"
#include "LevelEditorSubsystem.h"
#include "Dom/JsonValue.h"

FPlaySessionService::FPlaySessionService(TSharedRef<FVerificationActivity> InActivity) : Activity(InActivity)
{
	WorldTickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(this, &FPlaySessionService::WorldTicked);
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FPlaySessionService::Tick));
}

FPlaySessionService::~FPlaySessionService()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	FWorldDelegates::OnWorldPostActorTick.Remove(WorldTickHandle);
	Activity->bPIELifecycleBusy = false;
}

bool FPlaySessionService::WaitSatisfied(double SecondsElapsed, int64 FramesElapsed, double Seconds, int32 Frames)
{
	return SecondsElapsed >= Seconds && FramesElapsed >= Frames;
}

bool FPlaySessionService::IsLifecycleBusy() const
{
	for (const auto& Pair : Requests)
		if (Pair.Value.Status == TEXT("running") && Pair.Value.Operation != TEXT("wait")) return true;
	return false;
}

void FPlaySessionService::TrimHistory()
{
	const double Now = FPlatformTime::Seconds();
	for (auto It = Requests.CreateIterator(); It; ++It)
		if (It.Value().Status != TEXT("running") && Now - It.Value().Started > 600) It.RemoveCurrent();
	while (Requests.Num() >= 32)
	{
		FString Oldest;
		double Time = TNumericLimits<double>::Max();
		for (const auto& Pair : Requests)
			if (Pair.Value.Status != TEXT("running") && Pair.Value.Started < Time)
			{ Oldest = Pair.Key; Time = Pair.Value.Started; }
		if (Oldest.IsEmpty()) break;
		Requests.Remove(Oldest);
	}
}

TSharedPtr<FJsonObject> FPlaySessionService::Request(const FString& Operation, double Seconds, int32 Frames,
	bool bSimulationTime, double TimeoutSeconds, FString& OutError)
{
	if (!IsInGameThread() || !GEditor)
	{ OutError = TEXT("PIE requests require the editor game thread"); return nullptr; }
	if (Activity->bAutomationBusy || Activity->bRenderMeasurementBusy)
	{ OutError = TEXT("Automation owns the editor; finish or cancel its run before controlling PIE"); return nullptr; }
	if (Operation != TEXT("start") && Operation != TEXT("stop") && Operation != TEXT("wait"))
	{ OutError = TEXT("operation must be start, stop, wait or status"); return nullptr; }
	if (!FMath::IsFinite(Seconds) || Seconds < 0 || Seconds > 3600 || Frames < 0 || Frames > 1000000 ||
		!FMath::IsFinite(TimeoutSeconds) || TimeoutSeconds < 1 || TimeoutSeconds > 3600)
	{ OutError = TEXT("Invalid seconds, frames or timeout range"); return nullptr; }
	if (Operation == TEXT("wait") && (Seconds <= 0 && Frames <= 0))
	{ OutError = TEXT("wait requires positive seconds or frames"); return nullptr; }
	if (IsLifecycleBusy())
	{ OutError = TEXT("A PIE start/stop is pending; poll its request_id before submitting another operation"); return nullptr; }
	if (Operation == TEXT("wait") && !GEditor->PlayWorld)
	{ OutError = TEXT("No active PIE world to wait for"); return nullptr; }
	if (ObservedWorld.Get() != GEditor->PlayWorld)
	{ ObservedWorld = GEditor->PlayWorld; SimulationFrames = 0; }
	ULevelEditorSubsystem* Editor = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (!Editor) { OutError = TEXT("LevelEditorSubsystem unavailable"); return nullptr; }
	TrimHistory();
	if (Requests.Num() >= 32) { OutError = TEXT("Too many active PIE requests"); return nullptr; }
	FRequest Request;
	Request.Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
	Request.Operation = Operation;
	Request.Started = FPlatformTime::Seconds();
	Request.Deadline = Request.Started + TimeoutSeconds;
	Request.Seconds = Seconds;
	Request.Frames = Frames;
	Request.bSimulationTime = bSimulationTime;
	Request.World = GEditor->PlayWorld;
	Request.FirstFrame = SimulationFrames;
	if (GEditor->PlayWorld) Request.SimulationStart = GEditor->PlayWorld->GetTimeSeconds();
	if ((Operation == TEXT("start") && GEditor->PlayWorld) || (Operation == TEXT("stop") && !GEditor->PlayWorld))
	{ Request.Status = TEXT("completed"); Request.Finished = Request.Started; Request.Message = TEXT("Already in requested PIE state"); }
	const FString Id = Request.Id;
	Requests.Add(Id, Request);
	Activity->bPIELifecycleBusy = IsLifecycleBusy();
	if (Request.Status == TEXT("running") && Operation == TEXT("start"))
	{ Editor->EditorRequestBeginPlay(); }
	else if (Request.Status == TEXT("running") && Operation == TEXT("stop")) Editor->EditorRequestEndPlay();
	return ToJson(Requests[Id]);
}

void FPlaySessionService::WorldTicked(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (!GEditor || World != GEditor->PlayWorld || TickType != LEVELTICK_All || DeltaSeconds <= 0) return;
	if (ObservedWorld.Get() != World) { ObservedWorld = World; SimulationFrames = 0; }
	++SimulationFrames;
}

bool FPlaySessionService::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	UWorld* World = nullptr;
	if (GEditor) World = GEditor->PlayWorld;
	if (ObservedWorld.Get() != World) { ObservedWorld = World; SimulationFrames = 0; }
	for (auto& Pair : Requests)
	{
		FRequest& Request = Pair.Value;
		if (Request.Status != TEXT("running")) continue;
		if (Now >= Request.Deadline)
		{ Request.Status = TEXT("timed_out"); Request.Finished = Now; Request.Message = TEXT("PIE operation deadline exceeded; inspect current PIE state before retrying"); continue; }
		if (Request.Operation == TEXT("start") && World)
		{ Request.Status = TEXT("completed"); Request.Message = TEXT("PIE world is active"); }
		else if (Request.Operation == TEXT("stop") && !World)
		{ Request.Status = TEXT("completed"); Request.Message = TEXT("PIE world has stopped"); }
		else if (Request.Operation == TEXT("wait"))
		{
			if (!World || Request.World.Get() != World)
			{ Request.Status = TEXT("failed"); Request.Finished = Now; Request.Message = TEXT("PIE world ended or changed during wait"); continue; }
			const double SimElapsed = World->GetTimeSeconds() - Request.SimulationStart;
			if ((Request.bSimulationTime && SimElapsed < 0) || SimulationFrames < Request.FirstFrame)
			{ Request.Status = TEXT("failed"); Request.Finished = Now; Request.Message = TEXT("Simulation clock or frame counter reset"); continue; }
			const double Elapsed = Request.bSimulationTime ? SimElapsed : Now - Request.Started;
			if (WaitSatisfied(Elapsed, SimulationFrames - Request.FirstFrame, Request.Seconds, Request.Frames))
			{ Request.Status = TEXT("completed"); Request.Message = TEXT("Requested time and simulation ticks elapsed"); }
		}
		if (Request.Status != TEXT("running")) Request.Finished = Now;
	}
	Activity->bPIELifecycleBusy = IsLifecycleBusy();
	return true;
}

TSharedPtr<FJsonObject> FPlaySessionService::ToJson(const FRequest& Request) const
{
	TSharedPtr<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("request_id"), Request.Id);
	Json->SetStringField(TEXT("operation"), Request.Operation);
	Json->SetStringField(TEXT("status"), Request.Status);
	Json->SetStringField(TEXT("message"), Request.Message);
	const bool bComplete = Request.Status != TEXT("running");
	Json->SetBoolField(TEXT("completed"), bComplete);
	if (bComplete) Json->SetBoolField(TEXT("passed"), Request.Status == TEXT("completed"));
	else Json->SetField(TEXT("passed"), MakeShared<FJsonValueNull>());
	Json->SetNumberField(TEXT("real_seconds"), (Request.Finished > 0 ? Request.Finished : FPlatformTime::Seconds()) - Request.Started);
	Json->SetStringField(TEXT("time_mode"), Request.bSimulationTime ? TEXT("simulation") : TEXT("real"));
	Json->SetStringField(TEXT("frame_definition"), TEXT("PIE simulation world ticks with positive delta; not presented GPU frames"));
	return Json;
}

TSharedPtr<FJsonObject> FPlaySessionService::Status(const FString& RequestId, FString& OutError) const
{
	if (!RequestId.IsEmpty())
	{
		const FRequest* Request = Requests.Find(RequestId);
		if (!Request) { OutError = TEXT("Unknown or expired request_id"); return nullptr; }
		return ToJson(*Request);
	}
	TSharedPtr<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("playing"), GEditor && GEditor->PlayWorld);
	Json->SetBoolField(TEXT("lifecycle_busy"), IsLifecycleBusy());
	Json->SetNumberField(TEXT("simulation_frames"), SimulationFrames);
	TArray<TSharedPtr<FJsonValue>> History;
	for (const auto& Pair : Requests) History.Add(MakeShared<FJsonValueObject>(ToJson(Pair.Value)));
	Json->SetArrayField(TEXT("requests"), History);
	return Json;
}
