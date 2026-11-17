// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/CrashReportParser.h"
#include "XmlFile.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace UnrealClaudeCrash
{
namespace
{
	// Observed with a real UE 5.7.4 CrashContext: FXmlNode::GetContent() folds the
	// line breaks of CallStack/PCallStack into spaces, so a 25-frame stack came back
	// as one "frame". Read the element's raw text from the already validated XML
	// (first occurrence inside RuntimeProperties) and decode the five XML entities.
	FString RawElement(const FString& Xml, const TCHAR* Tag)
	{
		const int32 Runtime = Xml.Find(TEXT("<RuntimeProperties>"));
		if (Runtime == INDEX_NONE) return FString();
		const FString Open = FString::Printf(TEXT("<%s>"), Tag), Close = FString::Printf(TEXT("</%s>"), Tag);
		const int32 Start = Xml.Find(Open, ESearchCase::CaseSensitive, ESearchDir::FromStart, Runtime);
		if (Start == INDEX_NONE) return FString();
		const int32 End = Xml.Find(Close, ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
		if (End == INDEX_NONE) return FString();
		FString Text = Xml.Mid(Start + Open.Len(), End - Start - Open.Len());
		Text.ReplaceInline(TEXT("&lt;"), TEXT("<")); Text.ReplaceInline(TEXT("&gt;"), TEXT(">"));
		Text.ReplaceInline(TEXT("&quot;"), TEXT("\"")); Text.ReplaceInline(TEXT("&apos;"), TEXT("'"));
		Text.ReplaceInline(TEXT("&amp;"), TEXT("&"));
		return Text;
	}
	TArray<TSharedPtr<FJsonValue>> Lines(const FString& Text)
	{
		TArray<FString> Raw; Text.ParseIntoArrayLines(Raw, true);
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& L : Raw)
		{
			const FString T = L.TrimStartAndEnd();
			if (!T.IsEmpty()) Out.Add(MakeShared<FJsonValueString>(T.Left(1024)));
			if (Out.Num() == 40) break;
		}
		return Out;
	}
}
TSharedPtr<FJsonObject> Parse(const FString& Xml, FString& Error)
{
	if (Xml.Len() > 4 * 1024 * 1024 || Xml.Contains(TEXT("<!DOCTYPE"), ESearchCase::IgnoreCase) || Xml.Contains(TEXT("<!ENTITY"), ESearchCase::IgnoreCase)) { Error = TEXT("Oversized or DTD/entity-containing crash context refused"); return nullptr; }
	FXmlFile File(Xml, EConstructMethod::ConstructFromBuffer);
	const FXmlNode* Root = File.GetRootNode();
	if (!File.IsValid() || !Root || Root->GetTag() != TEXT("FGenericCrashContext")) { Error = TEXT("Invalid Unreal crash XML"); return nullptr; }
	const FXmlNode* Runtime = Root->FindChildNode(TEXT("RuntimeProperties"));
	if (!Runtime) { Error = TEXT("Missing RuntimeProperties"); return nullptr; }
	const FXmlNode* Message = Runtime->FindChildNode(TEXT("ErrorMessage"));
	TArray<TSharedPtr<FJsonValue>> Frames = Lines(RawElement(Xml, TEXT("CallStack")));
	TArray<TSharedPtr<FJsonValue>> Portable = Lines(RawElement(Xml, TEXT("PCallStack")));
	if (Frames.IsEmpty()) Frames = Portable;
	if (!Message && Frames.IsEmpty()) { Error = TEXT("No crash message or call stack"); return nullptr; }
	auto O = MakeShared<FJsonObject>(); O->SetBoolField(TEXT("found"), true);
	O->SetStringField(TEXT("error_message"), Message ? RawElement(Xml, TEXT("ErrorMessage")).TrimStartAndEnd().Left(8192) : TEXT(""));
	O->SetArrayField(TEXT("frames"), Frames);
	// Module + base + offset lines; usable with matching symbols, no source line invented.
	O->SetArrayField(TEXT("portable_frames"), Portable);
	if (const FXmlNode* Type = Runtime->FindChildNode(TEXT("CrashType"))) O->SetStringField(TEXT("crash_type"), Type->GetContent().Left(64));
	if (const FXmlNode* Ensure = Runtime->FindChildNode(TEXT("IsEnsure"))) O->SetBoolField(TEXT("is_ensure"), Ensure->GetContent().Equals(TEXT("true"), ESearchCase::IgnoreCase));
	O->SetStringField(TEXT("omitted"), TEXT("Minidumps, user/machine IDs, command line and environment are not returned")); return O;
}
TSharedPtr<FJsonObject> Last(FString& Error)
{
	const FString Root = FPaths::ProjectSavedDir() / TEXT("Crashes");
	TArray<FString> Directories; IFileManager::Get().FindFiles(Directories, *(Root / TEXT("*")), false, true);
	TArray<FString> Candidates = {Root / TEXT("CrashContext.runtime-xml")};
	for (const FString& D : Directories) Candidates.Add(Root / D / TEXT("CrashContext.runtime-xml"));
	FString Latest; FDateTime Time = FDateTime::MinValue();
	for (const FString& C : Candidates) if (IFileManager::Get().FileExists(*C) && IFileManager::Get().GetTimeStamp(*C) > Time) { Latest = C; Time = IFileManager::Get().GetTimeStamp(*C); }
	if (Latest.IsEmpty()) { auto O = MakeShared<FJsonObject>(); O->SetBoolField(TEXT("found"), false); return O; }
	if (IFileManager::Get().FileSize(*Latest) > 4 * 1024 * 1024) { Error = TEXT("Crash context exceeds 4 MiB"); return nullptr; }
	FString Xml; if (!FFileHelper::LoadFileToString(Xml, *Latest)) { Error = TEXT("Cannot read crash context"); return nullptr; }
	auto O = Parse(Xml, Error); if (O) O->SetStringField(TEXT("report"), FPaths::ConvertRelativePathToFull(Latest)); return O;
}
}
