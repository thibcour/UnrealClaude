// Copyright Natali Caggiano. MIT license; fork additions.
#include "LogBufferService.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeLock.h"
#include "Dom/JsonValue.h"

FLogBufferService::FLogBufferService(int32 Capacity, bool bRegisterWithGlobalLog)
{
	Entries.SetNum(FMath::Clamp(Capacity, 16, 4096));
	SessionId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
	if (bRegisterWithGlobalLog && GLog)
	{
		GLog->AddOutputDevice(this);
		bRegistered = true;
	}
}

FLogBufferService::~FLogBufferService()
{
	if (bRegistered && GLog) GLog->RemoveOutputDevice(this);
}

void FLogBufferService::Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category)
{
	if (Verbosity == ELogVerbosity::SetColor) return;
	FScopeLock Lock(&Mutex);
	FEntry& Entry = Entries[(Next - 1) % Entries.Num()];
	Entry.Cursor = Next++;
	Entry.Timestamp = FDateTime::UtcNow().ToIso8601();
	Entry.Category = Category.ToString();
	Entry.Message = Text ? FString(Text) : FString();
	Entry.bTruncated = Entry.Message.Len() > 8192;
	if (Entry.bTruncated) Entry.Message.LeftInline(8192);
	Entry.Verbosity = Verbosity;
}

TSharedPtr<FJsonObject> FLogBufferService::Read(uint64 After, int32 Limit, const FString& Filter,
	const FString& Session, FString& Error) const
{
	if (!Session.IsEmpty() && Session != SessionId)
	{ Error = TEXT("Log session changed; request again without session_id and cursor"); return nullptr; }
	TArray<FEntry> Selected;
	uint64 Oldest, Cursor = After;
	bool bDropped;
	{
		FScopeLock Lock(&Mutex);
		if (After >= Next) { Error = TEXT("Cursor is ahead of this log session"); return nullptr; }
		Oldest = Next > static_cast<uint64>(Entries.Num()) ? Next - Entries.Num() : 1;
		bDropped = After + 1 < Oldest;
		for (uint64 Index = FMath::Max(After + 1, Oldest); Index < Next; ++Index)
		{
			const FEntry& Entry = Entries[(Index - 1) % Entries.Num()];
			Cursor = Index;
			if (Filter.IsEmpty() || Entry.Message.Contains(Filter) || Entry.Category.Contains(Filter)) Selected.Add(Entry);
			if (Selected.Num() >= FMath::Clamp(Limit, 1, 1000)) break;
		}
	}
	TArray<TSharedPtr<FJsonValue>> Rows;
	for (const FEntry& Entry : Selected)
	{
		TSharedPtr<FJsonObject> Row = MakeShared<FJsonObject>();
		Row->SetNumberField(TEXT("cursor"), Entry.Cursor);
		Row->SetStringField(TEXT("timestamp_utc"), Entry.Timestamp);
		Row->SetStringField(TEXT("category"), Entry.Category);
		Row->SetNumberField(TEXT("verbosity"), static_cast<int32>(Entry.Verbosity));
		Row->SetStringField(TEXT("message"), Entry.Message);
		Row->SetBoolField(TEXT("truncated"), Entry.bTruncated);
		Rows.Add(MakeShared<FJsonValueObject>(Row));
	}
	TSharedPtr<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetStringField(TEXT("session_id"), SessionId);
	Result->SetNumberField(TEXT("next_cursor"), Cursor);
	Result->SetNumberField(TEXT("first_available_cursor"), Oldest);
	Result->SetBoolField(TEXT("dropped_before_cursor"), bDropped);
	Result->SetArrayField(TEXT("entries"), Rows);
	Result->SetStringField(TEXT("scope"), TEXT("Bounded in-memory engine log buffer; keep session_id and next_cursor for the next poll. get_output_log remains available for disk logs."));
	return Result;
}
