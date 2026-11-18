// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
#pragma once
#include "MCP/MCPToolBase.h"
#ifndef UCPERF_NAMESPACE
#define UCPERF_NAMESPACE UCPerfEditor // also set by the Build.cs; kept here for shared-PCH builds
#endif
#include "Verification/UCInputCore.h"
#include "Editor.h"
#include "Misc/CoreDelegates.h"
#include "HAL/PlatformTime.h"

// Simulated input in the running PIE world. One script at a time; asynchronous
// (receipt + status, or wait:true through the bridge). Never touches the editor's
// own viewports: only the PIE game viewport receives the events.
class FMCPTool_SimulateInput : public FMCPToolBase
{
	UCPERF_NAMESPACE::FInputScript Script;
	TSharedPtr<FJsonObject> Result;
	FString Id, Error;
	double Deadline = 0;
	bool bRunning = false;
	FDelegateHandle Handle;

	void Frame()
	{
		if (!bRunning) return;
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		const double Now = FPlatformTime::Seconds();
		FString StepError;
		if (!World) Finish(TEXT("failed"), TEXT("La partie (PIE) s'est arrêtée pendant la simulation"));
		else if (Now > Deadline) Finish(TEXT("failed"), TEXT("Délai dépassé"));
		else if (Script.Tick(World, Now, StepError)) Finish(StepError.IsEmpty() ? TEXT("completed") : TEXT("failed"), StepError.IsEmpty() ? TEXT("Toutes les étapes envoyées") : StepError);
		if (Result) Result->SetNumberField(TEXT("steps_done"), Script.Done());
	}
	void Finish(const FString& State, const FString& Message)
	{
		Script.ReleaseAll(); bRunning = false;
		Result->SetStringField(TEXT("status"), State); Result->SetStringField(TEXT("message"), Message);
		Result->SetBoolField(TEXT("completed"), true); Result->SetBoolField(TEXT("passed"), State == TEXT("completed"));
		Result->SetArrayField(TEXT("log"), Script.Log);
	}
public:
	FMCPTool_SimulateInput() { Handle = FCoreDelegates::OnEndFrame.AddRaw(this, &FMCPTool_SimulateInput::Frame); }
	virtual ~FMCPTool_SimulateInput() { FCoreDelegates::OnEndFrame.Remove(Handle); if (bRunning) Script.ReleaseAll(); }
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("simulate_input");
		I.Description = TEXT("Send simulated player input to the running PIE game, through its game viewport like a real device: keys (tap/press/release/hold), mouse click at a viewport pixel or at a projected world point, wheel, mouse move, Enhanced Input action by name. Steps run in order (about 0.1 s apart); start returns request_id, poll status or use wait:true. Steps: {key,event,seconds} {click:{screen|world},button,seconds} {wheel,screen?} {move:{screen|delta}} {input_action,value,seconds} {wait}.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("start, status, cancel"), true},
			{TEXT("steps"), TEXT("array"), TEXT("start: ordered steps, see description"), false},
			{TEXT("request_id"), TEXT("string"), TEXT("status/cancel"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, RequestId; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("request_id"), RequestId);
		if (Op == TEXT("start"))
		{
			if (bRunning) return FMCPToolResult::Error(TEXT("Une simulation est déjà en cours (status / cancel)"));
			if (!GEditor || !GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Aucune partie en cours : play_session start d'abord"));
			const TArray<TSharedPtr<FJsonValue>>* Steps = nullptr; FString Why;
			if (!P->TryGetArrayField(TEXT("steps"), Steps)) return FMCPToolResult::Error(TEXT("steps manquant : liste d'étapes {key|click|wheel|move|input_action|wait}"));
			if (!Script.Start(*Steps, Why)) return FMCPToolResult::Error(Why);
			double Total = 10; for (const auto& S : *Steps) { double W = 0, Sec = 0; const TSharedPtr<FJsonObject>& O = S->AsObject(); O->TryGetNumberField(TEXT("wait"), W); O->TryGetNumberField(TEXT("seconds"), Sec); Total += W + Sec + 0.2; }
			Id = FGuid::NewGuid().ToString(EGuidFormats::Digits); Deadline = FPlatformTime::Seconds() + Total; bRunning = true;
			Result = MakeShared<FJsonObject>(); Result->SetStringField(TEXT("request_id"), Id); Result->SetStringField(TEXT("status"), TEXT("running"));
			Result->SetBoolField(TEXT("completed"), false); Result->SetNumberField(TEXT("steps_total"), Script.Total()); Result->SetNumberField(TEXT("steps_done"), 0);
			return FMCPToolResult::Success(TEXT("Simulation started; poll status or use wait:true"), Result);
		}
		if (Op == TEXT("status") || Op == TEXT("cancel"))
		{
			if (!Result || RequestId != Id) return FMCPToolResult::Error(TEXT("request_id inconnu (seule la dernière simulation est gardée)"));
			if (Op == TEXT("cancel") && bRunning) Finish(TEXT("cancelled"), TEXT("Simulation annulée ; touches et boutons relâchés"));
			return FMCPToolResult::Success(TEXT("Simulation status"), Result);
		}
		return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : start, status ou cancel"));
	}
};
