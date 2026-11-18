// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Editor.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/EditableText.h"
#include "Engine/GameViewportClient.h"
#include "Slate/SceneViewport.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Widgets/SViewport.h"
#include "UObject/UObjectIterator.h"
#include "IImageWrapperModule.h"
#include "IImageWrapper.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// The UI shown by the running PIE game: widget tree, click a button by name, type
// into a text field, screenshot of the game window WITH the interface. Clicks and
// characters go through FSlateApplication (hit-testing, focus), like a real user.
class FMCPTool_UI : public FMCPToolBase
{
	static UWorld* Game() { return GEditor ? GEditor->PlayWorld.Get() : nullptr; }
	static TArray<UUserWidget*> Shown(UWorld* World)
	{
		TArray<UUserWidget*> Out;
		for (TObjectIterator<UUserWidget> It; It; ++It) if (It->GetWorld() == World && It->IsInViewport()) Out.Add(*It);
		return Out;
	}
	static UWidget* Find(UWorld* World, const FString& Name, UUserWidget** Owner = nullptr)
	{
		for (UUserWidget* U : Shown(World)) if (UWidget* W = U->WidgetTree ? U->WidgetTree->FindWidget(FName(*Name)) : nullptr) { if (Owner) *Owner = U; return W; }
		return nullptr;
	}
	// Absolute (desktop) rectangle of a widget -> pixels of the game viewport.
	static bool Pixels(UWorld* World, UWidget* W, FVector2D& Pos, FVector2D& Size)
	{
		FSceneViewport* V = World->GetGameViewport() ? World->GetGameViewport()->GetGameViewport() : nullptr;
		if (!V) return false;
		const FGeometry& VG = V->GetCachedGeometry(); const FGeometry& G = W->GetCachedGeometry();
		const FVector2D Scale = FVector2D(V->GetSizeXY()) / FVector2D(VG.GetLocalSize());
		Pos = FVector2D(VG.AbsoluteToLocal(G.GetAbsolutePosition())) * Scale;
		Size = FVector2D(G.GetAbsoluteSize()) / FVector2D(VG.GetAccumulatedLayoutTransform().GetScale()) * Scale;
		return true;
	}
	static FString TextOf(UWidget* W)
	{
		if (const UTextBlock* T = Cast<UTextBlock>(W)) return T->GetText().ToString();
		if (const UEditableTextBox* E = Cast<UEditableTextBox>(W)) return E->GetText().ToString();
		if (const UEditableText* E = Cast<UEditableText>(W)) return E->GetText().ToString();
		return FString();
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("ui");
		I.Description = TEXT("UI of the running PIE game. operation tree: displayed widgets (type, name, text, visible, viewport pixel position/size). click: a widget by name (button), through Slate like a real mouse. type: text into a text field by name (focus + characters; commit:true presses Enter). screenshot: PNG of the game window including the UI (capture_board has no UI).");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("tree, click, type, screenshot"), true},
			{TEXT("name"), TEXT("string"), TEXT("click/type: widget name"), false}, {TEXT("text"), TEXT("string"), TEXT("type: text to enter"), false},
			{TEXT("commit"), TEXT("boolean"), TEXT("type: press Enter after the text"), false}, {TEXT("visible_only"), TEXT("boolean"), TEXT("tree: only visible widgets (default true)"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		UWorld* World = Game();
		if (!World) return FMCPToolResult::Error(TEXT("Aucune partie en cours : play_session start d'abord"));
		FString Op, Name; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("name"), Name);
		if (Op == TEXT("tree"))
		{
			bool bVisibleOnly = true; P->TryGetBoolField(TEXT("visible_only"), bVisibleOnly);
			TArray<TSharedPtr<FJsonValue>> Rows;
			for (UUserWidget* U : Shown(World))
				if (U->WidgetTree) U->WidgetTree->ForEachWidget([&](UWidget* W)
				{
					const bool bVisible = W->IsVisible() && W->GetCachedWidget().IsValid();
					if (bVisibleOnly && !bVisible) return;
					auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("name"), W->GetName()); O->SetStringField(TEXT("type"), W->GetClass()->GetName());
					O->SetStringField(TEXT("user_widget"), U->GetClass()->GetName()); O->SetBoolField(TEXT("visible"), bVisible); O->SetBoolField(TEXT("enabled"), W->GetIsEnabled());
					const FString T = TextOf(W); if (!T.IsEmpty() || W->IsA<UEditableTextBox>() || W->IsA<UTextBlock>()) O->SetStringField(TEXT("text"), T);
					FVector2D Pos, Size; if (Pixels(World, W, Pos, Size)) { O->SetStringField(TEXT("position"), FString::Printf(TEXT("%.0f,%.0f"), Pos.X, Pos.Y)); O->SetStringField(TEXT("size"), FString::Printf(TEXT("%.0f,%.0f"), Size.X, Size.Y)); }
					Rows.Add(MakeShared<FJsonValueObject>(O));
				});
			auto Data = MakeShared<FJsonObject>(); Data->SetArrayField(TEXT("widgets"), Rows); Data->SetNumberField(TEXT("count"), Rows.Num());
			return FMCPToolResult::Success(FString::Printf(TEXT("%d widgets"), Rows.Num()), Data);
		}
		if (Op == TEXT("click") || Op == TEXT("type"))
		{
			UWidget* W = Find(World, Name);
			if (!W) return FMCPToolResult::Error(TEXT("widget « ") + Name + TEXT(" » introuvable parmi les widgets affichés (operation tree pour la liste)"));
			if (!W->GetCachedWidget().IsValid() || !W->IsVisible()) return FMCPToolResult::Error(TEXT("widget non visible"));
			FSlateApplication& App = FSlateApplication::Get();
			const FGeometry& G = W->GetCachedGeometry();
			const FVector2D Center = FVector2D(G.GetAbsolutePosition()) + FVector2D(G.GetAbsoluteSize()) / 2;
			auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("name"), Name);
			if (Op == TEXT("click"))
			{
				const TSet<FKey> Down = { EKeys::LeftMouseButton }, None;
				App.ProcessMouseMoveEvent(FPointerEvent(0, Center, Center, None, FKey(), 0, FModifierKeysState()));
				const bool bDown = App.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(0, Center, Center, Down, EKeys::LeftMouseButton, 0, FModifierKeysState()));
				const bool bUp = App.ProcessMouseButtonUpEvent(FPointerEvent(0, Center, Center, None, EKeys::LeftMouseButton, 0, FModifierKeysState()));
				Data->SetBoolField(TEXT("handled_by_slate"), bDown && bUp);
				Data->SetStringField(TEXT("at_absolute"), FString::Printf(TEXT("%.0f,%.0f"), Center.X, Center.Y));
				return FMCPToolResult::Success(TEXT("Clic envoyé par Slate"), Data);
			}
			FString Text; P->TryGetStringField(TEXT("text"), Text); bool bCommit = false; P->TryGetBoolField(TEXT("commit"), bCommit);
			if (!W->IsA<UEditableTextBox>() && !W->IsA<UEditableText>()) return FMCPToolResult::Error(TEXT("ce widget n'est pas un champ de texte"));
			W->SetKeyboardFocus();
			for (const TCHAR C : Text) App.ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false));
			if (bCommit) { App.ProcessKeyDownEvent(FKeyEvent(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0)); App.ProcessKeyUpEvent(FKeyEvent(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0)); }
			Data->SetStringField(TEXT("text_after"), TextOf(W)); Data->SetBoolField(TEXT("matches"), TextOf(W).EndsWith(Text));
			return TextOf(W).EndsWith(Text) ? FMCPToolResult::Success(TEXT("Texte saisi"), Data) : FMCPToolResult::Error(TEXT("Le champ n'a pas reçu le texte (focus refusé ?)"));
		}
		if (Op == TEXT("screenshot"))
		{
			UGameViewportClient* Client = World->GetGameViewport();
			// The game viewport widget hosts the 3D view and the UMG layer: capturing it gives
			// the game with its interface, without the editor around it (PIE in a viewport).
			TSharedPtr<SWidget> Target = Client ? StaticCastSharedPtr<SWidget>(Client->GetGameViewportWidget()) : nullptr;
			if (!Target.IsValid() && Client) Target = Client->GetWindow();
			if (!Target.IsValid()) return FMCPToolResult::Error(TEXT("Viewport de jeu introuvable"));
			TArray<FColor> Pixels; FIntVector Size;
			if (!FSlateApplication::Get().TakeScreenshot(Target.ToSharedRef(), Pixels, Size) || Pixels.IsEmpty()) return FMCPToolResult::Error(TEXT("Capture du viewport de jeu impossible"));
			for (FColor& C : Pixels) C.A = 255;
			IImageWrapperModule& Images = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
			TSharedPtr<IImageWrapper> Png = Images.CreateImageWrapper(EImageFormat::PNG);
			if (!Png->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(FColor), Size.X, Size.Y, ERGBFormat::BGRA, 8)) return FMCPToolResult::Error(TEXT("Encodage PNG impossible"));
			const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UnrealClaude/Captures") / (TEXT("ui-") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".png")));
			if (!FFileHelper::SaveArrayToFile(Png->GetCompressed(), *File)) return FMCPToolResult::Error(TEXT("Écriture du PNG impossible"));
			auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("file"), File); Data->SetNumberField(TEXT("width"), Size.X); Data->SetNumberField(TEXT("height"), Size.Y);
			return FMCPToolResult::Success(TEXT("Capture de la fenêtre de jeu avec l'interface"), Data);
		}
		return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : tree, click, type, screenshot"));
	}
};
