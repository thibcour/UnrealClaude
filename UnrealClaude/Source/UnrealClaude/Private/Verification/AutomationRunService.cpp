// Copyright Natali Caggiano. MIT license; fork additions.
#include "AutomationRunService.h"
#include "IAutomationControllerModule.h"
#include "Editor.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/FilterCollection.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"

FAutomationRunService::FAutomationRunService(TSharedRef<FVerificationActivity> InActivity) : Activity(InActivity)
{
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FAutomationRunService::Tick));
}

FAutomationRunService::~FAutomationRunService()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	if (Controller.IsValid())
	{
		Controller->OnTestsRefreshed().Remove(RefreshedHandle);
		Controller->OnTestsComplete().Remove(CompleteHandle);
		if (Activity->bAutomationBusy) Finish(TEXT("cancelled"), TEXT("Verification service is shutting down"), true);
	}
}

TSharedPtr<FJsonObject> FAutomationRunService::Start(const FString& InPrefix, const TArray<FString>& InExpected,
	double TimeoutSeconds, FString& OutError)
{
	if (!IsInGameThread() || !GEditor) { OutError = TEXT("Automation requires the editor game thread"); return nullptr; }
	if (Activity->bAutomationBusy || Activity->bPIELifecycleBusy || Activity->bRenderMeasurementBusy || GEditor->PlayWorld)
	{ OutError = TEXT("Editor is busy with verification or PIE"); return nullptr; }
	if (InPrefix.IsEmpty() || InPrefix.Len() > 512 || InExpected.Num() > 1000 || !FMath::IsFinite(TimeoutSeconds) || TimeoutSeconds < 1 || TimeoutSeconds > 3600)
	{ OutError = TEXT("Provide a nonempty test prefix and a deadline of 1 to 3600 seconds"); return nullptr; }
	for (const FString& Name : InExpected)
		if (Name.IsEmpty() || Name.Len() > 512 || !Name.StartsWith(InPrefix, ESearchCase::CaseSensitive))
		{ OutError = TEXT("Expected tests must be nonempty full names inside the requested prefix"); return nullptr; }
	if (!Controller.IsValid())
	{
		Controller = FModuleManager::LoadModuleChecked<IAutomationControllerModule>(TEXT("AutomationController")).GetAutomationController();
		RefreshedHandle = Controller->OnTestsRefreshed().AddRaw(this, &FAutomationRunService::TestsRefreshed);
		CompleteHandle = Controller->OnTestsComplete().AddRaw(this, &FAutomationRunService::TestsComplete);
	}
	if (Controller->GetTestState() == EAutomationControllerModuleState::Running)
	{ OutError = TEXT("Another Automation run is active; it will not be stopped"); return nullptr; }
	Controller->GetEnabledTestNames(PreviousEnabled);
	PreviousPasses = Controller->GetNumPasses();
	Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
	Prefix = InPrefix; Expected = InExpected; Selected.Empty();
	Started = FPlatformTime::Seconds(); Deadline = Started + TimeoutSeconds;
	bCatalogReady = false; bCompletedSignal = false; bChangedSelection = false;
	Phase = TEXT("discover_workers");
	Current = MakeShared<FJsonObject>();
	Current->SetStringField(TEXT("request_id"), Id);
	Current->SetStringField(TEXT("prefix"), Prefix);
	Current->SetStringField(TEXT("status"), TEXT("running"));
	Current->SetBoolField(TEXT("completed"), false);
	Current->SetField(TEXT("passed"), MakeShared<FJsonValueNull>());
	TArray<TSharedPtr<FJsonValue>> ExpectedJson;
	for (const FString& Name : Expected) ExpectedJson.Add(MakeShared<FJsonValueString>(Name));
	Current->SetArrayField(TEXT("expected_tests"), ExpectedJson);
	Activity->bAutomationBusy = true;
	Controller->RequestAvailableWorkers(FApp::GetSessionId());
	return Snapshot();
}

void FAutomationRunService::TestsRefreshed() { if (Activity->bAutomationBusy) bCatalogReady = true; }
void FAutomationRunService::TestsComplete() { if (Phase == TEXT("running")) bCompletedSignal = true; }

bool FAutomationRunService::Tick(float DeltaTime)
{
	if (!Activity->bAutomationBusy || !Controller.IsValid()) return true;
	if (Phase != TEXT("running") && Controller->GetTestState() == EAutomationControllerModuleState::Running)
	{ Finish(TEXT("failed"),TEXT("Another run took over the global Automation controller during discovery"),false); return true; }
	if (Phase == TEXT("running") && !OwnsSelection())
	{ Finish(TEXT("failed"),TEXT("Global Automation selection changed; external tests will not be stopped or overwritten"),false); return true; }
	if (FPlatformTime::Seconds() >= Deadline)
	{ Finish(TEXT("timed_out"), TEXT("Automation deadline exceeded"), Phase == TEXT("running")); return true; }
	if (Phase == TEXT("discover_workers") && Controller->GetNumDeviceClusters() > 0)
	{
		Phase = TEXT("discover_tests");
		Controller->RequestTests();
	}
	if (Phase == TEXT("discover_tests") && bCatalogReady && Controller->IsReadyForTests())
	{
		// Same initialization as AutomationCommandline: a fresh controller has
		// no filtered reports until a filter collection is installed.
		Controller->SetFilter(MakeShared<AutomationFilterCollection>());
		Current->SetStringField(TEXT("catalog_filter"),TEXT("Unfiltered controller catalog; the editor Automation filter is reset for this run"));
		TArray<FString> Available;
		Controller->GetFilteredTestNames(Available);
		for (const FString& Name : Available)
			if (Name.StartsWith(Prefix, ESearchCase::CaseSensitive)) Selected.AddUnique(Name);
		Selected.Sort();
		if (Selected.Num() == 0 || Selected.Num() > 1000)
		{ Finish(TEXT("failed"), TEXT("No matching test, or more than 1000 matches; narrow the prefix"), false); return true; }
		for (const FString& Name : Expected)
			if (!Selected.Contains(Name))
			{ Finish(TEXT("failed"), TEXT("Expected test missing from discovery: ") + Name, false); return true; }
		Controller->SetNumPasses(1);
		Controller->SetEnabledTests(Selected);
		bChangedSelection = true;
		Phase = TEXT("running");
		Controller->RunTests(true);
	}
	if (Phase == TEXT("running") && bCompletedSignal) CollectResults();
	return true;
}

void FAutomationRunService::CollectResults()
{
	TArray<TSharedPtr<IAutomationReport>> Leaves;
	for (const auto& Root : Controller->GetEnabledReports())
		if (Root.IsValid()) Root->GetEnabledTestReports(Leaves);
	TArray<TSharedPtr<FJsonValue>> Tests;
	TSet<FString> Seen;
	int32 Failures = 0;
	const int32 Clusters = Controller->GetNumDeviceClusters();
	for (const auto& Leaf : Leaves)
	{
		if (!Leaf.IsValid() || !Selected.Contains(Leaf->GetFullTestPath())) continue;
		const FString Name = Leaf->GetFullTestPath();
		if (Seen.Contains(Name)) continue;
		Seen.Add(Name);
		for (int32 Cluster = 0; Cluster < Clusters; ++Cluster)
		{
			TSharedPtr<FJsonObject> Test = MakeShared<FJsonObject>();
			Test->SetStringField(TEXT("name"), Name);
			Test->SetStringField(TEXT("cluster"), Controller->GetClusterGroupName(Cluster));
			bool bPassed = false;
			TArray<TSharedPtr<FJsonValue>> Errors, Warnings;
			if (Leaf->IsSupported(Cluster) && Leaf->GetNumResults(Cluster) > 0)
			{
				const FAutomationTestResults& Result = Leaf->GetResults(Cluster, 0);
				bPassed = Result.State == EAutomationState::Success && Result.GetErrorTotal() == 0;
				Test->SetStringField(TEXT("state"), AutomationStateToString(Result.State));
				Test->SetNumberField(TEXT("duration_seconds"), Result.Duration);
				for (const FAutomationExecutionEntry& Entry : Result.GetEntries())
				{
					if (Entry.Event.Type == EAutomationEventType::Error) Errors.Add(MakeShared<FJsonValueString>(Entry.Event.Message));
					else if (Entry.Event.Type == EAutomationEventType::Warning) Warnings.Add(MakeShared<FJsonValueString>(Entry.Event.Message));
				}
			}
			else Test->SetStringField(TEXT("state"), TEXT("NotRun"));
			Test->SetBoolField(TEXT("passed"), bPassed);
			Test->SetArrayField(TEXT("errors"), Errors);
			Test->SetArrayField(TEXT("warnings"), Warnings);
			Tests.Add(MakeShared<FJsonValueObject>(Test));
			if (!bPassed) ++Failures;
		}
	}
	Current->SetArrayField(TEXT("tests"), Tests);
	Current->SetNumberField(TEXT("discovered_count"), Selected.Num());
	Current->SetNumberField(TEXT("result_count"), Tests.Num());
	Current->SetNumberField(TEXT("failed_count"), Failures);
	const bool bPassed = Clusters > 0 && Tests.Num() > 0 && Seen.Num() == Selected.Num() && Failures == 0;
	Finish(bPassed ? TEXT("completed") : TEXT("failed"),
		bPassed ? TEXT("All selected Automation tests completed successfully") : TEXT("Tests failed, were skipped, or produced incomplete results"), false);
}

bool FAutomationRunService::OwnsSelection() const
{
	if (!Controller || !bChangedSelection || Controller->GetNumPasses() != 1) return false;
	TArray<FString> Enabled; Controller->GetEnabledTestNames(Enabled); Enabled.Sort();
	TArray<FString> Wanted = Selected; Wanted.Sort(); return Enabled == Wanted;
}
void FAutomationRunService::Finish(const FString& Status, const FString& Message, bool bStopOwnedTests)
{
	if (!Current.IsValid()) return;
	Phase = TEXT("finished");
	const bool bOwned = OwnsSelection();
	if (bStopOwnedTests && bOwned) Controller->StopTests();
	Current->SetStringField(TEXT("status"), Status);
	Current->SetStringField(TEXT("message"), Message);
	Current->SetBoolField(TEXT("completed"), true);
	Current->SetBoolField(TEXT("passed"), Status == TEXT("completed"));
	Current->SetNumberField(TEXT("real_seconds"), FPlatformTime::Seconds() - Started);
	if (bOwned)
	{ Controller->SetNumPasses(PreviousPasses); Controller->SetEnabledTests(PreviousEnabled); }
	else if (bChangedSelection) Current->SetStringField(TEXT("controller_warning"),TEXT("Selection ownership changed; previous selection was not restored"));
	bChangedSelection = false;
	Activity->bAutomationBusy = false;
	History.Add(Id, Current);
	HistoryOrder.Add(Id);
	while (HistoryOrder.Num() > 8) { History.Remove(HistoryOrder[0]); HistoryOrder.RemoveAt(0); }
	const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UnrealClaude/Verification/Automation"));
	IFileManager::Get().MakeDirectory(*Directory, true);
	const FString Path = FPaths::Combine(Directory, Id + TEXT(".json"));
	Current->SetStringField(TEXT("report_file"), FPaths::ConvertRelativePathToFull(Path));
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	if (!FJsonSerializer::Serialize(Current.ToSharedRef(), Writer) || !FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		Current->SetStringField(TEXT("report_write_error"), TEXT("Result is available in memory, but the JSON report could not be saved"));
}

TSharedPtr<FJsonObject> FAutomationRunService::Snapshot() const
{
	if (!Current.IsValid())
	{
		TSharedPtr<FJsonObject> Idle = MakeShared<FJsonObject>();
		Idle->SetStringField(TEXT("status"), TEXT("idle"));
		Idle->SetBoolField(TEXT("completed"), false);
		Idle->SetField(TEXT("passed"), MakeShared<FJsonValueNull>());
		return Idle;
	}
	TSharedPtr<FJsonObject> Copy = MakeShared<FJsonObject>();
	Copy->Values = Current->Values;
	Copy->SetStringField(TEXT("phase"), Phase);
	if (Activity->bAutomationBusy) Copy->SetNumberField(TEXT("real_seconds"), FPlatformTime::Seconds() - Started);
	return Copy;
}

TSharedPtr<FJsonObject> FAutomationRunService::Status(const FString& RequestId, FString& OutError) const
{
	if (RequestId.IsEmpty() || RequestId == Id) return Snapshot();
	if (const auto* Previous = History.Find(RequestId)) return *Previous;
	OutError = TEXT("Unknown or expired Automation request_id"); return nullptr;
}

TSharedPtr<FJsonObject> FAutomationRunService::Cancel(const FString& RequestId, FString& OutError)
{
	if (RequestId != Id || !Activity->bAutomationBusy)
	{ OutError = TEXT("No matching active Automation request; another run will not be stopped"); return nullptr; }
	Finish(TEXT("cancelled"), TEXT("Automation run cancelled by caller"), Phase == TEXT("running"));
	return Snapshot();
}
