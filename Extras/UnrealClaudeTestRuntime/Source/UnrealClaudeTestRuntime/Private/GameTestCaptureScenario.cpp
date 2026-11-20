// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q11).
// Built-in GameTest scenario "UC.Capture": screenshots inside the packaged game.
//   -GameTest=UC.Capture -GameTestCapture=<file.json>
//   {"steps":[...optional UCInputCore.h steps played first...], "settle_seconds":0.5,
//    "views":[{"screen":true}, {"position":[x,y,z],"target":[x,y,z],"fov":60}],
//    "width":1280, "height":720, "output_dir":"<folder>"}
// A "screen" view is the player's own screen WITH the interface (Slate screenshot of the
// game viewport); a positioned view is a scene capture (no interface). Every PNG is
// checked: a uniform image (black, empty) fails the scenario.
#ifndef UCPERF_NAMESPACE
#define UCPERF_NAMESPACE UCPerfGame // also set by the Build.cs; kept here for shared-PCH builds
#endif
#include "UCInputCore.h"
#include "GameTestRegistry.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "DynamicRHI.h"
#include "RHIGlobals.h"
#include "Scalability.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace
{
class FCaptureScenario : public IGameTestScenario
{
	TSharedPtr<FJsonObject> Spec; UCPERF_NAMESPACE::FInputScript Script; FString Error, OutDir;
	TArray<TSharedPtr<FJsonValue>> Views, Files; int32 Current = 0, Warm = 0, Width = 1280, Height = 720;
	double Settle = 0.5, ReadyAt = -1; bool bStarted = false, bHasSteps = false;
	TStrongObjectPtr<UTextureRenderTarget2D> Target; TStrongObjectPtr<USceneCaptureComponent2D> Capture;
	static FString Json(const TSharedRef<FJsonObject>& O) { FString S; FJsonSerializer::Serialize(O, TJsonWriterFactory<>::Create(&S)); return S; }
	static bool Vec(const TSharedPtr<FJsonObject>& O, const TCHAR* F, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (!O->TryGetArrayField(F, A) || A->Num() != 3) return false;
		Out = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); return true;
	}
	// Spread of the mean luminance of 16 x 9 blocks: averaging blocks removes grain and dithering,
	// so an empty sky or a black frame stays near 0 while any real content does not.
	static double Spread(const TArray<FColor>& Px, int32 W, int32 H)
	{
		if (Px.IsEmpty() || W < 16 || H < 9) return 0; TArray<double> Blocks; Blocks.SetNumZeroed(16 * 9); TArray<int32> Counts; Counts.SetNumZeroed(16 * 9);
		for (int32 Y = 0; Y < H; ++Y) for (int32 X = 0; X < W; ++X)
		{ const FColor& C = Px[Y * W + X]; const int32 B = (Y * 9 / H) * 16 + (X * 16 / W); Blocks[B] += 0.2126 * C.R + 0.7152 * C.G + 0.0722 * C.B; ++Counts[B]; }
		double Sum = 0, Sq = 0; for (int32 I = 0; I < Blocks.Num(); ++I) { const double M = Blocks[I] / FMath::Max(1, Counts[I]); Sum += M; Sq += M * M; }
		const double Mean = Sum / Blocks.Num(); return FMath::Sqrt(FMath::Max(0.0, Sq / Blocks.Num() - Mean * Mean));
	}
	bool Save(TArray<FColor>& Px, int32 W, int32 H, const FString& Kind, FString& Detail)
	{
		for (FColor& C : Px) C.A = 255;
		IImageWrapperModule& Images = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TSharedPtr<IImageWrapper> Png = Images.CreateImageWrapper(EImageFormat::PNG);
		// Lot 17: a view may carry a "name" (file <name>.png), used to match reference images.
		FString Name; const TSharedPtr<FJsonObject> View = Views[Current]->AsObject();
		if (!View || !View->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty() || Name.Contains(TEXT("/")) || Name.Contains(TEXT("\\")) || Name.Contains(TEXT(".."))) Name = FString::Printf(TEXT("view_%02d"), Current);
		const FString File = OutDir / (Name + TEXT(".png"));
		IFileManager::Get().MakeDirectory(*OutDir, true);
		if (!Png || !Png->SetRaw(Px.GetData(), Px.Num() * sizeof(FColor), W, H, ERGBFormat::BGRA, 8) || !FFileHelper::SaveArrayToFile(Png->GetCompressed(100), *File))
		{ Detail = TEXT("UC.Capture : écriture du PNG impossible : ") + File; return false; }
		auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("file"), File); O->SetStringField(TEXT("kind"), Kind); O->SetStringField(TEXT("name"), Name);
		O->SetNumberField(TEXT("width"), W); O->SetNumberField(TEXT("height"), H);
		const double S = Spread(Px, W, H); O->SetNumberField(TEXT("luminance_spread"), FMath::RoundToDouble(S * 100) / 100); O->SetBoolField(TEXT("uniform"), S < 3.0);
		Files.Add(MakeShared<FJsonValueObject>(O)); return true;
	}
public:
	virtual EGameTestState Tick(FGameTestContext& C, float, FString& Detail) override
	{
		const double Now = FPlatformTime::Seconds();
		if (!bStarted)
		{
			bStarted = true; FString File, Text; const TArray<TSharedPtr<FJsonValue>>* V = nullptr;
			if (!FParse::Value(FCommandLine::Get(), TEXT("GameTestCapture="), File) || !FFileHelper::LoadFileToString(Text, *File) ||
				!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Spec) || !Spec || !Spec->TryGetArrayField(TEXT("views"), V) || V->IsEmpty())
			{ Detail = TEXT("UC.Capture : -GameTestCapture=<fichier JSON {\"views\":[...]}> illisible ou sans vues"); return EGameTestState::Failed; }
			Views = *V; double N = 0;
			if (Spec->TryGetNumberField(TEXT("width"), N)) Width = FMath::Clamp(static_cast<int32>(N), 64, 4096);
			if (Spec->TryGetNumberField(TEXT("height"), N)) Height = FMath::Clamp(static_cast<int32>(N), 64, 4096);
			Spec->TryGetNumberField(TEXT("settle_seconds"), Settle);
			if (!Spec->TryGetStringField(TEXT("output_dir"), OutDir) || OutDir.IsEmpty())
				OutDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/GameCaptures") / FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
			const TArray<TSharedPtr<FJsonValue>>* Steps = nullptr;
			if (Spec->TryGetArrayField(TEXT("steps"), Steps) && Steps->Num()) { bHasSteps = true; if (!Script.Start(*Steps, Error)) { Detail = Error; return EGameTestState::Failed; } }
		}
		if (ReadyAt < 0)
		{
			if (bHasSteps)
			{
				if (!Script.Tick(C.World, Now, Error)) return EGameTestState::Running;
				if (!Error.IsEmpty()) { Script.ReleaseAll(); Detail = Error; return EGameTestState::Failed; }
			}
			ReadyAt = Now;
		}
		if (Now - ReadyAt < Settle) return EGameTestState::Running; // let the game react and stream
		if (Current < Views.Num())
		{
			const TSharedPtr<FJsonObject> View = Views[Current]->AsObject(); bool bScreen = false;
			if (View) View->TryGetBoolField(TEXT("screen"), bScreen);
			if (bScreen)
			{
				// The player's screen with its interface: the game viewport widget (3D view + UMG).
				UGameViewportClient* Client = GEngine ? GEngine->GameViewport : nullptr;
				TSharedPtr<SWidget> Widget = Client ? StaticCastSharedPtr<SWidget>(Client->GetGameViewportWidget()) : nullptr;
				if (!Widget.IsValid() || !FSlateApplication::IsInitialized()) { Detail = TEXT("UC.Capture : pas de fenêtre de jeu (lancer avec -WithRendering)"); return EGameTestState::Failed; }
				if (++Warm < 3) return EGameTestState::Running;
				TArray<FColor> Px; FIntVector Size;
				if (!FSlateApplication::Get().TakeScreenshot(Widget.ToSharedRef(), Px, Size) || Px.IsEmpty()) { Detail = TEXT("UC.Capture : capture de l'écran du joueur impossible"); return EGameTestState::Failed; }
				if (!Save(Px, Size.X, Size.Y, TEXT("screen_with_ui"), Detail)) return EGameTestState::Failed;
			}
			else
			{
				FVector Pos, Look; if (!View || !Vec(View, TEXT("position"), Pos) || !Vec(View, TEXT("target"), Look)) { Detail = FString::Printf(TEXT("UC.Capture : vue %d : {screen:true} ou {position:[x,y,z], target:[x,y,z]}"), Current); return EGameTestState::Failed; }
				if (!Capture)
				{
					Target.Reset(NewObject<UTextureRenderTarget2D>(GetTransientPackage())); Target->InitCustomFormat(Width, Height, PF_B8G8R8A8, false); Target->UpdateResourceImmediate(true);
					Capture.Reset(NewObject<USceneCaptureComponent2D>(GetTransientPackage())); Capture->bCaptureEveryFrame = false; Capture->bCaptureOnMovement = false;
					Capture->bAlwaysPersistRenderingState = true; Capture->TextureTarget = Target.Get(); Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
					Capture->RegisterComponentWithWorld(C.World);
				}
				double Fov = 60; View->TryGetNumberField(TEXT("fov"), Fov); Capture->FOVAngle = Fov;
				Capture->SetWorldLocationAndRotation(Pos, (Look - Pos).Rotation()); Capture->CaptureScene();
				if (++Warm < 8) return EGameTestState::Running; // a few frames for streaming and exposure
				TArray<FColor> Px; FTextureRenderTargetResource* Res = Target->GameThread_GetRenderTargetResource();
				if (!Res || !Res->ReadPixels(Px)) { Detail = TEXT("UC.Capture : lecture GPU impossible"); return EGameTestState::Failed; }
				if (!Save(Px, Width, Height, TEXT("scene"), Detail)) return EGameTestState::Failed;
			}
			++Current; Warm = 0; return EGameTestState::Running;
		}
		if (Capture) Capture->DestroyComponent();
		auto Out = MakeShared<FJsonObject>(); Out->SetStringField(TEXT("output_dir"), OutDir); Out->SetArrayField(TEXT("images"), Files);
		if (bHasSteps) Out->SetArrayField(TEXT("log"), Script.Log);
		int32 Uniform = 0; for (const auto& F : Files) if (F->AsObject()->GetBoolField(TEXT("uniform"))) ++Uniform;
		Out->SetNumberField(TEXT("uniform_images"), Uniform);
		// Lot 17: optional expected result, as in UC.Input ({"expect":{"tag":"X","count":N}}).
		bool bExpectOk = true; const TSharedPtr<FJsonObject>* Expect = nullptr;
		if (Spec->TryGetObjectField(TEXT("expect"), Expect))
		{
			FString Tag; double Expected = -1; (*Expect)->TryGetStringField(TEXT("tag"), Tag); (*Expect)->TryGetNumberField(TEXT("count"), Expected);
			int32 Found = 0; TArray<TSharedPtr<FJsonValue>> Actors;
			for (TActorIterator<AActor> It(C.World); It; ++It)
				if (!Tag.IsEmpty() && It->Tags.Contains(FName(*Tag)))
				{
					++Found; const FVector L = It->GetActorLocation();
					Actors.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("%s (%.0f, %.0f, %.0f)"), *It->GetName(), L.X, L.Y, L.Z)));
				}
			auto E = MakeShared<FJsonObject>(); E->SetStringField(TEXT("tag"), Tag); E->SetNumberField(TEXT("expected"), Expected); E->SetNumberField(TEXT("found"), Found);
			E->SetArrayField(TEXT("actors"), Actors); bExpectOk = Expected < 0 || Found == static_cast<int32>(Expected); E->SetBoolField(TEXT("passed"), bExpectOk);
			Out->SetObjectField(TEXT("expect"), E);
		}
		// Lot 18: what the images depend on, so a reference made on another machine (GPU,
		// driver, quality, window) is recognised instead of being reported as "different".
		{
			auto M = MakeShared<FJsonObject>();
			M->SetStringField(TEXT("adapter"), GRHIAdapterName);
			M->SetStringField(TEXT("driver"), GRHIAdapterUserDriverVersion);
			M->SetStringField(TEXT("rhi"), GDynamicRHI ? FString(GDynamicRHI->GetName()) : FString());
			const Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
			M->SetStringField(TEXT("scalability"), FString::Printf(TEXT("res%.0f view%d aa%d shadow%d gi%d refl%d post%d tex%d fx%d foliage%d shading%d"),
				Q.ResolutionQuality, Q.ViewDistanceQuality, Q.AntiAliasingQuality, Q.ShadowQuality, Q.GlobalIlluminationQuality,
				Q.ReflectionQuality, Q.PostProcessQuality, Q.TextureQuality, Q.EffectsQuality, Q.FoliageQuality, Q.ShadingQuality));
			FIntPoint ViewSize(0, 0);
			if (UGameViewportClient* VC = C.World->GetGameViewport()) if (VC->Viewport) ViewSize = VC->Viewport->GetSizeXY();
			M->SetStringField(TEXT("window"), FString::Printf(TEXT("%dx%d"), ViewSize.X, ViewSize.Y));
			Out->SetObjectField(TEXT("machine"), M);
		}
		Detail = Json(Out);
		return Uniform == 0 && bExpectOk ? EGameTestState::Passed : EGameTestState::Failed;
	}
};
}

void RegisterCaptureGameTest()
{
#if !UE_BUILD_SHIPPING
	FGameTestRegistry::Register(TEXT("UC.Capture"), [] { return MakeUnique<FCaptureScenario>(); });
#endif
}
void UnregisterCaptureGameTest()
{
#if !UE_BUILD_SHIPPING
	FGameTestRegistry::Unregister(TEXT("UC.Capture"));
#endif
}
