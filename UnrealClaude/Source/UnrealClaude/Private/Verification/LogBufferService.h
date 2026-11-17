// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"
#include "Misc/OutputDevice.h"
#include "Dom/JsonObject.h"

class FLogBufferService : public FOutputDevice
{
public:
	explicit FLogBufferService(int32 Capacity = 4096, bool bRegisterWithGlobalLog = true);
	virtual ~FLogBufferService() override;
	virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category) override;
	virtual bool CanBeUsedOnAnyThread() const override { return true; }
	virtual bool CanBeUsedOnMultipleThreads() const override { return true; }
	TSharedPtr<FJsonObject> Read(uint64 After, int32 Limit, const FString& Filter, const FString& Session, FString& Error) const;
private:
	struct FEntry
	{
		uint64 Cursor = 0;
		FString Timestamp, Category, Message;
		ELogVerbosity::Type Verbosity = ELogVerbosity::Log;
		bool bTruncated = false;
	};
	mutable FCriticalSection Mutex;
	TArray<FEntry> Entries;
	uint64 Next = 1;
	FString SessionId;
	bool bRegistered = false;
};
