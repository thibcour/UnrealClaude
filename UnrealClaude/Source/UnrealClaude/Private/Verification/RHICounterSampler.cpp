// Copyright Natali Caggiano. MIT license; fork additions.
#include "Verification/RHICounterSampler.h"
#include "Stats/StatsCommand.h"
#include "Stats/StatsData.h"
#include "Misc/CoreDelegates.h"
#include "UnrealClient.h"

FRHICounterSampler::~FRHICounterSampler() { Stop(); }
void FRHICounterSampler::Check(const TCHAR* Name, bool& Current, bool& Others)
{
    if (FCString::Stricmp(Name,TEXT("RHI")) != 0) return;
    if (bCommandScope.Load()) Current |= bEnabled.Load(); else Others |= bEnabled.Load();
}
void FRHICounterSampler::Enable(const TCHAR* Name)
{ if (bCommandScope.Load() && FCString::Stricmp(Name,TEXT("RHI")) == 0) bEnabled.Store(true); }
void FRHICounterSampler::Disable(const TCHAR* Name)
{ if (bCommandScope.Load() && FCString::Stricmp(Name,TEXT("RHI")) == 0) bEnabled.Store(false); }
void FRHICounterSampler::Command(const TCHAR* Text)
{
    // A fixed internal stats command, with no caller-supplied console text.
    // Do not toggle a real viewport's enabled-stat list. Wait only for the stats
    // command, never flush the renderer on every measured frame.
    TGuardValue<FCommonViewportClient*> Context(GStatProcessingViewportClient,nullptr);
    bCommandScope.Store(true);
    UE::Stats::DirectStatsCommand(Text,true);
    bCommandScope.Store(false);
}
void FRHICounterSampler::Start()
{
    check(IsInGameThread()); Stop(); bExisting=false; Reason.Empty();
#if STATS
    const auto* Data=FLatestGameThreadStatsData::Get().Latest;
    bPreviousDisplay=Data && Data->bRenderStats;
    if (Data && !Data->GroupNames.IsEmpty())
    {
        bExisting=Data->GroupNames.Contains(FName(TEXT("STATGROUP_RHI")));
        Reason=bExisting ? TEXT("Existing RHI HUD aggregates; its history window is unchanged and may exceed one frame") :
            TEXT("Other HUD stat groups are active; RHI was not enabled because the history window is global. Enable stat RHI before measuring or close those groups");
        return;
    }
    if (!FStatGroupGameThreadNotifier::Get().StatGroupNames.Contains(FName(TEXT("STATGROUP_RHI"))))
    { Reason=TEXT("The RHI stat group has not been registered in this build"); return; }
    CheckHandle=FCoreDelegates::StatCheckEnabled.AddRaw(this,&FRHICounterSampler::Check);
    EnabledHandle=FCoreDelegates::StatEnabled.AddRaw(this,&FRHICounterSampler::Enable);
    DisabledHandle=FCoreDelegates::StatDisabled.AddRaw(this,&FRHICounterSampler::Disable);
    bOwnGroup=true;
    Command(TEXT("stat RHI -nodisplay maxhistoryframes=1"));
    Reason=TEXT("RHI counter HUD aggregates over one engine stats frame, sampled on the game thread. Includes editor/other render work, all counted passes, and CPU-known RHI draws; indirect/Nanite GPU-generated geometry may not be fully counted. Asynchronous, not paired with individual wall/GPU samples");
#else
    Reason=TEXT("STATS is disabled in this engine build");
#endif
}
void FRHICounterSampler::Stop()
{
#if STATS
    if (bOwnGroup)
    {
        // The virtual consumer is independent of the PIE viewport lifetime.
        // Other RHI consumers are reported through Others and remain enabled.
        if (bEnabled.Load())
        {
            const auto* Data=FLatestGameThreadStatsData::Get().Latest;
            const bool bOtherGroups=Data && Data->GroupNames.ContainsByPredicate([](FName Name){return Name != FName(TEXT("STATGROUP_RHI"));});
            const bool bDisplay=bOtherGroups ? Data->bRenderStats : bPreviousDisplay;
            Command(bDisplay ? TEXT("stat RHI") : TEXT("stat RHI -nodisplay"));
        }
        FCoreDelegates::StatCheckEnabled.Remove(CheckHandle);
        FCoreDelegates::StatEnabled.Remove(EnabledHandle);
        FCoreDelegates::StatDisabled.Remove(DisabledHandle);
        bEnabled.Store(false); bOwnGroup=false;
    }
#endif
}
bool FRHICounterSampler::Sample(FRHICounterSample& Out) const
{
    check(IsInGameThread());
    Out=FRHICounterSample();
#if STATS
    if (!bOwnGroup && !bExisting) return false;
    const auto* Data=FLatestGameThreadStatsData::Get().Latest;
    if (!Data) return false;
    // Stat names differ by engine (read in RHIStats.h): 5.7.4 publishes
    // STAT_RHITriangles and STAT_RHIDrawPrimitiveCalls; 5.8.4 publishes STAT_RHIDraws
    // and STAT_RHIPrimitives, whose RHI_DRAW_CALL_STATS ignores the primitive type
    // (triangles, lines and points together). A primitive is never reported as a triangle.
    static const FName Triangles57(TEXT("STAT_RHITriangles")), Draws57(TEXT("STAT_RHIDrawPrimitiveCalls"));
    static const FName Draws58(TEXT("STAT_RHIDraws")), Primitives58(TEXT("STAT_RHIPrimitives"));
    // GetStatData indexes FlatAggregate only. RHI counters live in
    // CountersAggregate; this matches the engine's stats HUD implementation.
    for (int32 I=0; I<Data->ActiveStatGroups.Num(); ++I)
    {
        if (!Data->GroupNames.IsValidIndex(I) || Data->GroupNames[I] != FName(TEXT("STATGROUP_RHI"))) continue;
        for (const FComplexStatMessage& M : Data->ActiveStatGroups[I].CountersAggregate)
        {
            const FName Name=M.GetShortName();
            const bool bT=Name==Triangles57, bD=Name==Draws57 || Name==Draws58, bP=Name==Primitives58;
            if (!bT && !bD && !bP) continue;
            double Value;
            const auto Type=M.NameAndInfo.GetField<EStatDataType>();
            if (Type==EStatDataType::ST_int64) Value=static_cast<double>(M.GetValue_int64(EComplexStatField::IncAve));
            else if (Type==EStatDataType::ST_double) Value=M.GetValue_double(EComplexStatField::IncAve);
            else continue;
            if (!FMath::IsFinite(Value) || Value<0) continue;
            if (bT) {Out.Triangles=Value;Out.bTriangles=true;}
            else if (bD) {Out.DrawCalls=Value;Out.bDrawCalls=true;}
            else {Out.Primitives=Value;Out.bPrimitives=true;}
        }
    }
    return Out.bTriangles || Out.bDrawCalls || Out.bPrimitives;
#else
    return false;
#endif
}
FString FRHICounterSampler::Coverage() const { return Reason; }
