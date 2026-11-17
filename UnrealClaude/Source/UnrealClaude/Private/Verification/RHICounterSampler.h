// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once
#include "CoreMinimal.h"

// One game-thread snapshot; each counter says whether this engine published it.
struct FRHICounterSample
{
    double Triangles=0, DrawCalls=0, Primitives=0;
    bool bTriangles=false, bDrawCalls=false, bPrimitives=false;
};

// Reads the public game-thread HUD snapshot, never live render/RHI globals.
// Owns a virtual stat consumer, so it can release its RHI group even if PIE dies.
class FRHICounterSampler
{
public:
    ~FRHICounterSampler();
    void Start();
    void Stop();
    bool Sample(FRHICounterSample& Out) const;
    FString Coverage() const;
private:
    void Check(const TCHAR* Name, bool& Current, bool& Others);
    void Enable(const TCHAR* Name);
    void Disable(const TCHAR* Name);
    void Command(const TCHAR* Text);
    FDelegateHandle CheckHandle, EnabledHandle, DisabledHandle;
    TAtomic<bool> bCommandScope{false}, bEnabled{false};
    bool bOwnGroup=false, bExisting=false, bPreviousDisplay=false;
    FString Reason;
};
