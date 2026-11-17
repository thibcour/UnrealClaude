// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "MCP/Tools/MCPTool_GetCppDiagnostics.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCppDiagnosticParserTest,
	"UnrealClaude.Diagnostics.CppLog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCppDiagnosticParserTest::RunTest(const FString& Parameters)
{
	const FString Log = TEXT("C:\\Game with spaces\\Source\\Actor.cpp(42,7): error C2065: undeclared identifier\n")
		TEXT("C:\\Game with spaces\\Source\\Actor.cpp(42,7): error C2065: undeclared identifier\n")
		TEXT("/src/Actor.cpp:12:9: warning: unused variable\n")
		TEXT("C:\\Game\\Actor.h(8): Error: unknown reflected type\n")
		TEXT("Actor.obj : error LNK2019: unresolved external symbol\n")
		TEXT("error: toolchain missing\n");
	const TSharedPtr<FJsonObject> Parsed = UnrealClaudeDiagnostics::ParseCppLog(Log);
	TestEqual(TEXT("Repeated summary is deduplicated"), Parsed->GetArrayField(TEXT("diagnostics")).Num(), 5);
	TestEqual(TEXT("Error count"), Parsed->GetNumberField(TEXT("error_count")), 4.0);
	TestEqual(TEXT("Warning count"), Parsed->GetNumberField(TEXT("warning_count")), 1.0);
	const TSharedPtr<FJsonObject> First = Parsed->GetArrayField(TEXT("diagnostics"))[0]->AsObject();
	TestEqual(TEXT("File preserves spaces"), First->GetStringField(TEXT("file")), FString(TEXT("C:\\Game with spaces\\Source\\Actor.cpp")));
	TestEqual(TEXT("Source line"), First->GetNumberField(TEXT("line")), 42.0);
	TestEqual(TEXT("Source column"), First->GetNumberField(TEXT("column")), 7.0);
	TestTrue(TEXT("Explicit truncation"), UnrealClaudeDiagnostics::ParseCppLog(Log, 1)->GetBoolField(TEXT("truncated")));
	FMCPTool_GetCppDiagnostics Tool;
	const TSharedRef<FJsonObject> Params = MakeShared<FJsonObject>();
	Params->SetStringField(TEXT("log_text"), TEXT("Build successful"));
	TestTrue(TEXT("Clean log is valid input"), Tool.Execute(Params).bSuccess);
	Params->RemoveField(TEXT("log_text"));
	TestFalse(TEXT("Missing log rejected"), Tool.Execute(Params).bSuccess);
	const auto Environment = UnrealClaudeDiagnostics::ParseCppLog(TEXT("Platform Win64 is not a valid platform to build. Check that the SDK is installed properly."));
	TestEqual(TEXT("Missing SDK is a structured error"), Environment->GetNumberField(TEXT("error_count")), 1.0);
	TestTrue(TEXT("Missing SDK does not invent a source file"), Environment->GetArrayField(TEXT("diagnostics"))[0]->AsObject()->HasTypedField<EJson::Null>(TEXT("file")));
	const auto NetFx = UnrealClaudeDiagnostics::ParseCppLog(TEXT("Unable to instantiate module 'SwarmInterface': Could not find NetFxSDK install dir; this will prevent SwarmInterface from installing."));
	TestEqual(TEXT("Missing NetFxSDK is recognized"),NetFx->GetNumberField(TEXT("error_count")),1.0);
	return true;
}
#endif
