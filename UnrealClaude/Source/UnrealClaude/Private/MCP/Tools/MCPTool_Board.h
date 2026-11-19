// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q6).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Editor.h"
#include "PreviewScene.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "EngineUtils.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

// Contact sheet: one PNG grid of N models (static / skeletal mesh assets, or level actors),
// each framed from its bounds, with the same lighting and its name written under it.
// Assets are shot in an isolated preview scene (one light setup for all); level actors
// are shot alone (show-only list) in the level, with the level's lighting.
class FMCPTool_Board : public FMCPToolBase
{
	struct FItem { FString Name; UObject* Asset = nullptr; AActor* Actor = nullptr; };

	static bool AngleRotation(const FString& Angle, FRotator& Out)
	{
		if (Angle == TEXT("trois_quarts")) Out = FRotator(-25, -135, 0);
		else if (Angle == TEXT("face")) Out = FRotator(-5, 180, 0);
		else if (Angle == TEXT("cote")) Out = FRotator(-5, -90, 0);
		else if (Angle == TEXT("dos")) Out = FRotator(-5, 0, 0);
		else if (Angle == TEXT("dessus")) Out = FRotator(-89, -90, 0);
		else return false;
		return true;
	}
	// Camera on a sphere around the bounds, far enough for the whole object at this FOV.
	static FTransform Frame(const FBoxSphereBounds& B, const FRotator& Look, float Fov)
	{
		const double Radius = FMath::Max(B.SphereRadius, 1.0);
		const double Distance = Radius / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5)) * 1.9; // margin: the bounding sphere is larger than what perspective shows
		return FTransform(Look, B.Origin - Look.Vector() * Distance);
	}

public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("board");
		I.Description = TEXT("Contact sheet: one PNG grid of models with the same lighting and the name under each. operation contact_sheet: assets (static/skeletal mesh object paths, shot in an isolated preview scene) and/or actors (level actor names or labels, shot alone in the level), angles (trois_quarts default, face, cote, dos, dessus: one column each), tile (pixels, 128-1024, default 256), columns, output (PNG path in the project).");
		I.Parameters = {
			{TEXT("operation"), TEXT("string"), TEXT("contact_sheet"), true},
			{TEXT("assets"), TEXT("array"), TEXT("static or skeletal mesh object paths"), false},
			{TEXT("actors"), TEXT("array"), TEXT("level actor names or labels"), false},
			{TEXT("angles"), TEXT("array"), TEXT("trois_quarts, face, cote, dos, dessus"), false},
			{TEXT("tile"), TEXT("number"), TEXT("tile size in pixels (128-1024, default 256)"), false},
			{TEXT("columns"), TEXT("number"), TEXT("grid columns when one angle (default: square grid)"), false},
			{TEXT("output"), TEXT("string"), TEXT("PNG file in the project (default Saved/UnrealClaude/Boards/board-<id>.png)"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}

	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op; P->TryGetStringField(TEXT("operation"), Op);
		if (Op != TEXT("contact_sheet")) return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : contact_sheet"));
		UWorld* World = nullptr;
		if (auto E = ValidateEditorContext(World)) return E.GetValue();
		if (GEditor && GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Une partie est en cours : l'arrêter avant la planche"));

		// Items, checked before any rendering.
		TArray<FItem> Items; TArray<FString> Problems;
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (P->TryGetArrayField(TEXT("assets"), Arr))
			for (const auto& V : *Arr)
			{
				const FString Path = V->AsString(); UObject* O = LoadObject<UObject>(nullptr, *Path);
				if (Cast<UStaticMesh>(O) || Cast<USkeletalMesh>(O)) Items.Add({ O->GetName(), O, nullptr });
				else Problems.Add(Path + (O ? TEXT(" (ni maillage statique ni squelettique)") : TEXT(" (introuvable)")));
			}
		if (P->TryGetArrayField(TEXT("actors"), Arr))
			for (const auto& V : *Arr)
			{
				AActor* A = FindActorByNameOrLabel(World, V->AsString());
				if (A) Items.Add({ A->GetActorLabel(), nullptr, A }); else Problems.Add(V->AsString() + TEXT(" (acteur introuvable)"));
			}
		if (Problems.Num()) return FMCPToolResult::Error(TEXT("Éléments refusés, rien n'a été capturé : ") + FString::Join(Problems, TEXT(" ; ")));
		if (Items.IsEmpty() || Items.Num() > 100) return FMCPToolResult::Error(TEXT("assets et/ou actors : de 1 à 100 éléments"));

		TArray<FString> Angles; TArray<FRotator> Looks;
		if (P->TryGetArrayField(TEXT("angles"), Arr)) for (const auto& V : *Arr) Angles.Add(V->AsString());
		if (Angles.IsEmpty()) Angles.Add(TEXT("trois_quarts"));
		for (const FString& A : Angles) { FRotator R; if (!AngleRotation(A, R)) return FMCPToolResult::Error(TEXT("angle « ") + A + TEXT(" » inconnu : trois_quarts, face, cote, dos, dessus")); Looks.Add(R); }
		double Num = 256; P->TryGetNumberField(TEXT("tile"), Num); const int32 Tile = FMath::Clamp(static_cast<int32>(Num), 128, 1024);
		int32 Columns = Angles.Num() > 1 ? Angles.Num() : FMath::CeilToInt(FMath::Sqrt(static_cast<float>(Items.Num())));
		if (Angles.Num() == 1 && P->TryGetNumberField(TEXT("columns"), Num)) Columns = FMath::Clamp(static_cast<int32>(Num), 1, 20);
		const int32 Cells = Items.Num() * Angles.Num(); const int32 Rows = FMath::DivideAndRoundUp(Cells, Columns);
		const int32 Width = Columns * Tile, Height = Rows * Tile;
		if (static_cast<int64>(Width) * Height > 64ll * 1024 * 1024) return FMCPToolResult::Error(TEXT("Planche trop grande (plus de 64 mégapixels) : réduire tile ou le nombre d'éléments"));
		FString Out; P->TryGetStringField(TEXT("output"), Out);
		const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
		Out = Out.IsEmpty() ? FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Boards") / (TEXT("board-") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".png"))
			: (FPaths::IsRelative(Out) ? FPaths::Combine(Root, Out) : Out);
		Out = FPaths::ConvertRelativePathToFull(Out); FPaths::NormalizeFilename(Out);
		if (!Out.StartsWith(Root) || Out.Contains(TEXT("..")) || !Out.EndsWith(TEXT(".png"))) return FMCPToolResult::Error(TEXT("output : fichier .png dans le dossier du projet"));

		// One render target for every tile, one preview scene for every asset (same light).
		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient);
		RT->InitCustomFormat(Tile, Tile, PF_B8G8R8A8, false); RT->ClearColor = FLinearColor(0.18f, 0.18f, 0.2f); RT->UpdateResourceImmediate(true);
		FPreviewScene Preview(FPreviewScene::ConstructionValues().SetLightRotation(FRotator(-40, -60, 0)).SetLightBrightness(4.f).SetSkyBrightness(1.f));
		// Fill lights from the other sides: faces turned away from the key light stay readable.
		for (const FRotator& R : { FRotator(-20, 120, 0), FRotator(30, -150, 0) })
		{
			UDirectionalLightComponent* Fill = NewObject<UDirectionalLightComponent>(GetTransientPackage(), NAME_None, RF_Transient);
			Fill->SetIntensity(R.Pitch < 0 ? 1.6f : 0.8f); Fill->CastShadows = false; Fill->SetAtmosphereSunLight(false);
			Preview.AddComponent(Fill, FTransform(R));
		}
		auto MakeCapture = [&](UWorld* InWorld)
		{
			USceneCaptureComponent2D* C = NewObject<USceneCaptureComponent2D>(GetTransientPackage(), NAME_None, RF_Transient);
			C->bCaptureEveryFrame = false; C->bCaptureOnMovement = false; C->bAlwaysPersistRenderingState = true; C->bUseRayTracingIfEnabled = false;
			C->TextureTarget = RT; C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR; C->FOVAngle = 40.f;
			C->ShowFlags.SetMotionBlur(false);
			// Same exposure for every tile: auto exposure would brighten dark models and darken light ones.
			C->PostProcessSettings.bOverride_AutoExposureMinBrightness = true; C->PostProcessSettings.AutoExposureMinBrightness = 1.f;
			C->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true; C->PostProcessSettings.AutoExposureMaxBrightness = 1.f;
			C->PostProcessSettings.bOverride_AutoExposureBias = true; C->PostProcessSettings.AutoExposureBias = 0.f;
			C->RegisterComponentWithWorld(InWorld); return C;
		};
		USceneCaptureComponent2D* PreviewCapture = MakeCapture(Preview.GetWorld());
		USceneCaptureComponent2D* LevelCapture = nullptr;

		TArray<FColor> Sheet; Sheet.Init(FColor(46, 46, 51), Width * Height);
		TArray<TSharedPtr<FJsonValue>> Rows_; int32 Cell = 0; FString Error;
		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		for (const FItem& Item : Items)
		{
			UPrimitiveComponent* Shown = nullptr; USceneCaptureComponent2D* Cap = PreviewCapture; FBoxSphereBounds Bounds;
			if (Item.Asset)
			{
				if (UStaticMesh* SM = Cast<UStaticMesh>(Item.Asset)) { auto* C = NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient); C->SetStaticMesh(SM); Shown = C; }
				else { auto* C = NewObject<USkeletalMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient); C->SetSkeletalMeshAsset(Cast<USkeletalMesh>(Item.Asset)); Shown = C; }
				Preview.AddComponent(Shown, FTransform::Identity); Shown->UpdateBounds(); Bounds = Shown->Bounds;
			}
			else
			{
				if (!LevelCapture) { LevelCapture = MakeCapture(World); LevelCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList; }
				Cap = LevelCapture; Cap->ShowOnlyActors.Reset(); Cap->ShowOnlyActors.Add(Item.Actor);
				FVector O, E; Item.Actor->GetActorBounds(true, O, E); Bounds = FBoxSphereBounds(O, E, E.Size());
			}
			for (int32 A = 0; A < Looks.Num(); ++A, ++Cell)
			{
				const FTransform View = Frame(Bounds, Looks[A], Cap->FOVAngle);
				Cap->SetWorldLocationAndRotation(View.GetLocation(), View.GetRotation());
				for (int32 Warm = 0; Warm < 4; ++Warm) Cap->CaptureScene();
				// Name strip under the model, drawn into the tile before reading it back.
				if (Font)
				{
					UCanvas* Canvas = nullptr; FVector2D Size; FDrawToRenderTargetContext Ctx;
					UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, RT, Canvas, Size, Ctx);
					if (Canvas)
					{
						Canvas->K2_DrawBox(FVector2D(0, Size.Y - 28), FVector2D(Size.X, 28), 28.f, FLinearColor(0.f, 0.f, 0.f, 0.75f));
						const FString Label = Looks.Num() > 1 ? Item.Name + TEXT(" · ") + Angles[A] : Item.Name;
						Canvas->K2_DrawText(Font, Label, FVector2D(8, Size.Y - 24), FVector2D(1, 1), FLinearColor::White, 0.f, FLinearColor::Black, FVector2D::ZeroVector, false, false, true, FLinearColor::Black);
					}
					UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Ctx);
				}
				TArray<FColor> Pixels; auto* Res = RT->GameThread_GetRenderTargetResource();
				if (!Res || !Res->ReadPixels(Pixels) || Pixels.Num() != Tile * Tile) { Error = TEXT("Lecture GPU de la case impossible"); break; }
				const int32 X0 = (Cell % Columns) * Tile, Y0 = (Cell / Columns) * Tile;
				for (int32 Y = 0; Y < Tile; ++Y) FMemory::Memcpy(&Sheet[(Y0 + Y) * Width + X0], &Pixels[Y * Tile], Tile * sizeof(FColor));
				auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("name"), Item.Name); Row->SetStringField(TEXT("angle"), Angles[A]);
				Row->SetStringField(TEXT("source"), Item.Asset ? Item.Asset->GetPathName() : Item.Actor->GetPathName());
				Row->SetNumberField(TEXT("x"), X0); Row->SetNumberField(TEXT("y"), Y0);
				Row->SetStringField(TEXT("size_cm"), FString::Printf(TEXT("%.0f x %.0f x %.0f"), Bounds.BoxExtent.X * 2, Bounds.BoxExtent.Y * 2, Bounds.BoxExtent.Z * 2));
				if (Bounds.SphereRadius < 1.0) Row->SetStringField(TEXT("note"), TEXT("aucune géométrie visible (lumière, volume...) : case vide"));
				Rows_.Add(MakeShared<FJsonValueObject>(Row));
			}
			if (Shown) Preview.RemoveComponent(Shown);
			if (!Error.IsEmpty()) break;
		}
		if (LevelCapture) LevelCapture->DestroyComponent();
		PreviewCapture->DestroyComponent();
		if (!Error.IsEmpty()) return FMCPToolResult::Error(Error);

		for (FColor& C : Sheet) C.A = 255;
		auto& Images = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TSharedPtr<IImageWrapper> Png = Images.CreateImageWrapper(EImageFormat::PNG);
		if (!Png || !Png->SetRaw(Sheet.GetData(), Sheet.Num() * sizeof(FColor), Width, Height, ERGBFormat::BGRA, 8)) return FMCPToolResult::Error(TEXT("Encodage PNG impossible"));
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Out), true);
		if (!FFileHelper::SaveArrayToFile(Png->GetCompressed(100), *Out)) return FMCPToolResult::Error(TEXT("Écriture du PNG impossible : ") + Out);
		auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("file"), Out); Data->SetNumberField(TEXT("width"), Width); Data->SetNumberField(TEXT("height"), Height);
		Data->SetNumberField(TEXT("columns"), Columns); Data->SetNumberField(TEXT("rows"), Rows); Data->SetNumberField(TEXT("tile"), Tile);
		Data->SetArrayField(TEXT("tiles"), Rows_);
		Data->SetStringField(TEXT("lighting"), TEXT("assets: isolated preview scene, key directional light + two fill lights + sky light, fixed exposure; actors: level lighting, actor shown alone, fixed exposure"));
		return FMCPToolResult::Success(FString::Printf(TEXT("Planche de %d case(s) : %s"), Cell, *Out), Data);
	}
};
