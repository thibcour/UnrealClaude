// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/TextExportCommon.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UnrealType.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"

namespace UnrealClaudeText
{
namespace
{
	using FWriter = TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>;
	void Value(const TSharedPtr<FJsonValue>& V, const TSharedRef<FWriter>& W)
	{
		if (!V.IsValid()) { W->WriteNull(); return; }
		switch (V->Type)
		{
		case EJson::Object:
		{
			W->WriteObjectStart();
			// UE 5.8 stores JSON keys as UE::FSharedString (FString in 5.7); copy each key
			// as FString with its value so ordering and lookup work in both versions.
			TArray<TPair<FString, TSharedPtr<FJsonValue>>> Entries;
			for (const auto& Pair : V->AsObject()->Values) Entries.Emplace(FString(*Pair.Key), Pair.Value);
			Entries.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
			for (const auto& Entry : Entries) { W->WriteIdentifierPrefix(Entry.Key); Value(Entry.Value, W); }
			W->WriteObjectEnd(); break;
		}
		case EJson::Array:
			W->WriteArrayStart(); for (const auto& E : V->AsArray()) Value(E, W); W->WriteArrayEnd(); break;
		case EJson::String: W->WriteValue(V->AsString()); break;
		case EJson::Number: W->WriteValue(V->AsNumber()); break;
		case EJson::Boolean: W->WriteValue(V->AsBool()); break;
		default: W->WriteNull(); break;
		}
	}
	FString Key(const TSharedPtr<FJsonValue>& V)
	{
		FString Out; auto W = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
		Value(V, W); W->Close(); return Out;
	}
	TSharedPtr<FJsonValue> Omitted(const FString& Reason)
	{
		auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("omitted"), Reason);
		return MakeShared<FJsonValueObject>(O);
	}
	TSharedPtr<FJsonValue> Property(const FProperty* P, const void* Address, UObject* Owner, int32 Depth)
	{
		if (Depth > 8) return Omitted(TEXT("reflection depth exceeds 8"));
		if (const auto* A = CastField<FArrayProperty>(P))
		{
			FScriptArrayHelper H(A, Address); if (H.Num() > 10000) return Omitted(TEXT("array exceeds 10000 elements"));
			TArray<TSharedPtr<FJsonValue>> Items;
			for (int32 I = 0; I < H.Num(); ++I) Items.Add(Property(A->Inner, H.GetRawPtr(I), Owner, Depth + 1));
			return MakeShared<FJsonValueArray>(Items);
		}
		if (const auto* M = CastField<FMapProperty>(P))
		{
			FScriptMapHelper H(M, Address); if (H.Num() > 10000) return Omitted(TEXT("map exceeds 10000 entries"));
			TArray<TSharedPtr<FJsonValue>> Items;
			for (int32 I = 0; I < H.GetMaxIndex(); ++I) if (H.IsValidIndex(I))
			{
				auto Entry = MakeShared<FJsonObject>();
				Entry->SetField(TEXT("key"), Property(M->KeyProp, H.GetKeyPtr(I), Owner, Depth + 1));
				Entry->SetField(TEXT("value"), Property(M->ValueProp, H.GetValuePtr(I), Owner, Depth + 1));
				Items.Add(MakeShared<FJsonValueObject>(Entry));
			}
			Items.Sort([](const auto& A, const auto& B) { return Key(A) < Key(B); });
			return MakeShared<FJsonValueArray>(Items);
		}
		if (const auto* S = CastField<FSetProperty>(P))
		{
			FScriptSetHelper H(S, Address); if (H.Num() > 10000) return Omitted(TEXT("set exceeds 10000 entries"));
			TArray<TSharedPtr<FJsonValue>> Items;
			for (int32 I = 0; I < H.GetMaxIndex(); ++I) if (H.IsValidIndex(I)) Items.Add(Property(S->ElementProp, H.GetElementPtr(I), Owner, Depth + 1));
			Items.Sort([](const auto& A, const auto& B) { return Key(A) < Key(B); });
			return MakeShared<FJsonValueArray>(Items);
		}
		if (const auto* S = CastField<FStructProperty>(P))
		{
			auto Fields = MakeShared<FJsonObject>();
			for (TFieldIterator<FProperty> It(S->Struct); It; ++It)
				if (!It->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated | CPF_SkipSerialization))
				{
					if (It->ArrayDim == 1) Fields->SetField(It->GetName(), Property(*It, It->ContainerPtrToValuePtr<void>(Address), Owner, Depth + 1));
					else
					{
						TArray<TSharedPtr<FJsonValue>> Entries;
						for (int32 I = 0; I < It->ArrayDim; ++I) Entries.Add(Property(*It, It->ContainerPtrToValuePtr<void>(Address,I), Owner, Depth + 1));
						Fields->SetArrayField(It->GetName(), Entries);
					}
				}
			// Native structs may serialize text while exposing no reflected fields.
			if (!Fields->Values.IsEmpty()) return MakeShared<FJsonValueObject>(Fields);
		}
		FString Text; P->ExportTextItem_Direct(Text, Address, nullptr, Owner, PPF_None);
		if (Text.Len() > 65536) return Omitted(TEXT("property text exceeds 65536 characters"));
		return MakeShared<FJsonValueString>(Text);
	}
}

FString Canonical(const TSharedRef<FJsonObject>& Object)
{
	return Key(MakeShared<FJsonValueObject>(Object)) + TEXT("\n");
}

TSharedRef<FJsonObject> Properties(const UObject* Object)
{
	auto Result = MakeShared<FJsonObject>(); if (!Object) return Result;
	for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
	{
		const FProperty* P = *It;
		if (P->HasAnyPropertyFlags(CPF_Transient | CPF_DuplicateTransient | CPF_Deprecated | CPF_SkipSerialization)) continue;
		if (P->ArrayDim == 1) Result->SetField(P->GetName(), Property(P, P->ContainerPtrToValuePtr<void>(Object), const_cast<UObject*>(Object), 0));
		else
		{
			TArray<TSharedPtr<FJsonValue>> Items;
			for (int32 I = 0; I < P->ArrayDim; ++I) Items.Add(Property(P, P->ContainerPtrToValuePtr<void>(Object, I), const_cast<UObject*>(Object), 0));
			Result->SetArrayField(P->GetName(), Items);
		}
	}
	return Result;
}

bool ProjectFile(const FString& PackageName, FString& Absolute, FString& Relative, FString& Error, bool bAllowUnsaved, bool bMap)
{
	if (!FPackageName::IsValidLongPackageName(PackageName)) { Error = TEXT("A valid mounted package name is required"); return false; }
	if (!FPackageName::DoesPackageExist(PackageName, &Absolute))
	{
		if (!bAllowUnsaved || !FPackageName::TryConvertLongPackageNameToFilename(PackageName, Absolute, bMap ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension()))
		{ Error = TEXT("No existing package file; save the asset first"); return false; }
	}
	Absolute = FPaths::ConvertRelativePathToFull(Absolute); FPaths::NormalizeFilename(Absolute);
	FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()); FPaths::NormalizeDirectoryName(Root); Root += TEXT("/");
	if (!Absolute.StartsWith(Root)) { Error = TEXT("Package is outside the project"); return false; }
	Relative = Absolute.Mid(Root.Len()); return true;
}

bool HashFile(const FString& Filename, FString& Hash, FString& Error)
{
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Filename));
	if (!Reader) { Error = TEXT("Cannot open package for hashing"); return false; }
	FSHA1 SHA; TArray<uint8> Buffer; Buffer.SetNumUninitialized(1024 * 1024);
	while (Reader->Tell() < Reader->TotalSize())
	{
		const int64 N = FMath::Min<int64>(Buffer.Num(), Reader->TotalSize() - Reader->Tell());
		Reader->Serialize(Buffer.GetData(), N);
		if (Reader->IsError()) { Error = TEXT("Package read failed"); return false; }
		SHA.Update(Buffer.GetData(), N);
	}
	SHA.Final(); uint8 Bytes[FSHA1::DigestSize]; SHA.GetHash(Bytes); Hash = BytesToHex(Bytes, UE_ARRAY_COUNT(Bytes)).ToLower(); return true;
}

bool Write(const FString& Filename, const TSharedRef<FJsonObject>& Object, FString& Error)
{
	const FString Text = Canonical(Object);
	FTCHARToUTF8 Encoded(*Text);
	if (Encoded.Length() > 16 * 1024 * 1024) { Error = TEXT("Export exceeds 16 MiB UTF-8; split or reduce the asset"); return false; }
	FString Existing;
	if (FFileHelper::LoadFileToString(Existing, *Filename) && Existing == Text) return true;
	if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)) { Error = TEXT("Cannot create text-export directory"); return false; }
	const FString Temp = Filename + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(Text, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { Error = TEXT("Cannot write temporary export"); return false; }
	if (!IFileManager::Get().Move(*Filename, *Temp, true, false, false, true))
	{
		IFileManager::Get().Delete(*Temp); Error = TEXT("Cannot replace export; check file permissions and source control"); return false;
	}
	return true;
}
}
