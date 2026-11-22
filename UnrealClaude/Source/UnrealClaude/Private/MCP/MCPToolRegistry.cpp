// Copyright Natali Caggiano. All Rights Reserved.

#include "MCPToolRegistry.h"
#include "MCPTaskQueue.h"
#include "UnrealClaudeModule.h"
#include "UnrealClaudeConstants.h"
#include "Containers/Ticker.h"

#include "Tools/MCPTool_SpawnActor.h"
#include "Tools/MCPTool_GetLevelActors.h"
#include "Tools/MCPTool_SetProperty.h"
#include "Tools/MCPTool_RunConsoleCommand.h"
#include "Tools/MCPTool_DeleteActors.h"
#include "Tools/MCPTool_MoveActor.h"
#include "Tools/MCPTool_GetOutputLog.h"
#include "Tools/MCPTool_GetCppDiagnostics.h"
#include "Tools/MCPTool_PlaySession.h"
#include "Tools/MCPTool_AutomationRun.h"
#include "Tools/MCPTool_ReadLog.h"
#include "Tools/MCPTool_BlueprintText.h"
#include "Tools/MCPTool_AssetText.h"
#include "MCP/MCPParamHelp.h"
#include "Tools/MCPTool_Batch.h"
#include "Tools/MCPTool_SaveLevel.h"
#include "Tools/MCPTool_SimulateInput.h"
#include "Tools/MCPTool_WidgetBlueprint.h"
#include "Tools/MCPTool_UI.h"
#include "Tools/MCPTool_CompileCpp.h"
#include "Tools/MCPTool_Scene.h"
#include "Tools/MCPTool_Board.h"
#include "Tools/MCPTool_DataTable.h"
#include "Tools/MCPTool_ImportBatch.h"
#include "Tools/MCPTool_Terrain.h"
#include "Tools/MCPTool_ActorCopy.h"
#include "Tools/MCPTool_Shaders.h"
#include "Tools/MCPTool_Diagnostics.h"
#include "Tools/MCPTool_CaptureBoard.h"
#include "Tools/MCPTool_Benchmark.h"
#include "Tools/MCPTool_ImportModel.h"
#include "Tools/MCPTool_ExecuteScript.h"
#include "Tools/MCPTool_CleanupScripts.h"
#include "Tools/MCPTool_GetScriptHistory.h"
#include "Tools/MCPTool_CaptureViewport.h"
#include "Tools/MCPTool_BlueprintQuery.h"
#include "Tools/MCPTool_BlueprintModify.h"
#include "Tools/MCPTool_AnimBlueprintModify.h"
#include "Tools/MCPTool_AssetSearch.h"
#include "Tools/MCPTool_AssetDependencies.h"
#include "Tools/MCPTool_AssetReferencers.h"
#include "Tools/MCPTool_EnhancedInput.h"
#include "Tools/MCPTool_Character.h"
#include "Tools/MCPTool_CharacterData.h"
#include "Tools/MCPTool_Material.h"
#include "Tools/MCPTool_Asset.h"
#include "Tools/MCPTool_OpenLevel.h"

#include "Tools/MCPTool_TaskSubmit.h"
#include "Tools/MCPTool_TaskStatus.h"
#include "Tools/MCPTool_TaskResult.h"
#include "Tools/MCPTool_TaskList.h"
#include "Tools/MCPTool_TaskCancel.h"

FMCPToolRegistry::FMCPToolRegistry()
{
	RegisterBuiltinTools();
}

FMCPToolRegistry::~FMCPToolRegistry()
{
	StopTaskQueue();
	Tools.Empty();
}

void FMCPToolRegistry::StartTaskQueue()
{
	if (TaskQueue.IsValid())
	{
		TaskQueue->Start();
	}
}

void FMCPToolRegistry::StopTaskQueue()
{
	if (TaskQueue.IsValid())
	{
		TaskQueue->Shutdown();
	}
}

void FMCPToolRegistry::RegisterBuiltinTools()
{
	UE_LOG(LogUnrealClaude, Log, TEXT("Registering MCP tools..."));

	RegisterTool(MakeShared<FMCPTool_SpawnActor>());
	RegisterTool(MakeShared<FMCPTool_GetLevelActors>());
	RegisterTool(MakeShared<FMCPTool_SetProperty>());
	RegisterTool(MakeShared<FMCPTool_RunConsoleCommand>());
	RegisterTool(MakeShared<FMCPTool_DeleteActors>());
	RegisterTool(MakeShared<FMCPTool_MoveActor>());
	RegisterTool(MakeShared<FMCPTool_GetOutputLog>());
	RegisterTool(MakeShared<FMCPTool_GetCppDiagnostics>());
	const TSharedRef<FVerificationActivity> VerificationActivity = MakeShared<FVerificationActivity>();
	VerificationState = VerificationActivity;
	RegisterTool(MakeShared<FMCPTool_PlaySession>(MakeShared<FPlaySessionService>(VerificationActivity)));
	RegisterTool(MakeShared<FMCPTool_AutomationRun>(MakeShared<FAutomationRunService>(VerificationActivity)));
	RegisterTool(MakeShared<FMCPTool_ReadLog>(MakeShared<FLogBufferService>()));
	BlueprintText = MakeShared<FBlueprintTextService>();
	RegisterTool(MakeShared<FMCPTool_BlueprintText>(BlueprintText.ToSharedRef()));
	RegisterTool(MakeShared<FMCPTool_AssetText>());
	RegisterTool(MakeShared<FMCPTool_Batch>(this));
	RegisterTool(MakeShared<FMCPTool_SaveLevel>());
	RegisterTool(MakeShared<FMCPTool_SimulateInput>());
	RegisterTool(MakeShared<FMCPTool_WidgetBlueprint>());
	RegisterTool(MakeShared<FMCPTool_UI>());
	RegisterTool(MakeShared<FMCPTool_CompileCpp>());
	RegisterTool(MakeShared<FMCPTool_Scene>());
	RegisterTool(MakeShared<FMCPTool_Board>());
	RegisterTool(MakeShared<FMCPTool_DataTable>());
	RegisterTool(MakeShared<FMCPTool_ImportBatch>());
	RegisterTool(MakeShared<FMCPTool_Terrain>());
	RegisterTool(MakeShared<FMCPTool_ActorCopy>()); // lot 23, domain "actor"
	RegisterTool(MakeShared<FMCPTool_Shaders>());
	RegisterTool(MakeShared<FMCPTool_Diagnostics>());
	RegisterTool(MakeShared<FMCPTool_CaptureBoard>(MakeShared<FCaptureBoardService>(VerificationActivity)));
	RegisterTool(MakeShared<FMCPTool_Benchmark>(MakeShared<FBenchmarkService>(VerificationActivity), MakeShared<FPackagedBenchRunner>(VerificationActivity)));

	RegisterTool(MakeShared<FMCPTool_ExecuteScript>());
	RegisterTool(MakeShared<FMCPTool_CleanupScripts>());
	RegisterTool(MakeShared<FMCPTool_GetScriptHistory>());

	RegisterTool(MakeShared<FMCPTool_CaptureViewport>());

	RegisterTool(MakeShared<FMCPTool_BlueprintQuery>());
	RegisterTool(MakeShared<FMCPTool_BlueprintModify>());
	RegisterTool(MakeShared<FMCPTool_AnimBlueprintModify>());

	RegisterTool(MakeShared<FMCPTool_AssetSearch>());
	RegisterTool(MakeShared<FMCPTool_AssetDependencies>());
	RegisterTool(MakeShared<FMCPTool_AssetReferencers>());

	RegisterTool(MakeShared<FMCPTool_EnhancedInput>());

	RegisterTool(MakeShared<FMCPTool_Character>());
	RegisterTool(MakeShared<FMCPTool_CharacterData>());

	RegisterTool(MakeShared<FMCPTool_Material>());
	RegisterTool(MakeShared<FMCPTool_Asset>());

	RegisterTool(MakeShared<FMCPTool_OpenLevel>());

	// Task queue takes a raw pointer since the registry always outlives it
	TaskQueue = MakeShared<FMCPTaskQueue>(this);
	if (const auto* Script = Tools.Find(TEXT("execute_script")))
		RegisterTool(MakeShared<FMCPTool_ImportModel>((*Script).ToSharedRef()));

	// Wire up execute_script to use the task queue for async execution
	// This allows script execution to handle permission dialogs without timing out
	if (TSharedPtr<IMCPTool>* ExecuteScriptToolPtr = Tools.Find(TEXT("execute_script")))
	{
		if (FMCPTool_ExecuteScript* ExecuteScriptTool = static_cast<FMCPTool_ExecuteScript*>(ExecuteScriptToolPtr->Get()))
		{
			ExecuteScriptTool->SetTaskQueue(TaskQueue);
			UE_LOG(LogUnrealClaude, Log, TEXT("  Wired up execute_script to task queue for async execution"));
		}
	}

	RegisterTool(MakeShared<FMCPTool_TaskSubmit>(TaskQueue));
	RegisterTool(MakeShared<FMCPTool_TaskStatus>(TaskQueue));
	RegisterTool(MakeShared<FMCPTool_TaskResult>(TaskQueue));
	RegisterTool(MakeShared<FMCPTool_TaskList>(TaskQueue));
	RegisterTool(MakeShared<FMCPTool_TaskCancel>(TaskQueue));

	UE_LOG(LogUnrealClaude, Log, TEXT("Registered %d MCP tools"), Tools.Num());
}

void FMCPToolRegistry::RegisterTool(TSharedPtr<IMCPTool> Tool)
{
	if (!Tool.IsValid())
	{
		return;
	}

	FMCPToolInfo Info = Tool->GetInfo();
	if (Info.Name.IsEmpty())
	{
		UE_LOG(LogUnrealClaude, Warning, TEXT("Cannot register tool with empty name"));
		return;
	}

	if (Tools.Contains(Info.Name))
	{
		UE_LOG(LogUnrealClaude, Warning, TEXT("Tool '%s' is already registered, replacing"), *Info.Name);
	}

	Tools.Add(Info.Name, Tool);
	UE_LOG(LogUnrealClaude, Log, TEXT("  Registered tool: %s"), *Info.Name);
}

void FMCPToolRegistry::UnregisterTool(const FString& ToolName)
{
	if (Tools.Remove(ToolName) > 0)
	{
		InvalidateToolCache();
		UE_LOG(LogUnrealClaude, Log, TEXT("Unregistered tool: %s"), *ToolName);
	}
}

void FMCPToolRegistry::InvalidateToolCache()
{
	bCacheValid = false;
	CachedToolInfo.Empty();
}

TArray<FMCPToolInfo> FMCPToolRegistry::GetAllTools() const
{
	if (bCacheValid)
	{
		return CachedToolInfo;
	}

	CachedToolInfo.Empty(Tools.Num());
	for (const auto& Pair : Tools)
	{
		if (Pair.Value.IsValid())
		{
			CachedToolInfo.Add(Pair.Value->GetInfo());
		}
	}
	bCacheValid = true;

	return CachedToolInfo;
}

FMCPToolResult FMCPToolRegistry::ExecuteTool(const FString& ToolName, const TSharedRef<FJsonObject>& Params)
{
	TSharedPtr<IMCPTool>* FoundTool = Tools.Find(ToolName);
	if (!FoundTool || !FoundTool->IsValid())
	{
		return FMCPToolResult::Error(FString::Printf(TEXT("Tool '%s' not found"), *ToolName));
	}

	UE_LOG(LogUnrealClaude, Log, TEXT("Executing MCP tool: %s"), *ToolName);

	// Execute on game thread to ensure safe access to engine objects
	FMCPToolResult Result;
	// Capture owning references; a delayed ticker must never dereference a map slot
	// that may have been invalidated by registration, timeout, or shutdown.
	const TSharedPtr<IMCPTool> Tool = *FoundTool;
	const TSharedPtr<FBlueprintTextService> TextService = BlueprintText;
	const auto Activity = VerificationState;
	auto Execute = [Tool, TextService, Activity, Params, ToolName]()
	{
		if (Activity && Activity->bRenderMeasurementBusy && !Tool->GetInfo().Annotations.bReadOnlyHint &&
			ToolName != TEXT("capture_board") && ToolName != TEXT("benchmark_scene"))
			return FMCPToolResult::Error(TEXT("A capture/benchmark is running; poll or cancel its request before mutating the editor"));
		const FMCPToolInfo Info = Tool->GetInfo();
		UnrealClaudeParamHelp::ApplyAliases(Info, ToolName, Params);
		FMCPToolResult R = Tool->Execute(Params);
		UnrealClaudeParamHelp::ExplainError(Info, Params, R);
		if (!Tool->GetInfo().Annotations.bReadOnlyHint && TextService && ToolName != TEXT("capture_board") && ToolName != TEXT("benchmark_scene") && ToolName != TEXT("play_session") && ToolName != TEXT("automation_run") && ToolName != TEXT("simulate_input") && ToolName != TEXT("ui") && ToolName != TEXT("compile_cpp"))
		{
			const auto Errors = TextService->Flush(true);
			for (const FString& E : Errors) R.Warnings.Add(TEXT("Blueprint text export failed: ") + E);
			if (!Errors.IsEmpty())
			{
				if (!R.Data) R.Data = MakeShared<FJsonObject>();
				R.Data->SetBoolField(TEXT("blueprint_text_complete"), false);
			}
		}
		return R;
	};

	if (IsInGameThread())
	{
		Result = Execute();
	}
	else
	{
		// If called from non-game thread, dispatch to game thread and wait with timeout
		// Use shared pointers for all state to avoid use-after-free if timeout occurs
		TSharedPtr<FMCPToolResult> SharedResult = MakeShared<FMCPToolResult>();
		TSharedPtr<FEvent, ESPMode::ThreadSafe> CompletionEvent = MakeShareable(FPlatformProcess::GetSynchEventFromPool(),
			[](FEvent* Event) { FPlatformProcess::ReturnSynchEventToPool(Event); });
		TSharedPtr<TAtomic<bool>, ESPMode::ThreadSafe> bTaskCompleted = MakeShared<TAtomic<bool>, ESPMode::ThreadSafe>(false);

		// Use FTSTicker to dispatch to game thread at a safe point between subsystem ticks.
		// AsyncTask(GameThread) can fire during streaming manager iteration, causing
		// re-entrancy into LevelRenderAssetManagersLock (assertion crash).
		FTSTicker::GetCoreTicker().AddTicker(TEXT("MCPTool_Execute"), 0.0f,
			[SharedResult, Execute, CompletionEvent, bTaskCompleted](float) -> bool
		{
			*SharedResult = Execute();
			*bTaskCompleted = true;
			CompletionEvent->Trigger();
			return false; // One-shot, don't reschedule
		});

		// Wait with timeout to prevent indefinite hangs
		const uint32 TimeoutMs = UnrealClaudeConstants::MCPServer::GameThreadTimeoutMs;
		const bool bSignaled = CompletionEvent->Wait(TimeoutMs);

		if (!bSignaled || !(*bTaskCompleted))
		{
			UE_LOG(LogUnrealClaude, Error, TEXT("Tool '%s' execution timed out after %d ms"), *ToolName, TimeoutMs);
			return FMCPToolResult::Error(FString::Printf(TEXT("Tool execution timed out after %d seconds"), TimeoutMs / 1000));
		}

		Result = *SharedResult;
	}

	UE_LOG(LogUnrealClaude, Log, TEXT("Tool '%s' execution %s: %s"),
		*ToolName,
		Result.bSuccess ? TEXT("succeeded") : TEXT("failed"),
		*Result.Message);

	return Result;
}

bool FMCPToolRegistry::HasTool(const FString& ToolName) const
{
	return Tools.Contains(ToolName);
}
