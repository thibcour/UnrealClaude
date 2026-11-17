// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/CaptureBoardService.h"
#include "Verification/TextExportCommon.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UnrealClient.h"
#include "TextureResource.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/EngineVersion.h"
#include "HAL/PlatformTime.h"
#include "RHI.h"

namespace
{
bool Vector(const TSharedRef<FJsonObject>& O, const TCHAR* Key, FVector& Out)
{
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
	if (!O->TryGetArrayField(Key, A) || A->Num() != 3) return false;
	double X, Y, Z;
	if (!(*A)[0]->TryGetNumber(X) || !(*A)[1]->TryGetNumber(Y) || !(*A)[2]->TryGetNumber(Z)) return false;
	Out = FVector(X,Y,Z); return !Out.ContainsNaN() && Out.GetAbsMax() <= 100000000;
}
}
FCaptureBoardService::FCaptureBoardService(TSharedRef<FVerificationActivity> In) : Activity(In)
{
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FCaptureBoardService::Tick));
}
FCaptureBoardService::~FCaptureBoardService()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Ticker); if (bRunning) Activity->bRenderMeasurementBusy = false; Cleanup();
}
bool FCaptureBoardService::Validate(const TSharedRef<FJsonObject>& P, FString& Error)
{
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
	if (!P->TryGetArrayField(TEXT("views"), A) || A->IsEmpty() || A->Num() > 16) { Error = TEXT("views requires 1..16 camera objects"); return false; }
	for (const auto& V : *A)
	{
		const TSharedPtr<FJsonObject>* O = nullptr; FVector Position, TargetPosition; double Fov = 60;
		if (!V || !V->TryGetObject(O) || !Vector((*O).ToSharedRef(), TEXT("position"), Position) || !Vector((*O).ToSharedRef(), TEXT("target"), TargetPosition) || Position.Equals(TargetPosition)) { Error = TEXT("Each view requires finite, different position and target vectors [x,y,z]"); return false; }
		if ((*O)->HasField(TEXT("fov")) && (!(*O)->TryGetNumberField(TEXT("fov"), Fov) || !FMath::IsFinite(Fov) || Fov < 5 || Fov > 150)) { Error = TEXT("fov must be between 5 and 150 degrees"); return false; }
	}
	for (const auto& B : {TPair<const TCHAR*, int32>(TEXT("width"), 4096), {TEXT("height"), 4096}, {TEXT("warmup_frames"), 240}})
	{
		double N;
		if (P->HasField(B.Key) && (!P->TryGetNumberField(B.Key, N) || !FMath::IsFinite(N) || N < (B.Value == 240 ? 1 : 64) || N > B.Value || N != static_cast<int32>(N))) { Error = TEXT("Invalid integer resolution (64..4096) or warmup_frames (1..240)"); return false; }
	}
	return true;
}
TSharedPtr<FJsonObject> FCaptureBoardService::Start(const TSharedRef<FJsonObject>& P, FString& Error)
{
	if (bRunning || Activity->bAutomationBusy || Activity->bPIELifecycleBusy || Activity->bRenderMeasurementBusy) { Error = TEXT("Another verification/render operation owns the editor"); return nullptr; }
	if (!GEditor || !GDynamicRHI || GUsingNullRHI) { Error = TEXT("An editor world and a real RHI are required"); return nullptr; }
	if (!Validate(P, Error)) return nullptr;
	UWorld* W = nullptr; if (GEditor->PlayWorld) W = GEditor->PlayWorld; else W = GEditor->GetEditorWorldContext().World();
	if (!W) { Error = TEXT("No editor/PIE world"); return nullptr; }
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr; P->TryGetArrayField(TEXT("views"), A); Views = *A;
	double N; Width = P->TryGetNumberField(TEXT("width"), N) ? static_cast<int32>(N) : 1920;
	Height = P->TryGetNumberField(TEXT("height"), N) ? static_cast<int32>(N) : 1080;
	Warmup = P->TryGetNumberField(TEXT("warmup_frames"), N) ? static_cast<int32>(N) : 8;
	World = W; Current = Warmed = 0; Images.Reset(); RequestId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	RunDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Captures") / RequestId);
	Target.Reset(NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient));
	Target->InitCustomFormat(Width, Height, PF_B8G8R8A8, false); Target->UpdateResourceImmediate(true);
	Capture.Reset(NewObject<USceneCaptureComponent2D>(GetTransientPackage(), NAME_None, RF_Transient));
	Capture->bCaptureEveryFrame = false; Capture->bCaptureOnMovement = false; Capture->bAlwaysPersistRenderingState = true; Capture->bUseRayTracingIfEnabled = false;
	Capture->TextureTarget = Target.Get(); Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->ShowFlags.SetMotionBlur(false); Capture->RegisterComponentWithWorld(W);
	Result = MakeShared<FJsonObject>(); Result->SetStringField(TEXT("request_id"), RequestId); Result->SetStringField(TEXT("status"), TEXT("running")); Result->SetBoolField(TEXT("completed"), false); Result->SetField(TEXT("passed"), MakeShared<FJsonValueNull>());
	Result->SetStringField(TEXT("engine"), FEngineVersion::Current().ToString()); Result->SetStringField(TEXT("world"), W->GetPathName());
	Result->SetNumberField(TEXT("width"), Width); Result->SetNumberField(TEXT("height"), Height); Result->SetNumberField(TEXT("warmup_frames"), Warmup);
	Result->SetArrayField(TEXT("views"), Views); Result->SetStringField(TEXT("directory"), RunDir);
	Result->SetStringField(TEXT("render_contract"), TEXT("Transient SceneCapture2D, final LDR color PNG, existing scene/scalability settings, motion blur/ray tracing disabled for this capture. No UI; not a path-traced Movie Render Queue output. Editor/player cameras are never changed."));
	Activity->bRenderMeasurementBusy = bRunning = true; Deadline = FPlatformTime::Seconds() + 180; return Result;
}
bool FCaptureBoardService::Tick(float Delta)
{
	if (!bRunning) return true;
	if (!World.IsValid() || !Capture || !Capture->IsRegistered()) { Finish(TEXT("failed"), TEXT("Capture world/component was lost")); return true; }
	if (FPlatformTime::Seconds() > Deadline) { Finish(TEXT("timed_out"), TEXT("Board exceeded 180 real seconds")); return true; }
	auto View = Views[Current]->AsObject(); FVector Position, TargetPosition; Vector(View.ToSharedRef(), TEXT("position"), Position); Vector(View.ToSharedRef(), TEXT("target"), TargetPosition);
	double Fov = 60; View->TryGetNumberField(TEXT("fov"), Fov);
	Capture->SetWorldLocationAndRotation(Position, (TargetPosition - Position).Rotation()); Capture->FOVAngle = Fov;
	Capture->CaptureScene(); if (++Warmed < Warmup) return true;
	TArray<FColor> Pixels; auto* Resource = Target->GameThread_GetRenderTargetResource();
	if (!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num() != Width * Height) { Finish(TEXT("failed"), TEXT("GPU readback failed or returned a wrong image size")); return true; }
	for (FColor& Pixel : Pixels) Pixel.A = 255;
	auto& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper")); auto Wrapper = Module.CreateImageWrapper(EImageFormat::PNG);
	if (!Wrapper || !Wrapper->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(FColor), Width, Height, ERGBFormat::BGRA, 8)) { Finish(TEXT("failed"), TEXT("PNG encoding failed")); return true; }
	const auto Bytes = Wrapper->GetCompressed(100); const FString File = RunDir / FString::Printf(TEXT("view_%02d.png"), Current);
	IFileManager::Get().MakeDirectory(*RunDir, true);
	if (Bytes.IsEmpty() || !FFileHelper::SaveArrayToFile(Bytes, *File)) { Finish(TEXT("failed"), TEXT("Could not save PNG")); return true; }
	auto Image = MakeShared<FJsonObject>(); Image->SetStringField(TEXT("file"), File); Image->SetNumberField(TEXT("width"), Width); Image->SetNumberField(TEXT("height"), Height);
	Images.Add(MakeShared<FJsonValueObject>(Image)); ++Current; Warmed = 0;
	if (Current == Views.Num()) Finish(TEXT("completed"), TEXT("All board views saved")); return true;
}
void FCaptureBoardService::Cleanup()
{
	if (Capture) { Capture->TextureTarget = nullptr; Capture->DestroyComponent(); Capture.Reset(); }
	Target.Reset(); World.Reset();
}
void FCaptureBoardService::Finish(const FString& State, const FString& Message)
{
	bRunning = false; Activity->bRenderMeasurementBusy = false; Cleanup();
	Result->SetStringField(TEXT("status"), State); Result->SetBoolField(TEXT("completed"), true); Result->SetBoolField(TEXT("passed"), State == TEXT("completed")); Result->SetStringField(TEXT("message"), Message); Result->SetArrayField(TEXT("images"), Images);
	FString Error; if (!UnrealClaudeText::Write(RunDir / TEXT("manifest.json"), Result.ToSharedRef(), Error)) { Result->SetStringField(TEXT("status"), TEXT("failed")); Result->SetBoolField(TEXT("passed"), false); Result->SetStringField(TEXT("message"), Error); }
}
TSharedPtr<FJsonObject> FCaptureBoardService::Status(const FString& Id, FString& Error) const
{
	if (Id != RequestId || !Result) { Error = TEXT("Unknown capture request_id (only latest job retained)"); return nullptr; } return Result;
}
TSharedPtr<FJsonObject> FCaptureBoardService::Cancel(const FString& Id, FString& Error)
{
	auto O = Status(Id, Error); if (O && bRunning) Finish(TEXT("cancelled"), TEXT("Capture cancelled")); return O;
}
