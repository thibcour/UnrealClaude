// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
//
// Simulated player input, shared by the editor (PIE, MCP tool simulate_input) and the
// packaged game (GameTest scenario UC.Input). The SAME file exists in the UnrealClaude
// and UnrealClaudeTestRuntime plugins; Scripts/Tests/Check-PerfCoreSync.ps1 checks that
// both copies are identical. UCPERF_NAMESPACE keeps the two copies apart.
//
// Keys and mouse go through the game's FSceneViewport (OnKeyDown, OnMouseButtonDown...),
// the same entry point Slate uses for a real device, so the game sees ordinary input
// (PlayerController::InputKey, Enhanced Input key mappings, cursor position for
// GetHitResultUnderCursor). Enhanced Input actions can also be injected by name.
//
// Steps (JSON objects, run in order):
//   {"key":"X","event":"tap|press|release","seconds":0.1}
//   {"click":{"screen":[x,y]} | {"world":[x,y,z]},"button":"left|right|middle","seconds":0.05}
//   {"wheel":1, "screen":[x,y]?}            {"move":{"screen":[x,y]} | {"delta":[dx,dy]}}
//   {"input_action":"IA_Name","value":1 | [x,y] | [x,y,z],"seconds":0}   {"wait":0.5}
// Screen positions are viewport pixels (0..width, 0..height).
#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Slate/SceneViewport.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "InputCoreTypes.h"
#include "InputAction.h"
#include "EnhancedInputSubsystems.h"
#include "UObject/UObjectIterator.h"

#ifndef UCPERF_NAMESPACE
#error "Define UCPERF_NAMESPACE before including UCInputCore.h"
#endif

namespace UCPERF_NAMESPACE
{
inline bool ReadVector2(const TSharedPtr<FJsonValue>& V, FVector2D& Out)
{
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
	if (!V.IsValid() || !V->TryGetArray(A) || A->Num() != 2) return false;
	Out = FVector2D((*A)[0]->AsNumber(), (*A)[1]->AsNumber()); return !Out.ContainsNaN();
}
inline bool ReadVector3(const TSharedPtr<FJsonValue>& V, FVector& Out)
{
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
	if (!V.IsValid() || !V->TryGetArray(A) || A->Num() != 3) return false;
	Out = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); return !Out.ContainsNaN();
}

class FInputScript
{
public:
	// Validates every step before anything is sent.
	bool Start(const TArray<TSharedPtr<FJsonValue>>& InSteps, FString& Error)
	{
		Steps.Reset(); Log.Reset(); Index = 0; NextAt = 0; Releases.Reset(); Continuous.Reset();
		if (InSteps.IsEmpty() || InSteps.Num() > 500) { Error = TEXT("steps : 1 à 500 étapes"); return false; }
		for (int32 I = 0; I < InSteps.Num(); ++I)
		{
			const TSharedPtr<FJsonObject>* O = nullptr;
			if (!InSteps[I]->TryGetObject(O)) { Error = FString::Printf(TEXT("étape %d : objet attendu"), I); return false; }
			FString Why; if (!Check(**O, Why)) { Error = FString::Printf(TEXT("étape %d : %s"), I, *Why); return false; }
			Steps.Add(*O);
		}
		return true;
	}
	// Runs due steps; returns true once every step ran and every hold was released.
	bool Tick(UWorld* World, double Now, FString& Error)
	{
		for (int32 I = Releases.Num() - 1; I >= 0; --I)
			if (Now >= Releases[I].At) { Releases[I].Fn(); Releases.RemoveAt(I); }
		while (Index < Steps.Num() && Now >= NextAt)
		{
			double Delay = 0.1; // default spacing so the game sees each step in its own frames
			if (!Run(World, *Steps[Index], Now, Delay, Error)) { Error = FString::Printf(TEXT("étape %d : %s"), Index, *Error); return true; }
			++Index; NextAt = Now + Delay;
		}
		return Index >= Steps.Num() && Releases.IsEmpty() && Now >= NextAt;
	}
	// Releases anything still held (cancel, timeout).
	void ReleaseAll() { for (auto& R : Releases) R.Fn(); Releases.Reset(); }
	TArray<TSharedPtr<FJsonValue>> Log;
	int32 Done() const { return Index; }
	int32 Total() const { return Steps.Num(); }

private:
	struct FRelease { double At; TFunction<void()> Fn; };
	TArray<TSharedPtr<FJsonObject>> Steps; TArray<FRelease> Releases; TArray<FString> Continuous;
	int32 Index = 0; double NextAt = 0; FVector2D Mouse = FVector2D(-1, -1);

	static bool Check(const FJsonObject& O, FString& Why)
	{
		FString S;
		if (O.TryGetStringField(TEXT("key"), S)) { if (!FKey(*S).IsValid()) { Why = FString::Printf(TEXT("touche « %s » inconnue (noms Unreal : X, SpaceBar, Delete, LeftMouseButton...)"), *S); return false; } return true; }
		if (O.HasField(TEXT("click")) || O.HasField(TEXT("wheel")) || O.HasField(TEXT("move")) || O.HasField(TEXT("wait"))) return true;
		if (O.TryGetStringField(TEXT("input_action"), S) && !S.IsEmpty()) return true;
		Why = TEXT("key, click, wheel, move, input_action ou wait attendu"); return false;
	}
	static FSceneViewport* Viewport(UWorld* World)
	{
		UGameViewportClient* Client = World ? World->GetGameViewport() : nullptr;
		return Client ? Client->GetGameViewport() : nullptr;
	}
	static FVector2D ToAbsolute(FSceneViewport* V, const FVector2D& Pixel)
	{
		const FGeometry& G = V->GetCachedGeometry(); const FIntPoint Size = V->GetSizeXY();
		const FVector2D Local = Size.X > 0 && Size.Y > 0 ? Pixel * FVector2D(G.GetLocalSize()) / FVector2D(Size) : Pixel;
		return FVector2D(G.LocalToAbsolute(Local));
	}
	bool Position(UWorld* World, const FJsonObject& Where, FVector2D& Pixel, FString& Error)
	{
		FVector W;
		if (ReadVector2(Where.TryGetField(TEXT("screen")), Pixel)) return true;
		if (ReadVector3(Where.TryGetField(TEXT("world")), W))
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			if (!PC || !PC->ProjectWorldLocationToScreen(W, Pixel, false)) { Error = TEXT("point du monde hors de l'écran ou aucun joueur"); return false; }
			return true;
		}
		Error = TEXT("position : {\"screen\":[x,y]} ou {\"world\":[x,y,z]}"); return false;
	}
	void Send(FSceneViewport* V, const FVector2D& Pixel, const FKey& Button, int32 Kind, float Wheel = 0)
	{
		const FVector2D Abs = ToAbsolute(V, Pixel), Last = Mouse.X >= 0 ? ToAbsolute(V, Mouse) : Abs;
		TSet<FKey> Pressed; if (Kind == 1) Pressed.Add(Button);
		const FPointerEvent E(0, Abs, Last, Pressed, Button, Wheel, FModifierKeysState());
		const FGeometry& G = V->GetCachedGeometry();
		if (Kind == 0) V->OnMouseMove(G, E); else if (Kind == 1) V->OnMouseButtonDown(G, E); else if (Kind == 2) V->OnMouseButtonUp(G, E); else V->OnMouseWheel(G, E);
		Mouse = Pixel;
	}
	void Row(const FString& What, const FString& Detail)
	{
		auto R = MakeShared<FJsonObject>(); R->SetNumberField(TEXT("step"), Index); R->SetStringField(TEXT("done"), What); R->SetStringField(TEXT("detail"), Detail);
		Log.Add(MakeShared<FJsonValueObject>(R));
	}
	bool Run(UWorld* World, const FJsonObject& O, double Now, double& Delay, FString& Error)
	{
		FSceneViewport* V = Viewport(World);
		double Seconds = -1; O.TryGetNumberField(TEXT("seconds"), Seconds);
		FString S;
		if (O.TryGetNumberField(TEXT("wait"), Delay)) { Row(TEXT("wait"), FString::SanitizeFloat(Delay)); return true; }
		if (!V) { Error = TEXT("aucun viewport de jeu : lancer une partie (play_session start) d'abord"); return false; }
		const FGeometry G = V->GetCachedGeometry();
		if (O.TryGetStringField(TEXT("key"), S))
		{
			const FKey Key(*S); FString Event = TEXT("tap"); O.TryGetStringField(TEXT("event"), Event);
			auto Down = [V, Key]() { V->OnKeyDown(V->GetCachedGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)); };
			auto Up = [V, Key]() { V->OnKeyUp(V->GetCachedGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)); };
			if (Event == TEXT("press")) Down(); else if (Event == TEXT("release")) Up();
			else { Down(); const double Hold = Seconds >= 0 ? Seconds : 0.1; Releases.Add({ Now + Hold, Up }); Delay = FMath::Max(Delay, Hold + 0.05); }
			Row(TEXT("key"), S + TEXT(" ") + Event); return true;
		}
		if (const TSharedPtr<FJsonObject>* C = nullptr; O.TryGetObjectField(TEXT("click"), C))
		{
			FVector2D Pixel; if (!Position(World, **C, Pixel, Error)) return false;
			FString B = TEXT("left"); O.TryGetStringField(TEXT("button"), B);
			const FKey Button = B == TEXT("right") ? EKeys::RightMouseButton : B == TEXT("middle") ? EKeys::MiddleMouseButton : EKeys::LeftMouseButton;
			Send(V, Pixel, Button, 0); Send(V, Pixel, Button, 1);
			const double Hold = Seconds >= 0 ? Seconds : 0.05;
			Releases.Add({ Now + Hold, [this, V, Pixel, Button]() { Send(V, Pixel, Button, 2); } }); Delay = FMath::Max(Delay, Hold + 0.05);
			Row(TEXT("click"), FString::Printf(TEXT("%s à %.0f, %.0f px"), *B, Pixel.X, Pixel.Y)); return true;
		}
		double Wheel = 0;
		if (O.TryGetNumberField(TEXT("wheel"), Wheel))
		{
			FVector2D Pixel = Mouse.X >= 0 ? Mouse : FVector2D(V->GetSizeXY()) / 2; Position(World, O, Pixel, Error); Error.Reset();
			Send(V, Pixel, FKey(), 3, static_cast<float>(Wheel)); Row(TEXT("wheel"), FString::SanitizeFloat(Wheel)); return true;
		}
		if (const TSharedPtr<FJsonObject>* M = nullptr; O.TryGetObjectField(TEXT("move"), M))
		{
			FVector2D Pixel, D;
			if (ReadVector2((*M)->TryGetField(TEXT("delta")), D)) Pixel = (Mouse.X >= 0 ? Mouse : FVector2D(V->GetSizeXY()) / 2) + D;
			else if (!Position(World, **M, Pixel, Error)) return false;
			Send(V, Pixel, FKey(), 0); Row(TEXT("move"), FString::Printf(TEXT("%.0f, %.0f px"), Pixel.X, Pixel.Y)); return true;
		}
		if (O.TryGetStringField(TEXT("input_action"), S))
		{
			UInputAction* Action = nullptr;
			for (TObjectIterator<UInputAction> It; It; ++It) if (It->GetName() == S) { Action = *It; break; }
			if (!Action) { Error = FString::Printf(TEXT("action Enhanced Input « %s » introuvable (actions chargées seulement)"), *S); return false; }
			APlayerController* PC = World->GetFirstPlayerController();
			UEnhancedInputLocalPlayerSubsystem* Sub = PC && PC->GetLocalPlayer() ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
			if (!Sub) { Error = TEXT("Enhanced Input n'est pas actif pour le joueur local"); return false; }
			FInputActionValue Value(true); double Num; FVector2D V2; FVector V3;
			if (ReadVector3(O.TryGetField(TEXT("value")), V3)) Value = FInputActionValue(V3);
			else if (ReadVector2(O.TryGetField(TEXT("value")), V2)) Value = FInputActionValue(V2);
			else if (O.TryGetNumberField(TEXT("value"), Num)) Value = Action->ValueType == EInputActionValueType::Boolean ? FInputActionValue(Num != 0) : FInputActionValue(static_cast<float>(Num));
			const TArray<UInputModifier*> NoMods; const TArray<UInputTrigger*> NoTriggers;
			if (Seconds > 0)
			{
				Sub->StartContinuousInputInjectionForAction(Action, Value, NoMods, NoTriggers);
				TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> WeakSub(Sub); TWeakObjectPtr<UInputAction> WeakAction(Action);
				Releases.Add({ Now + Seconds, [WeakSub, WeakAction]() { if (WeakSub.IsValid() && WeakAction.IsValid()) WeakSub->StopContinuousInputInjectionForAction(WeakAction.Get()); } });
				Delay = FMath::Max(Delay, Seconds + 0.05);
			}
			else Sub->InjectInputForAction(Action, Value, NoMods, NoTriggers);
			Row(TEXT("input_action"), S + TEXT(" = ") + Value.ToString()); return true;
		}
		Error = TEXT("étape non reconnue"); return false;
	}
};
} // namespace UCPERF_NAMESPACE
