// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q5).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Editor.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "LandscapeLayerInfoObject.h"
#include "LandscapeEdit.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ScopedTransaction.h"
#include "EngineUtils.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "MCP/MCPParamValidator.h"
#include "Verification/InstanceInventory.h"

// Terrain and vegetation (Epic's MCP server has no landscape tool; PCG covers advanced
// scattering rules). operation landscape: Landscape from a 16-bit height map (.r16/.raw or
// PNG), size in metres, height range, paint layers from masks. operation scatter: instances
// (one HISM) on the landscape from a point list or a density mask, seeded.
class FMCPTool_Terrain : public FMCPToolBase
{
	// Grayscale image as values 0..1 (r16/raw 16-bit little endian, r8 8-bit, or PNG).
	static bool LoadGray(const FString& File, TArray<float>& Out, int32& W, int32& H, FString& Error)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *File)) { Error = TEXT("Fichier illisible : ") + File; return false; }
		const FString Ext = FPaths::GetExtension(File).ToLower();
		if (Ext == TEXT("r16") || Ext == TEXT("raw") || Ext == TEXT("r8"))
		{
			const int32 Bpp = Ext == TEXT("r8") ? 1 : 2; const int32 N = Bytes.Num() / Bpp; W = H = FMath::RoundToInt(FMath::Sqrt(static_cast<float>(N)));
			if (W * H * Bpp != Bytes.Num() || W < 2) { Error = File + TEXT(" : RAW carré attendu (largeur = hauteur)"); return false; }
			Out.SetNumUninitialized(N);
			for (int32 I = 0; I < N; ++I) Out[I] = Bpp == 1 ? Bytes[I] / 255.f : (Bytes[2 * I] | (Bytes[2 * I + 1] << 8)) / 65535.f;
			return true;
		}
		IImageWrapperModule& Images = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TSharedPtr<IImageWrapper> Img = Images.CreateImageWrapper(EImageFormat::PNG);
		if (!Img || !Img->SetCompressed(Bytes.GetData(), Bytes.Num())) { Error = File + TEXT(" : PNG illisible (ou utiliser .r16 / .r8)"); return false; }
		W = Img->GetWidth(); H = Img->GetHeight(); TArray<uint8> Raw; Out.SetNumUninitialized(W * H);
		if (Img->GetBitDepth() == 16 && Img->GetRaw(ERGBFormat::Gray, 16, Raw)) { for (int32 I = 0; I < W * H; ++I) Out[I] = (Raw[2 * I] | (Raw[2 * I + 1] << 8)) / 65535.f; return true; }
		if (Img->GetRaw(ERGBFormat::Gray, 8, Raw)) { for (int32 I = 0; I < W * H; ++I) Out[I] = Raw[I] / 255.f; return true; }
		Error = File + TEXT(" : PNG en niveaux de gris attendu"); return false;
	}
	static float Sample(const TArray<float>& Img, int32 W, int32 H, float U, float V)
	{
		const float X = FMath::Clamp(U, 0.f, 1.f) * (W - 1), Y = FMath::Clamp(V, 0.f, 1.f) * (H - 1);
		const int32 X0 = FMath::FloorToInt(X), Y0 = FMath::FloorToInt(Y), X1 = FMath::Min(X0 + 1, W - 1), Y1 = FMath::Min(Y0 + 1, H - 1);
		const float A = FMath::Lerp(Img[Y0 * W + X0], Img[Y0 * W + X1], X - X0), B = FMath::Lerp(Img[Y1 * W + X0], Img[Y1 * W + X1], X - X0);
		return FMath::Lerp(A, B, Y - Y0);
	}
	static ALandscape* FindLandscape(UWorld* World, const FString& Name)
	{
		for (TActorIterator<ALandscape> It(World); It; ++It) if (Name.IsEmpty() || It->GetActorLabel() == Name || It->GetName() == Name) return *It;
		return nullptr;
	}
	static bool ProjectFile(FString& File)
	{
		File = FPaths::ConvertRelativePathToFull(FPaths::IsRelative(File) ? FPaths::Combine(FPaths::ProjectDir(), File) : File); return FPaths::FileExists(File);
	}

	FMCPToolResult MakeLandscape(UWorld* World, const TSharedRef<FJsonObject>& P)
	{
		FString File, Label = TEXT("Terrain"), Error; P->TryGetStringField(TEXT("heightmap"), File); P->TryGetStringField(TEXT("name"), Label);
		if (File.IsEmpty() || !ProjectFile(File)) return FMCPToolResult::Error(TEXT("heightmap introuvable : ") + File);
		double SizeM = 2000, HeightM = 200, Comps = 8; P->TryGetNumberField(TEXT("size_m"), SizeM); P->TryGetNumberField(TEXT("height_m"), HeightM); P->TryGetNumberField(TEXT("components"), Comps);
		if (SizeM < 10 || SizeM > 20000 || HeightM <= 0 || HeightM > 5000) return FMCPToolResult::Error(TEXT("size_m 10..20000, height_m 0..5000"));
		// Lot 22: a material that was asked for must exist (it was silently dropped before).
		FString MaterialPath; UMaterialInterface* Material = nullptr;
		if (P->TryGetStringField(TEXT("material"), MaterialPath) && !MaterialPath.IsEmpty())
		{
			FString PathError;
			if (!FMCPParamValidator::ValidateReadableAssetPath(MaterialPath, PathError)) return FMCPToolResult::Error(TEXT("material : ") + PathError);
			Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath);
			if (!Material) return FMCPToolResult::Error(TEXT("material introuvable : ") + MaterialPath + TEXT(" (rien n'a été créé)"));
		}
		TArray<float> Height; int32 W = 0, H = 0; if (!LoadGray(File, Height, W, H, Error)) return FMCPToolResult::Error(Error);
		// Valid landscape: components x (2 sections x 63 quads) + 1 vertices per side.
		const int32 C = FMath::Clamp(static_cast<int32>(Comps), 1, 32), Quads = 63, Sections = 2, Size = C * Quads * Sections + 1;
		TArray<uint16> Data; Data.SetNumUninitialized(Size * Size);
		for (int32 Y = 0; Y < Size; ++Y) for (int32 X = 0; X < Size; ++X)
			Data[Y * Size + X] = static_cast<uint16>(FMath::Clamp(Sample(Height, W, H, X / float(Size - 1), Y / float(Size - 1)), 0.f, 1.f) * 65535.f);
		// Paint layers from masks (resampled to the landscape size).
		TArray<FLandscapeImportLayerInfo> Layers; TArray<TSharedPtr<FJsonValue>> LayerRows;
		const TArray<TSharedPtr<FJsonValue>>* LayerSpec = nullptr;
		if (P->TryGetArrayField(TEXT("layers"), LayerSpec))
			for (const auto& V : *LayerSpec)
			{
				const TSharedPtr<FJsonObject> L = V->AsObject(); FString LName, Mask;
				if (!L || !L->TryGetStringField(TEXT("name"), LName) || !L->TryGetStringField(TEXT("mask"), Mask) || !ProjectFile(Mask)) return FMCPToolResult::Error(TEXT("layers : [{name, mask}] avec un masque existant"));
				TArray<float> M; int32 MW = 0, MH = 0; if (!LoadGray(Mask, M, MW, MH, Error)) return FMCPToolResult::Error(Error);
				const FString PackageName = TEXT("/Game/Landscape/Layers/LI_") + LName;
				UPackage* Pkg = CreatePackage(*PackageName);
				ULandscapeLayerInfoObject* Info = NewObject<ULandscapeLayerInfoObject>(Pkg, *(TEXT("LI_") + LName), RF_Public | RF_Standalone | RF_Transactional);
				Info->SetLayerName(FName(*LName), false); FAssetRegistryModule::AssetCreated(Info); Info->MarkPackageDirty();
				FLandscapeImportLayerInfo Import = FLandscapeImportLayerInfo(FName(*LName)); Import.LayerInfo = Info; Import.LayerData.SetNumUninitialized(Size * Size);
				double Sum = 0;
				for (int32 Y = 0; Y < Size; ++Y) for (int32 X = 0; X < Size; ++X)
				{ const uint8 Wt = static_cast<uint8>(FMath::Clamp(Sample(M, MW, MH, X / float(Size - 1), Y / float(Size - 1)), 0.f, 1.f) * 255.f); Import.LayerData[Y * Size + X] = Wt; Sum += Wt; }
				Layers.Add(Import);
				auto Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("name"), LName); Row->SetStringField(TEXT("layer_info"), Info->GetPathName());
				Row->SetNumberField(TEXT("mean_weight_requested"), FMath::RoundToDouble(Sum / (Size * Size) / 255.0 * 1000) / 1000); LayerRows.Add(MakeShared<FJsonValueObject>(Row));
			}
		const double XY = SizeM * 100.0 / (Size - 1), Z = HeightM * 100.0 / 512.0; // 16-bit range = 512 m at ScaleZ 100
		FScopedTransaction Tx(FText::FromString(TEXT("AI landscape")));
		World->GetCurrentLevel()->Modify();
		ALandscape* Land = World->SpawnActor<ALandscape>(FVector(-(Size - 1) * XY / 2.0, -(Size - 1) * XY / 2.0, 0), FRotator::ZeroRotator);
		if (!Land) return FMCPToolResult::Error(TEXT("Création du Landscape impossible"));
		Land->SetActorRelativeScale3D(FVector(XY, XY, Z));
		if (Material) Land->LandscapeMaterial = Material;
		TMap<FGuid, TArray<uint16>> HeightPerLayer; HeightPerLayer.Add(FGuid(), MoveTemp(Data));
		TMap<FGuid, TArray<FLandscapeImportLayerInfo>> LayersPerLayer; LayersPerLayer.Add(FGuid(), Layers);
		Land->Import(FGuid::NewGuid(), 0, 0, Size - 1, Size - 1, Sections, Quads, HeightPerLayer, *File, LayersPerLayer, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());
		Land->SetActorLabel(Label);
		ULandscapeInfo* LInfo = Land->GetLandscapeInfo();
		if (LInfo)
		{
			LInfo->UpdateLayerInfoMap(Land);
			for (const FLandscapeImportLayerInfo& L : Layers) Land->AddTargetLayer(L.LayerName, FLandscapeTargetLayerSettings(L.LayerInfo));
			// Imported weights sit in the edit layer until merged: merge now, so the read-back below is real.
			Land->ForceLayersFullUpdate();
		}
		MarkWorldDirty(World);
		// Read back: heights at a few points, and the painted weight of each layer.
		auto Data_ = MakeShared<FJsonObject>(); Data_->SetStringField(TEXT("landscape"), Land->GetActorLabel()); Data_->SetNumberField(TEXT("vertices_per_side"), Size);
		Data_->SetNumberField(TEXT("components"), C * C); Data_->SetNumberField(TEXT("size_m"), (Size - 1) * XY / 100.0); Data_->SetNumberField(TEXT("source_resolution"), W);
		TArray<TSharedPtr<FJsonValue>> Probes;
		for (const FVector2D& Q : { FVector2D(0, 0), FVector2D(0.25, 0.25), FVector2D(-0.25, 0.25) })
		{
			const FVector At(Q.X * SizeM * 100, Q.Y * SizeM * 100, 0); const TOptional<float> Hgt = Land->GetHeightAtLocation(At);
			auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("at_cm"), FString::Printf(TEXT("%.0f,%.0f"), At.X, At.Y)); if (Hgt) O->SetNumberField(TEXT("height_cm"), FMath::RoundToDouble(*Hgt)); Probes.Add(MakeShared<FJsonValueObject>(O));
		}
		Data_->SetArrayField(TEXT("height_probes"), Probes);
		if (LInfo)
			for (int32 I = 0; I < LayerRows.Num(); ++I)
			{
				TArray<uint8> Read; Read.SetNumZeroed(Size * Size); int32 X1 = 0, Y1 = 0, X2 = Size - 1, Y2 = Size - 1;
				FLandscapeEditDataInterface Edit(LInfo); Edit.GetWeightData(Layers[I].LayerInfo, X1, Y1, X2, Y2, Read.GetData(), 0);
				double Sum = 0; for (uint8 B : Read) Sum += B;
				LayerRows[I]->AsObject()->SetNumberField(TEXT("mean_weight_read_back"), FMath::RoundToDouble(Sum / Read.Num() / 255.0 * 1000) / 1000);
			}
		Data_->SetArrayField(TEXT("layers"), LayerRows);
		return FMCPToolResult::Success(FString::Printf(TEXT("Landscape « %s » : %.0f m, %d composants, %d couche(s)"), *Land->GetActorLabel(), (Size - 1) * XY / 100.0, C * C, Layers.Num()), Data_);
	}

	FMCPToolResult Scatter(UWorld* World, const TSharedRef<FJsonObject>& P)
	{
		FString MeshPath, LandName, Label = TEXT("Vegetation"), Mask, Error; P->TryGetStringField(TEXT("mesh"), MeshPath); P->TryGetStringField(TEXT("landscape"), LandName); P->TryGetStringField(TEXT("name"), Label);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath); if (!Mesh) return FMCPToolResult::Error(TEXT("mesh introuvable : ") + MeshPath);
		ALandscape* Land = FindLandscape(World, LandName); if (!Land) return FMCPToolResult::Error(TEXT("Aucun Landscape (landscape : label) dans le niveau"));
		double Seed = 1, ScaleMin = 1, ScaleMax = 1, CountD = 0; P->TryGetNumberField(TEXT("seed"), Seed); P->TryGetNumberField(TEXT("count"), CountD);
		const TArray<TSharedPtr<FJsonValue>>* Range = nullptr; if (P->TryGetArrayField(TEXT("scale_range"), Range) && Range->Num() == 2) { ScaleMin = (*Range)[0]->AsNumber(); ScaleMax = (*Range)[1]->AsNumber(); }
		FRandomStream Rand(static_cast<int32>(Seed));
		const FBox Bounds = Land->GetComponentsBoundingBox(true);
		// Lot 22: optional fixed yaw (degrees) for every instance, or a third value per point [x, y, yaw].
		double FixedYaw = 0; const bool bFixedYaw = P->TryGetNumberField(TEXT("yaw"), FixedYaw);
		bool bRequireExact = false; P->TryGetBoolField(TEXT("require_exact"), bRequireExact);
		TArray<FVector2D> Points; TArray<TOptional<double>> PointYaw; int32 Target = 0; const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (P->TryGetArrayField(TEXT("points"), List))
		{
			for (const auto& V : *List)
			{
				const auto& A = V->AsArray(); if (A.Num() < 2) continue;
				Points.Add(FVector2D(A[0]->AsNumber(), A[1]->AsNumber()));
				PointYaw.Add(A.Num() >= 3 ? TOptional<double>(A[2]->AsNumber()) : TOptional<double>());
			}
			Target = Points.Num();
		}
		else if (P->TryGetStringField(TEXT("mask"), Mask))
		{
			if (!ProjectFile(Mask)) return FMCPToolResult::Error(TEXT("mask introuvable : ") + Mask);
			TArray<float> M; int32 MW = 0, MH = 0; if (!LoadGray(Mask, M, MW, MH, Error)) return FMCPToolResult::Error(Error);
			const int32 Count = FMath::Clamp(static_cast<int32>(CountD), 1, 200000); int32 Tries = 0; Target = Count;
			// Rejection sampling: a point is kept with the probability given by the mask.
			while (Points.Num() < Count && Tries++ < Count * 50)
			{
				const float U = Rand.FRand(), V = Rand.FRand();
				if (Rand.FRand() <= Sample(M, MW, MH, U, V)) { Points.Add(FVector2D(FMath::Lerp(Bounds.Min.X, Bounds.Max.X, U), FMath::Lerp(Bounds.Min.Y, Bounds.Max.Y, V))); PointYaw.Add(TOptional<double>()); }
			}
		}
		else return FMCPToolResult::Error(TEXT("points [[x,y],...] ou mask (+ count) requis"));
		if (Points.IsEmpty()) return FMCPToolResult::Error(TEXT("Aucun point (masque vide ?)"));
		// Transforms first (same random draws as before lot 22), so require_exact can refuse before any change.
		TArray<FTransform> Transforms; Transforms.Reserve(Points.Num()); int32 Missed = 0; bool bPerPoint = false;
		for (int32 I = 0; I < Points.Num(); ++I)
		{
			const FVector2D& Pt = Points[I];
			const TOptional<float> Z = Land->GetHeightAtLocation(FVector(Pt.X, Pt.Y, 0));
			if (!Z) { ++Missed; continue; }
			const float S = Rand.FRandRange(ScaleMin, ScaleMax);
			double Yaw = Rand.FRandRange(0, 360);
			if (PointYaw[I].IsSet()) { Yaw = PointYaw[I].GetValue(); bPerPoint = true; }
			else if (bFixedYaw) Yaw = FixedYaw;
			Transforms.Add(FTransform(FRotator(0, Yaw, 0), FVector(Pt.X, Pt.Y, *Z), FVector(S)));
		}
		const int32 Shortfall = FMath::Max(0, Target - Transforms.Num());
		if (bRequireExact && Shortfall > 0)
		{
			auto Refused = MakeShared<FJsonObject>(); Refused->SetNumberField(TEXT("target_count"), Target); Refused->SetNumberField(TEXT("would_place"), Transforms.Num());
			Refused->SetNumberField(TEXT("shortfall"), Shortfall); Refused->SetNumberField(TEXT("outside_landscape"), Missed);
			FMCPToolResult R = FMCPToolResult::Error(FString::Printf(TEXT("require_exact : %d instance(s) possibles sur %d demandées (%d hors du terrain) ; rien n'a été posé"), Transforms.Num(), Target, Missed));
			R.Data = Refused; return R;
		}
		FScopedTransaction Tx(FText::FromString(TEXT("AI scatter")));
		World->GetCurrentLevel()->Modify();
		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UHierarchicalInstancedStaticMeshComponent* HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(Holder, TEXT("Instances"), RF_Transactional);
		Holder->SetRootComponent(HISM); HISM->SetStaticMesh(Mesh); HISM->SetMobility(EComponentMobility::Static); HISM->RegisterComponent(); Holder->AddInstanceComponent(HISM);
		Holder->SetActorLabel(Label);
		HISM->AddInstances(Transforms, false, true);
		MarkWorldDirty(World);
		const int32 Placed = HISM->GetInstanceCount();
		auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("actor"), Holder->GetActorLabel()); Data->SetNumberField(TEXT("instances"), Placed);
		Data->SetNumberField(TEXT("requested_points"), Points.Num()); Data->SetNumberField(TEXT("outside_landscape"), Missed); Data->SetStringField(TEXT("mesh"), Mesh->GetPathName());
		// Lot 22: asked / placed side by side.
		Data->SetNumberField(TEXT("target_count"), Target); Data->SetNumberField(TEXT("placed"), Placed); Data->SetNumberField(TEXT("shortfall"), FMath::Max(0, Target - Placed));
		Data->SetStringField(TEXT("yaw_mode"), bPerPoint ? TEXT("per_point") : bFixedYaw ? TEXT("fixed") : TEXT("random"));
		Data->SetStringField(TEXT("component"), TEXT("HierarchicalInstancedStaticMeshComponent (one draw per cluster, culled per cluster)"));
		const FString Short = Target > Placed ? FString::Printf(TEXT(" ; ATTENTION %d manquante(s) sur %d demandées"), Target - Placed, Target) : FString();
		return FMCPToolResult::Success(FString::Printf(TEXT("%d instance(s) posées sur « %s »%s"), Placed, *Land->GetActorLabel(), *Short), Data);
	}

	// Lot 22: read-only inventory of the instanced meshes of the open level (ISM / HISM, scatter
	// groups included): label, mesh, count, bounds and an order-independent fingerprint.
	FMCPToolResult Instances(UWorld* World, const TSharedRef<FJsonObject>& P)
	{
		FString Filter; P->TryGetStringField(TEXT("name"), Filter);
		TArray<TSharedPtr<FJsonValue>> Groups; int64 Total = 0; int32 GroupCount = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It; if (!A) continue;
			if (!Filter.IsEmpty() && !A->GetActorLabel().StartsWith(Filter)) continue;
			TInlineComponentArray<UInstancedStaticMeshComponent*> Comps; A->GetComponents(Comps);
			for (UInstancedStaticMeshComponent* C : Comps)
			{
				if (!C) continue;
				const int32 N = C->GetInstanceCount(); Total += N; ++GroupCount;
				if (Groups.Num() >= 500) continue;
				TArray<FTransform> Ts; Ts.Reserve(N); FBox Box(ForceInit);
				for (int32 I = 0; I < N; ++I) { FTransform T; if (C->GetInstanceTransform(I, T, true)) { Ts.Add(T); Box += T.GetLocation(); } }
				auto G = MakeShared<FJsonObject>();
				G->SetStringField(TEXT("actor"), A->GetActorLabel()); G->SetStringField(TEXT("component"), C->GetName()); G->SetStringField(TEXT("class"), C->GetClass()->GetName());
				G->SetStringField(TEXT("mesh"), C->GetStaticMesh() ? C->GetStaticMesh()->GetPathName() : FString());
				G->SetNumberField(TEXT("count"), N);
				if (Box.IsValid)
				{
					auto Tri = [](const FVector& V) { TArray<TSharedPtr<FJsonValue>> R; R.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V.X))); R.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V.Y))); R.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(V.Z))); return R; };
					G->SetArrayField(TEXT("bounds_min_cm"), Tri(Box.Min)); G->SetArrayField(TEXT("bounds_max_cm"), Tri(Box.Max));
				}
				G->SetStringField(TEXT("fingerprint"), UnrealClaudeInstances::Fingerprint(Ts));
				Groups.Add(MakeShared<FJsonValueObject>(G));
			}
		}
		auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("level"), World->GetOutermost()->GetName());
		Data->SetNumberField(TEXT("groups"), GroupCount); Data->SetNumberField(TEXT("total_instances"), static_cast<double>(Total)); Data->SetArrayField(TEXT("instances"), Groups);
		Data->SetStringField(TEXT("fingerprint_rule"), TEXT("SHA-1 of the sorted transforms rounded to 1 cm, 0.1 degree, 0.001 scale (order independent)"));
		return FMCPToolResult::Success(FString::Printf(TEXT("%d groupe(s) d'instances, %lld instance(s) au total"), GroupCount, Total), Data);
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("terrain");
		I.Description = TEXT("Terrain and vegetation. landscape: Landscape from a 16-bit height map (.r16/.raw square, or PNG), size_m, height_m, components (per side, x 126 quads), layers [{name, mask}] painted from masks, material. scatter: instances (one HISM actor) on the landscape from points [[x,y]] or [[x,y,yaw]] or a density mask + count, seed, scale_range, yaw (fixed, else random); reply target_count, placed, shortfall; require_exact refuses a shortfall before any change. instances: read-only list of instanced meshes (count, mesh, bounds, fingerprint).");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("landscape, scatter, instances"), true},
			{TEXT("heightmap"), TEXT("string"), TEXT("landscape: file in the project"), false}, {TEXT("size_m"), TEXT("number"), TEXT("landscape side in metres (default 2000)"), false},
			{TEXT("height_m"), TEXT("number"), TEXT("height range in metres (default 200)"), false}, {TEXT("components"), TEXT("number"), TEXT("components per side (default 8)"), false},
			{TEXT("layers"), TEXT("array"), TEXT("[{name, mask}]"), false}, {TEXT("material"), TEXT("string"), TEXT("landscape material"), false},
			{TEXT("name"), TEXT("string"), TEXT("actor label"), false}, {TEXT("mesh"), TEXT("string"), TEXT("scatter: static mesh"), false},
			{TEXT("landscape"), TEXT("string"), TEXT("scatter: landscape label (default: the first)"), false}, {TEXT("points"), TEXT("array"), TEXT("scatter: [[x,y],...] in cm"), false},
			{TEXT("mask"), TEXT("string"), TEXT("scatter: density mask file"), false}, {TEXT("count"), TEXT("number"), TEXT("scatter: instances wanted with a mask"), false},
			{TEXT("seed"), TEXT("number"), TEXT("scatter: random seed"), false}, {TEXT("scale_range"), TEXT("array"), TEXT("scatter: [min, max]"), false},
			{TEXT("yaw"), TEXT("number"), TEXT("scatter: fixed yaw in degrees for every instance (default random)"), false},
			{TEXT("require_exact"), TEXT("boolean"), TEXT("scatter: refuse, before any change, when fewer instances than asked can be placed"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		UWorld* World = nullptr; if (auto E = ValidateEditorContext(World)) return E.GetValue();
		if (GEditor && GEditor->PlayWorld) return FMCPToolResult::Error(TEXT("Une partie est en cours : l'arrêter d'abord"));
		FString Op; P->TryGetStringField(TEXT("operation"), Op);
		if (Op == TEXT("landscape")) return MakeLandscape(World, P);
		if (Op == TEXT("scatter")) return Scatter(World, P);
		if (Op == TEXT("instances")) return Instances(World, P);
		return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : landscape, scatter, instances"));
	}
};
