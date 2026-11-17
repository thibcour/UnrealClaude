// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/CaptureBoardService.h"
#include "Verification/BenchmarkService.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformTime.h"
#include "Components/SceneCaptureComponent2D.h"
#include "UObject/UObjectIterator.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBenchmarkStatisticsTest, "UnrealClaude.Performance.Percentiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBenchmarkStatisticsTest::RunTest(const FString& Parameters)
{
	TArray<double> Values; for (int32 I = 100; I > 0; --I) Values.Add(I);
	auto O = FBenchmarkService::Statistics(Values);
	TestTrue(TEXT("Median"), FMath::IsNearlyEqual(O->GetNumberField(TEXT("median")),50.5));
	TestTrue(TEXT("95th percentile"), FMath::IsNearlyEqual(O->GetNumberField(TEXT("p95")),95.05));
	TestTrue(TEXT("99th percentile"), FMath::IsNearlyEqual(O->GetNumberField(TEXT("p99")),99.01));
	TestEqual(TEXT("Worst"),O->GetNumberField(TEXT("worst")),100.0);
	TestFalse(TEXT("No samples means unavailable, never a fabricated zero"),FBenchmarkService::Statistics({})->GetBoolField(TEXT("available"))); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaptureInputTest, "UnrealClaude.Capture.InputContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCaptureInputTest::RunTest(const FString& Parameters)
{
	auto P = MakeShared<FJsonObject>(); auto View = MakeShared<FJsonObject>();
	View->SetArrayField(TEXT("position"), {MakeShared<FJsonValueNumber>(10),MakeShared<FJsonValueNumber>(10),MakeShared<FJsonValueNumber>(10)});
	View->SetArrayField(TEXT("target"), {MakeShared<FJsonValueNumber>(0),MakeShared<FJsonValueNumber>(0),MakeShared<FJsonValueNumber>(0)});
	P->SetArrayField(TEXT("views"), {MakeShared<FJsonValueObject>(View)}); FString Error;
	TestTrue(TEXT("Known camera valid"),FCaptureBoardService::Validate(P,Error));
	P->SetNumberField(TEXT("width"),4097); TestFalse(TEXT("Excessive allocation refused"),FCaptureBoardService::Validate(P,Error));
	P->SetNumberField(TEXT("width"),640); View->SetNumberField(TEXT("fov"),180); TestFalse(TEXT("Invalid FOV refused"),FCaptureBoardService::Validate(P,Error)); return true;
}
namespace
{
int32 RegisteredCaptures()
{
	int32 Count = 0; for (TObjectIterator<USceneCaptureComponent2D> It; It; ++It) if (It->IsRegistered()) ++Count; return Count;
}
class FBoardSmokeCommand : public IAutomationLatentCommand
{
	TSharedRef<FCaptureBoardService> Service; FAutomationTestBase* Test; FString Id; int32 Before; double Deadline;
public:
	FBoardSmokeCommand(TSharedRef<FCaptureBoardService> In, FAutomationTestBase* T, const FString& Request, int32 Prior)
		: Service(In),Test(T),Id(Request),Before(Prior),Deadline(FPlatformTime::Seconds()+190) {}
	virtual bool Update() override
	{
		FString Error; auto O = Service->Status(Id,Error);
		if (!O) { Test->AddError(Error); return true; }
		if (!O->GetBoolField(TEXT("completed")))
		{
			if (FPlatformTime::Seconds() < Deadline) return false;
			Service->Cancel(Id,Error); Test->AddError(TEXT("Board smoke test timed out")); return true;
		}
		Test->TestTrue(TEXT("Board succeeded"),O->GetBoolField(TEXT("passed")));
		const TArray<TSharedPtr<FJsonValue>>* Images = nullptr;
		if (O->TryGetArrayField(TEXT("images"),Images))
		{
			Test->TestEqual(TEXT("Two board images"),Images->Num(),2);
			for (const auto& Image : *Images)
			{
				TArray<uint8> Data; const auto File = Image->AsObject()->GetStringField(TEXT("file"));
				if (!FFileHelper::LoadFileToArray(Data,*File) || Data.Num() < 24) { Test->AddError(TEXT("PNG missing or truncated")); continue; }
				auto U32 = [&](int32 I) { return (uint32(Data[I])<<24)|(uint32(Data[I+1])<<16)|(uint32(Data[I+2])<<8)|Data[I+3]; };
				Test->TestEqual(TEXT("PNG signature"),Data[0],uint8(137)); Test->TestEqual(TEXT("PNG width"),U32(16),uint32(640)); Test->TestEqual(TEXT("PNG height"),U32(20),uint32(360));
			}
		}
		else Test->AddError(TEXT("No board images returned"));
		Test->TestEqual(TEXT("Temporary capture components unregistered"),RegisteredCaptures(),Before); return true;
	}
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaptureRenderSmokeTest, "UnrealClaude.Capture.RenderSmoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FCaptureRenderSmokeTest::RunTest(const FString& Parameters)
{
	const int32 Before = RegisteredCaptures(); auto Service = MakeShared<FCaptureBoardService>(MakeShared<FVerificationActivity>());
	auto P = MakeShared<FJsonObject>(); P->SetNumberField(TEXT("width"),640); P->SetNumberField(TEXT("height"),360); P->SetNumberField(TEXT("warmup_frames"),2);
	TArray<TSharedPtr<FJsonValue>> Views;
	for (int32 Sign : {1,-1})
	{
		auto V = MakeShared<FJsonObject>(); V->SetArrayField(TEXT("position"), {MakeShared<FJsonValueNumber>(Sign*500),MakeShared<FJsonValueNumber>(300),MakeShared<FJsonValueNumber>(200)});
		V->SetArrayField(TEXT("target"), {MakeShared<FJsonValueNumber>(0),MakeShared<FJsonValueNumber>(0),MakeShared<FJsonValueNumber>(0)}); Views.Add(MakeShared<FJsonValueObject>(V));
	}
	P->SetArrayField(TEXT("views"),Views); FString Error; auto O = Service->Start(P,Error);
	if (!O) { AddError(Error); return false; }
	ADD_LATENT_AUTOMATION_COMMAND(FBoardSmokeCommand(Service,this,O->GetStringField(TEXT("request_id")),Before)); return true;
}
#endif
