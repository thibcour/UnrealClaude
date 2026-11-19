// Copyright Natali Caggiano. MIT license; fork additions (lot 16, Q9).
#pragma once
#include "MCP/MCPToolBase.h"
#include "Engine/DataTable.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "ScopedTransaction.h"
#include "Serialization/Csv/CsvParser.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// DataTables as text, with the checks Epic's tools lack (lot 16 comparison): export to CSV
// or JSON; import validated on a copy first - any bad value is refused with its row,
// column and file line, and the table is left untouched; optional creation from a row
// struct; the table is saved.
class FMCPTool_DataTable : public FMCPToolBase
{
	static bool InProject(FString& File, FString& Error)
	{
		const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
		File = FPaths::ConvertRelativePathToFull(FPaths::IsRelative(File) ? FPaths::Combine(Root, File) : File); FPaths::NormalizeFilename(File);
		if (!File.StartsWith(Root) || File.Contains(TEXT(".."))) { Error = TEXT("Le fichier doit être dans le dossier du projet"); return false; }
		return true;
	}
	static bool SaveTable(UDataTable* Table, FString& Error)
	{
		UPackage* Pkg = Table->GetOutermost();
		const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Pkg, Table, *File, Args)) { Error = TEXT("Enregistrement de la table impossible : ") + File; return false; }
		return true;
	}
	// "Problem ... row 'X' ..." messages of the engine importer -> {row, column, line, message}.
	static TArray<TSharedPtr<FJsonValue>> Problems(const TArray<FString>& Raw, const FString& Text, const UScriptStruct* Struct)
	{
		TArray<FString> Lines; Text.ParseIntoArrayLines(Lines, false);
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& P : Raw)
		{
			auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("message"), P);
			FString Row;
			int32 A = P.Find(TEXT("row '")); if (A == INDEX_NONE) A = P.Find(TEXT("Row '"));
			if (A != INDEX_NONE) { const int32 S = A + 5; const int32 E = P.Find(TEXT("'"), ESearchCase::CaseSensitive, ESearchDir::FromStart, S); if (E > S) Row = P.Mid(S, E - S); }
			if (!Row.IsEmpty())
			{
				O->SetStringField(TEXT("row"), Row);
				for (int32 L = 0; L < Lines.Num(); ++L)
					if (Lines[L].StartsWith(Row + TEXT(",")) || Lines[L].Contains(TEXT("\"Name\": \"") + Row + TEXT("\"")) || Lines[L].Contains(TEXT("\"Name\":\"") + Row + TEXT("\""))) { O->SetNumberField(TEXT("line"), L + 1); break; }
			}
			if (Struct)
				for (TFieldIterator<FProperty> It(Struct); It; ++It)
					if (P.Contains(TEXT("'") + It->GetName() + TEXT("'")) || P.Contains(TEXT("'") + It->GetAuthoredName() + TEXT("'"))) { O->SetStringField(TEXT("column"), It->GetAuthoredName()); break; }
			Out.Add(MakeShared<FJsonValueObject>(O));
		}
		return Out;
	}
	static FProperty* Column(const UScriptStruct* Struct, const FString& Name)
	{
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
			if (It->GetName().Equals(Name, ESearchCase::IgnoreCase) || It->GetAuthoredName().Equals(Name, ESearchCase::IgnoreCase)) return *It;
		return nullptr;
	}
	static TSharedRef<FJsonObject> Issue(const FString& Row, const FString& Col, int32 Line, const FString& Value, const FString& Message)
	{
		auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("row"), Row); O->SetStringField(TEXT("column"), Col);
		if (Line > 0) O->SetNumberField(TEXT("line"), Line);
		O->SetStringField(TEXT("value"), Value); O->SetStringField(TEXT("message"), Message); return O;
	}
	// Every cell converted into its column type before anything is imported: the engine's own
	// CSV importer accepts "abc" for a number and silently stores the default (seen in lot 16).
	static TArray<TSharedPtr<FJsonValue>> CheckValues(const FString& Text, bool bJson, const UScriptStruct* Struct)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		TArray<uint8> Mem; Mem.SetNumZeroed(Struct->GetStructureSize()); Struct->InitializeStruct(Mem.GetData());
		auto TryText = [&](FProperty* Prop, const FString& Value) -> bool
		{
			const TCHAR* End = Prop->ImportText_Direct(*Value, Prop->ContainerPtrToValuePtr<void>(Mem.GetData()), nullptr, PPF_None);
			return End && FString(End).TrimStartAndEnd().IsEmpty();
		};
		if (!bJson)
		{
			const FCsvParser Parser(Text); const FCsvParser::FRows& Rows = Parser.GetRows();
			if (Rows.Num() == 0) { Out.Add(MakeShared<FJsonValueObject>(Issue(TEXT(""), TEXT(""), 1, TEXT(""), TEXT("Fichier CSV vide")))); }
			else
			{
				TArray<FString> Header; for (const TCHAR* Cell : Rows[0]) Header.Add(Cell);
				for (int32 C = 1; C < Header.Num(); ++C)
					if (!Column(Struct, Header[C])) Out.Add(MakeShared<FJsonValueObject>(Issue(TEXT(""), Header[C], 1, TEXT(""), TEXT("Colonne inconnue de la structure ") + Struct->GetName())));
				for (int32 R = 1; R < Rows.Num(); ++R)
				{
					const FString RowName = Rows[R].Num() ? Rows[R][0] : TEXT("");
					for (int32 C = 1; C < Rows[R].Num() && C < Header.Num(); ++C)
					{
						FProperty* Prop = Column(Struct, Header[C]); const FString Value = Rows[R][C];
						if (Prop && !Value.IsEmpty() && !TryText(Prop, Value))
							Out.Add(MakeShared<FJsonValueObject>(Issue(RowName, Prop->GetAuthoredName(), R + 1, Value, TEXT("Valeur invalide pour le type ") + Prop->GetCPPType())));
					}
				}
			}
		}
		else
		{
			TArray<TSharedPtr<FJsonValue>> Rows;
			if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows)) Out.Add(MakeShared<FJsonValueObject>(Issue(TEXT(""), TEXT(""), 0, TEXT(""), TEXT("JSON invalide : tableau d'objets attendu"))));
			TArray<FString> Lines; Text.ParseIntoArrayLines(Lines, false);
			for (const TSharedPtr<FJsonValue>& V : Rows)
			{
				const TSharedPtr<FJsonObject>* O = nullptr; if (!V->TryGetObject(O)) continue;
				FString RowName; (*O)->TryGetStringField(TEXT("Name"), RowName);
				int32 Line = 0; for (int32 L = 0; L < Lines.Num(); ++L) if (Lines[L].Contains(TEXT("\"") + RowName + TEXT("\"")) && Lines[L].Contains(TEXT("Name"))) { Line = L + 1; break; }
				for (const auto& Pair : (*O)->Values)
				{
					const FString Key(*Pair.Key); if (Key == TEXT("Name")) continue;
					FProperty* Prop = Column(Struct, Key);
					if (!Prop) { Out.Add(MakeShared<FJsonValueObject>(Issue(RowName, Key, Line, TEXT(""), TEXT("Colonne inconnue de la structure ") + Struct->GetName()))); continue; }
					FString AsText; const bool bText = Pair.Value->Type == EJson::String && Pair.Value->TryGetString(AsText);
					const bool bOk = (bText && !CastField<FStrProperty>(Prop) && !CastField<FNameProperty>(Prop) && !CastField<FTextProperty>(Prop))
						? TryText(Prop, AsText) : FJsonObjectConverter::JsonValueToUProperty(Pair.Value, Prop, Prop->ContainerPtrToValuePtr<void>(Mem.GetData()), 0, 0);
					if (!bOk) Out.Add(MakeShared<FJsonValueObject>(Issue(RowName, Prop->GetAuthoredName(), Line, bText ? AsText : TEXT("(valeur JSON)"), TEXT("Valeur invalide pour le type ") + Prop->GetCPPType())));
				}
			}
		}
		Struct->DestroyStruct(Mem.GetData());
		return Out;
	}
public:
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("datatable");
		I.Description = TEXT("DataTable as CSV or JSON. export: table -> file (format csv|json from the extension). import: file -> table, validated on a copy first (bad value refused with row, column and file line; table untouched), then applied in one undoable step and saved. Missing table: give row_struct to create it.");
		I.Parameters = { {TEXT("operation"), TEXT("string"), TEXT("export, import"), true},
			{TEXT("table"), TEXT("string"), TEXT("DataTable object path, e.g. /Game/Data/DT_Stats.DT_Stats"), true},
			{TEXT("file"), TEXT("string"), TEXT(".csv or .json file in the project"), true},
			{TEXT("row_struct"), TEXT("string"), TEXT("import: struct path to create a missing table, e.g. /Script/Game.MyRow"), false} };
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override
	{
		FString Op, TablePath, File, Error; P->TryGetStringField(TEXT("operation"), Op); P->TryGetStringField(TEXT("table"), TablePath); P->TryGetStringField(TEXT("file"), File);
		if (Op != TEXT("export") && Op != TEXT("import")) return FMCPToolResult::Error(TEXT("operation « ") + Op + TEXT(" » inconnue : export, import"));
		if (TablePath.IsEmpty() || File.IsEmpty()) return FMCPToolResult::Error(TEXT("table et file sont requis"));
		if (!InProject(File, Error)) return FMCPToolResult::Error(Error);
		const bool bJson = File.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase);
		if (!bJson && !File.EndsWith(TEXT(".csv"), ESearchCase::IgnoreCase)) return FMCPToolResult::Error(TEXT("file : extension .csv ou .json"));
		UDataTable* Table = LoadObject<UDataTable>(nullptr, *TablePath);
		auto Data = MakeShared<FJsonObject>(); Data->SetStringField(TEXT("table"), TablePath); Data->SetStringField(TEXT("file"), File); Data->SetStringField(TEXT("format"), bJson ? TEXT("json") : TEXT("csv"));

		if (Op == TEXT("export"))
		{
			if (!Table) return FMCPToolResult::Error(TEXT("Table introuvable : ") + TablePath);
			const FString Text = bJson ? Table->GetTableAsJSON() : Table->GetTableAsCSV();
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
			if (!FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return FMCPToolResult::Error(TEXT("Écriture impossible : ") + File);
			Data->SetNumberField(TEXT("rows"), Table->GetRowMap().Num()); Data->SetStringField(TEXT("row_struct"), Table->GetRowStruct() ? Table->GetRowStruct()->GetPathName() : TEXT(""));
			return FMCPToolResult::Success(FString::Printf(TEXT("%d ligne(s) exportée(s)"), Table->GetRowMap().Num()), Data);
		}

		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *File)) return FMCPToolResult::Error(TEXT("Fichier illisible : ") + File);
		bool bCreated = false; UScriptStruct* Struct = Table ? const_cast<UScriptStruct*>(Table->GetRowStruct()) : nullptr;
		if (!Table)
		{
			FString StructPath; P->TryGetStringField(TEXT("row_struct"), StructPath);
			Struct = StructPath.IsEmpty() ? nullptr : LoadObject<UScriptStruct>(nullptr, *StructPath);
			if (!Struct) return FMCPToolResult::Error(TEXT("Table introuvable : ") + TablePath + TEXT(" (donner row_struct pour la créer)"));
			if (!Struct->IsChildOf(FTableRowBase::StaticStruct())) return FMCPToolResult::Error(TEXT("row_struct doit hériter de FTableRowBase"));
			if (!FPackageName::IsValidLongPackageName(FPackageName::ObjectPathToPackageName(TablePath))) return FMCPToolResult::Error(TEXT("Chemin de table invalide : ") + TablePath);
		}
		const TArray<TSharedPtr<FJsonValue>> BadValues = CheckValues(Text, bJson, Struct);
		if (BadValues.Num())
		{
			Data->SetArrayField(TEXT("problems"), BadValues);
			FMCPToolResult R = FMCPToolResult::Error(FString::Printf(TEXT("Import refusé : %d problème(s), la table n'a pas été modifiée (voir problems : ligne, colonne, valeur)"), BadValues.Num()));
			R.Data = Data; return R;
		}
		// Validation on a transient table: the real one is created or changed only if every value parses.
		UDataTable* Copy = Table ? DuplicateObject<UDataTable>(Table, GetTransientPackage()) : NewObject<UDataTable>(GetTransientPackage(), NAME_None, RF_Transient);
		Copy->ClearFlags(RF_Public | RF_Standalone); Copy->SetFlags(RF_Transient); Copy->RowStruct = Struct;
		const TArray<FString> Raw = bJson ? Copy->CreateTableFromJSONString(Text) : Copy->CreateTableFromCSVString(Text);
		Copy->MarkAsGarbage();
		// A column missing from the file only keeps its default value: a warning, not a refusal.
		TArray<FString> Blocking, Missing;
		for (const FString& M : Raw) (M.StartsWith(TEXT("Expected column")) ? Missing : Blocking).Add(M);
		if (Missing.Num()) Data->SetArrayField(TEXT("warnings"), Problems(Missing, Text, Struct));
		if (Blocking.Num())
		{
			Data->SetArrayField(TEXT("problems"), Problems(Blocking, Text, Struct));
			FMCPToolResult R = FMCPToolResult::Error(FString::Printf(TEXT("Import refusé : %d problème(s), la table n'a pas été modifiée (voir problems : ligne, colonne)"), Blocking.Num()));
			R.Data = Data; return R;
		}
		if (!Table)
		{
			const FString PackageName = FPackageName::ObjectPathToPackageName(TablePath);
			UPackage* Pkg = CreatePackage(*PackageName);
			Table = NewObject<UDataTable>(Pkg, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone | RF_Transactional);
			Table->RowStruct = Struct; FAssetRegistryModule::AssetCreated(Table); bCreated = true;
		}
		const int32 Before = bCreated ? 0 : Table->GetRowMap().Num();
		{
			FScopedTransaction Tx(FText::FromString(TEXT("AI DataTable import")));
			Table->Modify();
			const TArray<FString> Again = bJson ? Table->CreateTableFromJSONString(Text) : Table->CreateTableFromCSVString(Text);
			for (const FString& M : Again) if (!M.StartsWith(TEXT("Expected column"))) return FMCPToolResult::Error(TEXT("Import interrompu : ") + M);
		}
		Table->MarkPackageDirty();
		if (!SaveTable(Table, Error)) return FMCPToolResult::Error(Error);
		Data->SetNumberField(TEXT("rows_before"), Before); Data->SetNumberField(TEXT("rows_after"), Table->GetRowMap().Num());
		Data->SetBoolField(TEXT("created"), bCreated); Data->SetBoolField(TEXT("saved"), true);
		return FMCPToolResult::Success(FString::Printf(TEXT("Import réussi : %d ligne(s), table enregistrée"), Table->GetRowMap().Num()), Data);
	}
};
