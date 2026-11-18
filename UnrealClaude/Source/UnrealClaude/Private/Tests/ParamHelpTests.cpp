// Copyright Natali Caggiano. MIT license; fork tests (lot 14).
// Parameter aliases (asset_path everywhere) and actionable error messages.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "MCP/MCPParamHelp.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
FMCPToolInfo MakeInfo(std::initializer_list<FMCPToolParameter> Params)
{
	FMCPToolInfo Info; Info.Name = TEXT("test_tool"); Info.Parameters = Params; return Info;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FParamHelpAliasesTest, "UnrealClaude.MCP.ParamHelp.Aliases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FParamHelpAliasesTest::RunTest(const FString& Parameters)
{
	// asset_path fills a declared blueprint_path; an explicit value is never overwritten.
	const FMCPToolInfo Bp = MakeInfo({ FMCPToolParameter(TEXT("blueprint_path"), TEXT("string"), TEXT("Blueprint"), true) });
	TSharedRef<FJsonObject> P = MakeShared<FJsonObject>();
	P->SetStringField(TEXT("asset_path"), TEXT("/Game/A/BP_X"));
	UnrealClaudeParamHelp::ApplyAliases(Bp, TEXT("blueprint_query"), P);
	TestEqual(TEXT("asset_path fills blueprint_path"), P->GetStringField(TEXT("blueprint_path")), FString(TEXT("/Game/A/BP_X")));

	TSharedRef<FJsonObject> Q = MakeShared<FJsonObject>();
	Q->SetStringField(TEXT("asset_path"), TEXT("/Game/A/BP_X"));
	Q->SetStringField(TEXT("blueprint_path"), TEXT("/Game/B/BP_Y"));
	UnrealClaudeParamHelp::ApplyAliases(Bp, TEXT("blueprint_query"), Q);
	TestEqual(TEXT("explicit blueprint_path kept"), Q->GetStringField(TEXT("blueprint_path")), FString(TEXT("/Game/B/BP_Y")));

	// Undeclared names are not added.
	const FMCPToolInfo Obj = MakeInfo({ FMCPToolParameter(TEXT("object_path"), TEXT("string"), TEXT("Object"), true) });
	TSharedRef<FJsonObject> R = MakeShared<FJsonObject>();
	R->SetStringField(TEXT("asset_path"), TEXT("/Game/M.M"));
	UnrealClaudeParamHelp::ApplyAliases(Obj, TEXT("asset_text"), R);
	TestEqual(TEXT("asset_path fills object_path"), R->GetStringField(TEXT("object_path")), FString(TEXT("/Game/M.M")));
	TestFalse(TEXT("undeclared blueprint_path not added"), R->HasField(TEXT("blueprint_path")));

	// blueprint create: one asset_path = package_path + blueprint_name.
	const FMCPToolInfo Create = MakeInfo({ FMCPToolParameter(TEXT("blueprint_path"), TEXT("string"), TEXT("Blueprint"), false),
		FMCPToolParameter(TEXT("package_path"), TEXT("string"), TEXT("Folder"), false), FMCPToolParameter(TEXT("blueprint_name"), TEXT("string"), TEXT("Name"), false) });
	TSharedRef<FJsonObject> C = MakeShared<FJsonObject>();
	C->SetStringField(TEXT("operation"), TEXT("create"));
	C->SetStringField(TEXT("asset_path"), TEXT("/Game/Dossier/BP_Porte.BP_Porte"));
	UnrealClaudeParamHelp::ApplyAliases(Create, TEXT("blueprint_modify"), C);
	TestEqual(TEXT("package_path from asset_path"), C->GetStringField(TEXT("package_path")), FString(TEXT("/Game/Dossier")));
	TestEqual(TEXT("blueprint_name from asset_path"), C->GetStringField(TEXT("blueprint_name")), FString(TEXT("BP_Porte")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FParamHelpExplainErrorTest, "UnrealClaude.MCP.ParamHelp.ExplainError",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FParamHelpExplainErrorTest::RunTest(const FString& Parameters)
{
	const FMCPToolInfo Info = MakeInfo({ FMCPToolParameter(TEXT("operation"), TEXT("string"), TEXT("export, read, manifest, export_all"), true) });
	FMCPToolResult Missing = FMCPToolResult::Error(TEXT("operation is required"));
	UnrealClaudeParamHelp::ExplainError(Info, MakeShared<FJsonObject>(), Missing);
	TestTrue(TEXT("names the missing parameter and its values"), Missing.Message.StartsWith(TEXT("operation manquante : export, read, manifest, export_all")));
	TestFalse(TEXT("an error stays an error"), Missing.bSuccess);

	TSharedRef<FJsonObject> P = MakeShared<FJsonObject>(); P->SetStringField(TEXT("operation"), TEXT("lire"));
	FMCPToolResult Unknown = FMCPToolResult::Error(TEXT("Unknown operation"));
	UnrealClaudeParamHelp::ExplainError(Info, P, Unknown);
	TestTrue(TEXT("unknown operation lists the values"), Unknown.Message.Contains(TEXT("inconnue")) && Unknown.Message.Contains(TEXT("export_all")));

	FMCPToolResult Already = FMCPToolResult::Error(TEXT("asset_path manquant : chemin (Provide a path)"));
	const FString Before = Already.Message;
	UnrealClaudeParamHelp::ExplainError(Info, P, Already);
	TestEqual(TEXT("an already explained message is left alone"), Already.Message, Before);

	FMCPToolResult Ok = FMCPToolResult::Success(TEXT("fine"));
	UnrealClaudeParamHelp::ExplainError(Info, MakeShared<FJsonObject>(), Ok);
	TestEqual(TEXT("success untouched"), Ok.Message, FString(TEXT("fine")));
	return true;
}

#endif
