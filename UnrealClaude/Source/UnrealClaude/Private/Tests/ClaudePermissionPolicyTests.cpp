// Copyright Natali Caggiano. MIT license; fork regression tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ClaudePermissionPolicy.h"
#include "IClaudeRunner.h"
#include "UnrealClaudeSettings.h"
#include "ScriptPermissionDialog.h"
#include "ScriptExecutionManager.h"
#include "Misc/App.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClaudePermissionDefaultsTest,
	"UnrealClaude.Security.PermissionDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FClaudePermissionDefaultsTest::RunTest(const FString& Parameters)
{
	const FClaudeRequestConfig Config;
	TestFalse(TEXT("New requests never bypass permissions"), Config.bSkipPermissions);
	const FString Arguments = ClaudePermissionPolicy::Arguments(Config.bSkipPermissions);
	TestFalse(TEXT("No bypass flag"), Arguments.Contains(TEXT("--dangerously-skip-permissions")));
	TestTrue(TEXT("Override a user's inherited permission mode"), Arguments.Contains(TEXT("--permission-mode default")));
	TestTrue(TEXT("Bash cannot bypass the editor approval dialog"), Arguments.Contains(TEXT("--disallowedTools \"Bash\"")));
	// Run in the clean validation project: explicitly enabling this setting remains an upstream opt-in.
	TestFalse(TEXT("Clean project does not auto-approve scripts"), GetDefault<UUnrealClaudeSettings>()->bAutoApproveScripts);
	TestFalse(TEXT("Unattended sessions cannot prompt"), ClaudePermissionPolicy::CanPrompt(true, true));
	TestFalse(TEXT("Missing UI cannot prompt"), ClaudePermissionPolicy::CanPrompt(false, false));
	TestTrue(TEXT("Interactive editor can prompt"), ClaudePermissionPolicy::CanPrompt(false, true));
	if (FApp::IsUnattended())
	{
		TestFalse(TEXT("Actual unattended dialog refuses execution"),
			FScriptPermissionDialog::Show(TEXT("throw RuntimeError('must not execute')"), EScriptType::Python, TEXT("denial test")));
		if (!GetDefault<UUnrealClaudeSettings>()->bAutoApproveScripts)
		{
			const FScriptExecutionResult Result = FScriptExecutionManager::Get().ExecuteScript(
				EScriptType::Python, TEXT("raise RuntimeError('must not execute')"), TEXT("denial regression"));
			TestFalse(TEXT("Manager refuses the script"), Result.bSuccess);
			TestTrue(TEXT("Refusal happens before reaching the Python interpreter"), Result.Message.Contains(TEXT("denied by user")));
		}
	}
	return true;
}
#endif
