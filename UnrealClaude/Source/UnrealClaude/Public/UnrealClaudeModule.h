// Copyright Natali Caggiano. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "UnrealClaudeConstants.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUnrealClaude, Log, All);

class FUnrealClaudeMCPServer;

class FUnrealClaudeModule : public IModuleInterface
{
public:
	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** Get the singleton instance */
	static FUnrealClaudeModule& Get();

	/** Check if module is available */
	static bool IsAvailable();

	/** Get the MCP server instance */
	TSharedPtr<FUnrealClaudeMCPServer> GetMCPServer() const { return MCPServer; }

	/** Get MCP server port - uses centralized constant */
	static constexpr uint32 GetMCPServerPort() { return UnrealClaudeConstants::MCPServer::DefaultPort; }

	/** Lot 16: port actually used. Command line -UnrealClaudeMcpPort=NNNN, else the
	 *  UNREALCLAUDE_MCP_PORT environment variable, else DefaultEngine.ini [UnrealClaude] McpPort,
	 *  else 3000 (1024..65535). Lets this
	 *  server run next to another MCP server (Epic's uses 8000) without a conflict. */
	static uint32 GetConfiguredMCPServerPort();

private:
	void RegisterMenus();
	void UnregisterMenus();
	void StartMCPServer();
	void StopMCPServer();

	TSharedPtr<class FUICommandList> PluginCommands;
	TSharedPtr<class SDockTab> ClaudeTab;
	TSharedPtr<FUnrealClaudeMCPServer> MCPServer;
};
