// Copyright Natali Caggiano. MIT license; fork additions (lot 16).
#pragma once
#include "MCP/MCPToolBase.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintFactory.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Components/PanelWidget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Overlay.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/EditableTextBox.h"
#include "AssetToolsModule.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "EditorAssetLibrary.h"
#include "Misc/PackageName.h"

// Widget Blueprints from MCP, like the blueprint domain: create, add widgets (text,
// button, image, text field, containers), set text / size / anchors / position, remove,
// read the tree. Every change compiles the Widget Blueprint and saves it.
class FMCPTool_WidgetBlueprint : public FMCPToolBase
{
	static UClass* WidgetClass(const FString& Type)
	{
		static const TMap<FString, UClass*> Types = {
			{ TEXT("canvas"), UCanvasPanel::StaticClass() }, { TEXT("vertical_box"), UVerticalBox::StaticClass() }, { TEXT("horizontal_box"), UHorizontalBox::StaticClass() },
			{ TEXT("overlay"), UOverlay::StaticClass() }, { TEXT("border"), UBorder::StaticClass() }, { TEXT("size_box"), USizeBox::StaticClass() },
			{ TEXT("text"), UTextBlock::StaticClass() }, { TEXT("button"), UButton::StaticClass() }, { TEXT("image"), UImage::StaticClass() },
			{ TEXT("text_field"), UEditableTextBox::StaticClass() } };
		UClass* const* C = Types.Find(Type.ToLower()); return C ? *C : nullptr;
	}
	static bool Vec2(const TSharedRef<FJsonObject>& P, const TCHAR* Name, FVector2D& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (!P->TryGetArrayField(Name, A) || A->Num() != 2) return false;
		Out = FVector2D((*A)[0]->AsNumber(), (*A)[1]->AsNumber()); return true;
	}
	static TSharedRef<FJsonObject> Describe(UWidget* W)
	{
		auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("name"), W->GetName()); O->SetStringField(TEXT("type"), W->GetClass()->GetName());
		if (UPanelWidget* Parent = W->GetParent()) O->SetStringField(TEXT("parent"), Parent->GetName());
		if (const UTextBlock* T = Cast<UTextBlock>(W)) { O->SetStringField(TEXT("text"), T->GetText().ToString()); O->SetNumberField(TEXT("font_size"), T->GetFont().Size); }
		if (const UEditableTextBox* E = Cast<UEditableTextBox>(W)) { O->SetStringField(TEXT("text"), E->GetText().ToString()); O->SetStringField(TEXT("hint"), E->GetHintText().ToString()); }
		if (const UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(W->Slot))
		{
			const FAnchors A = S->GetAnchors(); const FVector2D Pos = S->GetPosition(), Size = S->GetSize(), Al = S->GetAlignment();
			O->SetStringField(TEXT("anchors"), FString::Printf(TEXT("%g,%g,%g,%g"), A.Minimum.X, A.Minimum.Y, A.Maximum.X, A.Maximum.Y));
			O->SetStringField(TEXT("position"), FString::Printf(TEXT("%g,%g"), Pos.X, Pos.Y)); O->SetStringField(TEXT("size"), FString::Printf(TEXT("%g,%g"), Size.X, Size.Y));
			O->SetStringField(TEXT("alignment"), FString::Printf(TEXT("%g,%g"), Al.X, Al.Y)); O->SetBoolField(TEXT("auto_size"), S->GetAutoSize());
		}
		return O;
	}
	static FMCPToolResult Finish(UWidgetBlueprint* WBP, const FString& Message)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
		FKismetEditorUtilities::CompileBlueprint(WBP);
		const bool bCompiled = WBP->Status != BS_Error;
		const bool bSaved = UEditorAssetLibrary::SaveLoadedAsset(WBP, false);
		auto Data = MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Rows;
		WBP->WidgetTree->ForEachWidget([&Rows](UWidget* W) { Rows.Add(MakeShared<FJsonValueObject>(Describe(W))); });
		Data->SetStringField(TEXT("asset_path"), WBP->GetPathName()); Data->SetStringField(TEXT("class_path"), WBP->GeneratedClass ? WBP->GeneratedClass->GetPathName() : FString());
		Data->SetBoolField(TEXT("compiled"), bCompiled); Data->SetBoolField(TEXT("saved"), bSaved); Data->SetArrayField(TEXT("widgets"), Rows);
		if (!bCompiled) return FMCPToolResult::Error(TEXT("Le Widget Blueprint ne compile pas"));
		return FMCPToolResult::Success(Message, Data);
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("widget_blueprint");
		I.Description = TEXT("Create and edit Widget Blueprints (UMG). operation create (asset_path /Game/Dir/WBP_Name; root canvas), add (type canvas|vertical_box|horizontal_box|overlay|border|size_box|text|button|image|text_field, name, parent; button gets an inner text with text), set (name; text, font_size, size [w,h], position [x,y], anchors [minX,minY,maxX,maxY], alignment [x,y], auto_size, color [r,g,b,a], hint), remove (name), read. Each change compiles and saves.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("create, add, set, remove, read"), true},
			{TEXT("asset_path"), TEXT("string"), TEXT("Widget Blueprint path, e.g. /Game/UI/WBP_Menu"), true},
			{TEXT("type"), TEXT("string"), TEXT("add: widget type"), false}, {TEXT("name"), TEXT("string"), TEXT("Widget name"), false},
			{TEXT("parent"), TEXT("string"), TEXT("add: parent panel name (default root)"), false}, {TEXT("text"), TEXT("string"), TEXT("Text (text, button label, text field)"), false},
			{TEXT("font_size"), TEXT("number"), TEXT("Text size"), false}, {TEXT("size"), TEXT("array"), TEXT("[w,h] in a canvas"), false},
			{TEXT("position"), TEXT("array"), TEXT("[x,y] in a canvas"), false}, {TEXT("anchors"), TEXT("array"), TEXT("[minX,minY,maxX,maxY] 0..1"), false},
			{TEXT("alignment"), TEXT("array"), TEXT("[x,y] pivot 0..1"), false}, {TEXT("auto_size"), TEXT("boolean"), TEXT("Canvas slot auto size"), false},
			{TEXT("color"), TEXT("array"), TEXT("[r,g,b,a] 0..1"), false}, {TEXT("hint"), TEXT("string"), TEXT("text_field hint"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, Path, Name; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("asset_path"), Path); P->TryGetStringField(TEXT("name"), Name);
		if (!Path.StartsWith(TEXT("/Game/"))) return FMCPToolResult::Error(TEXT("asset_path manquant : /Game/Dossier/WBP_Nom"));
		const FString Package = FPackageName::ObjectPathToPackageName(Path), AssetName = FPackageName::GetShortName(Package);
		if (Op == TEXT("create"))
		{
			if (UEditorAssetLibrary::DoesAssetExist(Package)) return FMCPToolResult::Error(TEXT("Un asset existe déjà à ce chemin"));
			UWidgetBlueprintFactory* Factory = NewObject<UWidgetBlueprintFactory>(); Factory->ParentClass = UUserWidget::StaticClass();
			UObject* Asset = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().CreateAsset(AssetName, FPackageName::GetLongPackagePath(Package), UWidgetBlueprint::StaticClass(), Factory);
			UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(Asset);
			if (!WBP) return FMCPToolResult::Error(TEXT("Création du Widget Blueprint impossible"));
			if (!WBP->WidgetTree->RootWidget)
			{
				WBP->WidgetTree->RootWidget = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Racine"));
				WBP->OnVariableAdded(WBP->WidgetTree->RootWidget->GetFName());
			}
			return Finish(WBP, TEXT("Widget Blueprint créé"));
		}
		UWidgetBlueprint* WBP = LoadObject<UWidgetBlueprint>(nullptr, *(Package + TEXT(".") + AssetName));
		if (!WBP) return FMCPToolResult::Error(TEXT("Widget Blueprint introuvable : ") + Path);
		if (Op == TEXT("read")) return Finish(WBP, TEXT("Arbre du Widget Blueprint"));
		WBP->Modify(); WBP->WidgetTree->Modify();
		if (Op == TEXT("add"))
		{
			FString Type, ParentName; P->TryGetStringField(TEXT("type"), Type); P->TryGetStringField(TEXT("parent"), ParentName);
			UClass* Class = WidgetClass(Type);
			if (!Class) return FMCPToolResult::Error(TEXT("type « ") + Type + TEXT(" » inconnu : canvas, vertical_box, horizontal_box, overlay, border, size_box, text, button, image, text_field"));
			if (Name.IsEmpty() || WBP->WidgetTree->FindWidget(FName(*Name))) return FMCPToolResult::Error(TEXT("name manquant ou déjà utilisé dans ce widget"));
			UPanelWidget* Parent = ParentName.IsEmpty() ? Cast<UPanelWidget>(WBP->WidgetTree->RootWidget) : Cast<UPanelWidget>(WBP->WidgetTree->FindWidget(FName(*ParentName)));
			if (!Parent) return FMCPToolResult::Error(TEXT("parent introuvable ou n'est pas un conteneur"));
			if (!Parent->CanAddMoreChildren()) return FMCPToolResult::Error(TEXT("ce conteneur n'accepte qu'un seul enfant et en a déjà un"));
			UWidget* W = WBP->WidgetTree->ConstructWidget<UWidget>(Class, FName(*Name));
			Parent->AddChild(W); W->bIsVariable = true; WBP->OnVariableAdded(W->GetFName());
			if (UButton* B = Cast<UButton>(W))
			{
				FString Label; if (P->TryGetStringField(TEXT("text"), Label))
				{ UTextBlock* T = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*(Name + TEXT("_Texte")))); T->SetText(FText::FromString(Label)); B->AddChild(T); WBP->OnVariableAdded(T->GetFName()); }
			}
		}
		else if (Op == TEXT("remove"))
		{
			UWidget* W = WBP->WidgetTree->FindWidget(FName(*Name));
			if (!W || W == WBP->WidgetTree->RootWidget) return FMCPToolResult::Error(TEXT("widget introuvable (la racine ne peut pas être retirée)"));
			WBP->WidgetTree->RemoveWidget(W);
			return Finish(WBP, TEXT("Widget retiré"));
		}
		else if (Op != TEXT("set")) return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : create, add, set, remove, read"));
		// add then set share the property code.
		UWidget* W = WBP->WidgetTree->FindWidget(FName(*Name));
		if (!W) return FMCPToolResult::Error(TEXT("widget « ") + Name + TEXT(" » introuvable"));
		FString Text; double FontSize; FVector2D V; const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (P->TryGetStringField(TEXT("text"), Text))
		{
			if (UTextBlock* T = Cast<UTextBlock>(W)) T->SetText(FText::FromString(Text));
			else if (UEditableTextBox* E = Cast<UEditableTextBox>(W)) E->SetText(FText::FromString(Text));
			else if (UButton* B = Cast<UButton>(W)) { if (UTextBlock* Label = Cast<UTextBlock>(B->GetChildAt(0))) Label->SetText(FText::FromString(Text)); }
		}
		FString Hint; if (P->TryGetStringField(TEXT("hint"), Hint)) if (UEditableTextBox* E = Cast<UEditableTextBox>(W)) E->SetHintText(FText::FromString(Hint));
		if (P->TryGetNumberField(TEXT("font_size"), FontSize)) if (UTextBlock* T = Cast<UTextBlock>(W)) { FSlateFontInfo F = T->GetFont(); F.Size = static_cast<float>(FontSize); T->SetFont(F); }
		if (P->TryGetArrayField(TEXT("color"), A) && A->Num() == 4)
		{
			const FLinearColor C((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber(), (*A)[3]->AsNumber());
			if (UTextBlock* T = Cast<UTextBlock>(W)) T->SetColorAndOpacity(FSlateColor(C)); else if (UImage* I = Cast<UImage>(W)) I->SetColorAndOpacity(C); else if (UButton* B = Cast<UButton>(W)) B->SetBackgroundColor(C); else if (UBorder* Bo = Cast<UBorder>(W)) Bo->SetBrushColor(C);
		}
		if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(W->Slot))
		{
			if (Vec2(P, TEXT("size"), V)) S->SetSize(V);
			if (Vec2(P, TEXT("position"), V)) S->SetPosition(V);
			if (Vec2(P, TEXT("alignment"), V)) S->SetAlignment(V);
			if (P->TryGetArrayField(TEXT("anchors"), A) && A->Num() == 4) S->SetAnchors(FAnchors((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber(), (*A)[3]->AsNumber()));
			bool bAuto; if (P->TryGetBoolField(TEXT("auto_size"), bAuto)) S->SetAutoSize(bAuto);
		}
		else if (P->HasField(TEXT("size")) || P->HasField(TEXT("position")) || P->HasField(TEXT("anchors")))
			return FMCPToolResult::Error(TEXT("size / position / anchors ne s'appliquent qu'à un widget placé dans un canvas"));
		return Finish(WBP, Op == TEXT("add") ? TEXT("Widget ajouté") : TEXT("Widget modifié"));
	}
};
