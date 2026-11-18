// Copyright Natali Caggiano. MIT license; fork tests (lot 15).
// Pure parts of the shared performance core: bottleneck rule, comparison verdicts,
// quality names and camera path.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Verification/BenchmarkService.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
using namespace UCPERF_NAMESPACE;

namespace
{
TArray<FPerfFrame> Frames(double Frame, double Game, double Render, double Gpu, int32 Runs = 3, double Jitter = 0)
{
	TArray<FPerfFrame> Out;
	for (int32 Run = 0; Run < Runs; ++Run)
		for (int32 I = 0; I < 100; ++I)
		{
			FPerfFrame F; F.Run = Run; F.FrameMs = Frame + Jitter * Run; F.GameMs = Game; F.RenderMs = Render; F.GpuMs = Gpu; Out.Add(F);
		}
	return Out;
}
TSharedRef<FJsonObject> Report(const TArray<FPerfFrame>& F, double CapHz = 0)
{
	auto R = MakeShared<FJsonObject>(); SetFrameCap(R, CapHz, TEXT("test")); FillReport(R, F, 3, 1, nullptr); return R;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerfLimiterTest, "UnrealClaude.Performance.Limiter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FPerfLimiterTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("GPU-bound"), Report(Frames(10, 3, 4, 9.5))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("gpu")));
	TestEqual(TEXT("Game-bound"), Report(Frames(10, 9, 4, 3))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("game")));
	TestEqual(TEXT("Render-bound"), Report(Frames(10, 3, 9, 3))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("render")));
	TestEqual(TEXT("Frame cap at 120 Hz"), Report(Frames(8.40, 7.2, 2, 3), 120)->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("frame_cap")));
	TestEqual(TEXT("Busy thread near the cap wins over the cap"), Report(Frames(8.40, 8.0, 2, 3), 120)->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("game")));
	TestEqual(TEXT("GPU far longer than the frame (Intel, editor) = unknown"), Report(Frames(9, 8.9, 2.5, 107))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("unknown")));
	TestEqual(TEXT("GPU near the frame wins over a waiting render thread"), Report(Frames(4.3, 1, 4.2, 4.0))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("gpu")));
	TestEqual(TEXT("Nothing busy and no cap = unknown"), Report(Frames(10, 2, 2, 2))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("code")), FString(TEXT("unknown")));
	TestTrue(TEXT("The line states the rule inputs"), Report(Frames(10, 3, 4, 9.5))->GetObjectField(TEXT("limited_by"))->GetStringField(TEXT("line")).Contains(TEXT("carte graphique")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerfCompareTest, "UnrealClaude.Performance.Compare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FPerfCompareTest::RunTest(const FString& Parameters)
{
	// Same scene, runs spread by 0.05 ms: a 0.02 ms difference is within the noise
	// (no target = editor floor, 3 %: 4.65 ms -> 0.14 ms).
	const auto A = Report(Frames(4.60, 1.3, 4.5, 4.0, 3, 0.05)), B = Report(Frames(4.62, 1.3, 4.5, 4.0, 3, 0.05));
	TestEqual(TEXT("Same scene: within noise"), Compare(A, B)->GetStringField(TEXT("verdict")), FString(TEXT("dans le bruit")));
	// +0.25 ms (5 %) is above both the run spread and the 3 % floor: slower; reverse: faster.
	const auto C = Report(Frames(4.85, 1.3, 4.8, 4.2, 3, 0.05));
	TestEqual(TEXT("Heavier scene: slower"), Compare(A, C)->GetStringField(TEXT("verdict")), FString(TEXT("plus lent")));
	TestEqual(TEXT("Reverse: faster"), Compare(C, A)->GetStringField(TEXT("verdict")), FString(TEXT("plus rapide")));
	// Packaged game floor is 1 %: +0.10 ms on 4.65 ms (2 %) is real between two packages, not in the editor.
	const auto PA = Report(Frames(4.60, 1.3, 4.5, 4.0, 3, 0.01)), PB = Report(Frames(4.70, 1.3, 4.6, 4.1, 3, 0.01));
	PA->SetStringField(TEXT("target"), TEXT("package")); PB->SetStringField(TEXT("target"), TEXT("package"));
	TestEqual(TEXT("Package: 2 % is slower"), Compare(PA, PB)->GetStringField(TEXT("verdict")), FString(TEXT("plus lent")));
	PB->SetStringField(TEXT("target"), TEXT("editor"));
	TestEqual(TEXT("Editor involved: 2 % is within the 3 % floor"), Compare(PA, PB)->GetStringField(TEXT("verdict")), FString(TEXT("dans le bruit")));
	// Fewer than 3 runs: never a firm verdict.
	auto One = MakeShared<FJsonObject>(); FillReport(One, Frames(4.85, 1.3, 4.8, 4.2, 1), 1, 1, nullptr);
	TestEqual(TEXT("One run: inconclusive"), Compare(A, One)->GetStringField(TEXT("verdict")), FString(TEXT("non concluant")));
	// Different conditions are reported.
	A->SetStringField(TEXT("target"), TEXT("editor")); C->SetStringField(TEXT("target"), TEXT("package"));
	TestTrue(TEXT("Different targets produce a warning"), Compare(A, C)->GetArrayField(TEXT("warnings")).Num() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPerfInputsTest, "UnrealClaude.Performance.Inputs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FPerfInputsTest::RunTest(const FString& Parameters)
{
	int32 L = -1;
	TestTrue(TEXT("bas"), QualityLevel(TEXT("bas"), L) && L == 0); TestTrue(TEXT("Épique accent"), QualityLevel(TEXT("épique"), L) && L == 3);
	TestTrue(TEXT("English names"), QualityLevel(TEXT("High"), L) && L == 2); TestFalse(TEXT("Unknown name"), QualityLevel(TEXT("ultra"), L));
	FCameraPath Path; FString Error; TArray<TSharedPtr<FJsonValue>> Points;
	FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(TEXT("[{\"position\":[0,0,0],\"target\":[100,0,0]},{\"position\":{\"x\":100,\"y\":0,\"z\":0},\"target\":[200,0,0]},{\"position\":[100,100,0],\"target\":[0,0,0]}]")), Points);
	TestTrue(TEXT("Path parses arrays and {x,y,z}"), Path.Parse(Points, Error));
	FVector Pos; FRotator Rot; int32 Seg;
	Path.Evaluate(0.25, Pos, Rot, Seg); TestEqual(TEXT("Quarter way: middle of segment 1"), Seg, 0); TestTrue(TEXT("Position interpolated"), Pos.Equals(FVector(50, 0, 0), 0.01));
	Path.Evaluate(1.0, Pos, Rot, Seg); TestEqual(TEXT("End: last segment"), Seg, 1); TestTrue(TEXT("End position"), Pos.Equals(FVector(100, 100, 0), 0.01));
	TArray<TSharedPtr<FJsonValue>> Bad; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(TEXT("[{\"position\":[0,0,0],\"target\":[0,0,0]},{\"position\":[1,0,0],\"target\":[2,0,0]}]")), Bad);
	TestFalse(TEXT("Position equal to target is refused"), Path.Parse(Bad, Error));
	return true;
}
#endif
