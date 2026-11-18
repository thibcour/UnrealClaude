// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Verification/CaptureBoardService.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

class FMCPTool_CaptureBoard : public FMCPToolBase
{
	TSharedRef<FCaptureBoardService> Service;
	// Resolved views and finished results of recent requests, for "same_as" (before/after).
	TMap<FString, TArray<TSharedPtr<FJsonValue>>> ViewsById;
	TMap<FString, TSharedPtr<FJsonObject>> FramingById; // width, height, warmup_frames of each request
	TMap<FString, TSharedPtr<FJsonObject>> FinishedById;
	TMap<FString, FString> BeforeOf;

	static bool ReadVector(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (!O->TryGetArrayField(Name, A) || A->Num() != 3) return false;
		Out = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); return true;
	}
	static TSharedPtr<FJsonValue> VectorValue(const FVector& V)
	{
		return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y), MakeShared<FJsonValueNumber>(V.Z) });
	}
	// "Frame this actor" (B7): camera placed from the actor bounds, no coordinates to compute.
	bool ResolveView(const TSharedPtr<FJsonObject>& View, double Aspect, FString& Error) const
	{
		FString ActorName;
		if (!View->TryGetStringField(TEXT("actor_name"), ActorName)) return true;
		UWorld* World = GEditor ? (GEditor->PlayWorld ? GEditor->PlayWorld.Get() : GEditor->GetEditorWorldContext().World()) : nullptr;
		AActor* Actor = nullptr;
		if (World) for (TActorIterator<AActor> It(World); It; ++It)
			if (It->GetName() == ActorName || It->GetActorLabel() == ActorName) { Actor = *It; break; }
		if (!Actor) { Error = FString::Printf(TEXT("Objet introuvable pour le cadrage : %s"), *ActorName); return false; }
		FVector Origin, Extent; Actor->GetActorBounds(false, Origin, Extent);
		const double Radius = FMath::Max(Extent.Size(), 25.0);
		double Fov = 60; View->TryGetNumberField(TEXT("fov"), Fov);
		// fov is horizontal: fit the bounding sphere in the narrower vertical field, with margin
		// so the object and its shadow stay well inside the frame.
		const double HalfH = FMath::DegreesToRadians(FMath::Clamp(Fov, 10.0, 150.0) * 0.5);
		const double HalfV = FMath::Atan(FMath::Tan(HalfH) / FMath::Max(Aspect, 0.1));
		double Distance = Radius / FMath::Tan(FMath::Min(HalfH, HalfV)) * 1.6;
		View->TryGetNumberField(TEXT("distance"), Distance);
		FString Angle = TEXT("trois_quarts"); View->TryGetStringField(TEXT("angle"), Angle); Angle = Angle.ToLower();
		FVector Dir;
		if (Angle == TEXT("dessus") || Angle == TEXT("top")) Dir = FVector(-0.01, 0, 1);
		else if (Angle == TEXT("face") || Angle == TEXT("front")) Dir = FVector(-1, 0, 0.15);
		else if (Angle == TEXT("cote") || Angle == TEXT("côté") || Angle == TEXT("side")) Dir = FVector(0, -1, 0.15);
		else if (Angle == TEXT("trois_quarts") || Angle == TEXT("trois-quarts") || Angle == TEXT("three_quarter")) Dir = FVector(-1, -1, 0.8);
		else { Error = FString::Printf(TEXT("angle « %s » inconnu : dessus, face, cote ou trois_quarts"), *Angle); return false; }
		View->SetField(TEXT("position"), VectorValue(Origin + Dir.GetSafeNormal() * Distance));
		View->SetField(TEXT("target"), VectorValue(Origin));
		return true;
	}
	TSharedPtr<FJsonObject> WithPairs(const FString& Id, TSharedPtr<FJsonObject> O)
	{
		if (!O) return O;
		bool bCompleted = false; O->TryGetBoolField(TEXT("completed"), bCompleted);
		if (bCompleted) FinishedById.Add(Id, O);
		const FString* Before = BeforeOf.Find(Id);
		const TSharedPtr<FJsonObject>* BeforeResult = Before ? FinishedById.Find(*Before) : nullptr;
		if (!bCompleted || !BeforeResult) return O;
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr; const TArray<TSharedPtr<FJsonValue>>* B = nullptr;
		if (!(*BeforeResult)->TryGetArrayField(TEXT("images"), A) || !O->TryGetArrayField(TEXT("images"), B)) return O;
		TArray<TSharedPtr<FJsonValue>> Pairs;
		for (int32 I = 0; I < FMath::Min(A->Num(), B->Num()); ++I)
		{
			auto Pair = MakeShared<FJsonObject>();
			Pair->SetStringField(TEXT("before"), (*A)[I]->AsObject()->GetStringField(TEXT("file")));
			Pair->SetStringField(TEXT("after"), (*B)[I]->AsObject()->GetStringField(TEXT("file")));
			Pairs.Add(MakeShared<FJsonValueObject>(Pair));
		}
		O->SetStringField(TEXT("same_as"), *Before);
		O->SetArrayField(TEXT("pairs"), Pairs);
		return O;
	}
public:
	explicit FMCPTool_CaptureBoard(TSharedRef<FCaptureBoardService> In) : Service(In) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("capture_board"); I.Description = TEXT("Start/status/cancel an asynchronous PNG camera board (use wait:true for one call). A view is {position:[x,y,z], target:[x,y,z], fov} or {actor_name, angle: dessus|face|cote|trois_quarts, distance} to frame an object. same_as:<request_id> re-shoots the exact views of an earlier capture and returns before/after pairs. Transient camera; user camera unchanged; PNG in Saved/UnrealClaude/Captures.");
		I.Parameters = {{TEXT("operation"),TEXT("string"),TEXT("start, status, cancel"),true},{TEXT("request_id"),TEXT("string"),TEXT("Required for status/cancel"),false},{TEXT("views"),TEXT("array"),TEXT("1..16 views: {position,target,fov} or {actor_name,angle,distance}"),false},{TEXT("same_as"),TEXT("string"),TEXT("request_id of an earlier capture: same framing, returns before/after pairs"),false},{TEXT("width"),TEXT("number"),TEXT("64..4096 pixels; default 1920"),false},{TEXT("height"),TEXT("number"),TEXT("64..4096 pixels; default 1080"),false},{TEXT("warmup_frames"),TEXT("number"),TEXT("1..240 capture frames per view; default 8"),false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Id, Error; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("request_id"), Id); TSharedPtr<FJsonObject> O;
		if (Op == TEXT("start"))
		{
			FString SameAs; P->TryGetStringField(TEXT("same_as"), SameAs);
			TArray<TSharedPtr<FJsonValue>> Views;
			TSharedRef<FJsonObject> Params = MakeShared<FJsonObject>(*P);
			if (!SameAs.IsEmpty())
			{
				const auto* Stored = ViewsById.Find(SameAs);
				if (!Stored) return FMCPToolResult::Error(TEXT("same_as : request_id inconnu (capture plus ancienne que cette session de l'éditeur ?)"));
				Views = *Stored;
				// Identical framing: same image size and warm-up as the "before" capture.
				if (const TSharedPtr<FJsonObject>* Framing = FramingById.Find(SameAs))
					for (const auto& Pair : (*Framing)->Values) Params->SetField(FString(*Pair.Key), Pair.Value);
			}
			else
			{
				const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
				if (P->TryGetArrayField(TEXT("views"), A))
					for (const auto& V : *A)
					{
						const TSharedPtr<FJsonObject>* VO = nullptr;
						if (!V->TryGetObject(VO)) { Views.Add(V); continue; }
						TSharedPtr<FJsonObject> Copy = MakeShared<FJsonObject>(**VO);
						double W = 1920, H = 1080; P->TryGetNumberField(TEXT("width"), W); P->TryGetNumberField(TEXT("height"), H);
						if (!ResolveView(Copy, W / FMath::Max(H, 1.0), Error)) return FMCPToolResult::Error(Error);
						Views.Add(MakeShared<FJsonValueObject>(Copy));
					}
			}
			Params->SetArrayField(TEXT("views"), Views);
			O = Service->Start(Params, Error);
			if (O)
			{
				const FString NewId = O->GetStringField(TEXT("request_id"));
				ViewsById.Add(NewId, Views);
				auto Framing = MakeShared<FJsonObject>();
				for (const TCHAR* Key : { TEXT("width"), TEXT("height"), TEXT("warmup_frames") })
					if (const TSharedPtr<FJsonValue> V = Params->TryGetField(Key)) Framing->SetField(Key, V);
				FramingById.Add(NewId, Framing);
				if (!SameAs.IsEmpty()) BeforeOf.Add(NewId, SameAs);
				O = WithPairs(NewId, O);
			}
		}
		else if (Op == TEXT("status")) O = WithPairs(Id, Service->Status(Id, Error));
		else if (Op == TEXT("cancel")) O = Service->Cancel(Id, Error);
		else Error = TEXT("operation must be start/status/cancel");
		return O ? FMCPToolResult::Success(TEXT("Poll request_id until completed (or call with wait:true); inspect passed and image paths"), O) : FMCPToolResult::Error(Error);
	}
};
