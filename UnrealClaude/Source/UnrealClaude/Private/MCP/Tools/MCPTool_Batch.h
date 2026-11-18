// Copyright Natali Caggiano. MIT license; fork additions.
// Several actor edits in one round trip and one editor transaction (B6). Any failure
// undoes the whole block and names the failing action; on success one Ctrl+Z undoes it.
#pragma once
#include "MCP/MCPToolBase.h"
#include "Editor.h"
#include "Editor/TransBuffer.h"

class FMCPToolRegistry;

class FMCPTool_Batch : public FMCPToolBase
{
	FMCPToolRegistry* Registry;
public:
	explicit FMCPTool_Batch(FMCPToolRegistry* InRegistry) : Registry(InRegistry) {}
	virtual FMCPToolInfo GetInfo() const override
	{
		FMCPToolInfo I; I.Name = TEXT("batch");
		I.Description = TEXT("Run several actor edits in one call and one undoable editor transaction. Each action: {action: spawn|set_property|move|delete, ...the same parameters as spawn_actor, set_property, move_actor, delete_actors}. If one fails, everything is undone and the failing index is reported.");
		I.Parameters = {
			{TEXT("actions"), TEXT("array"), TEXT("1..100 objects, e.g. {action:'spawn', mesh:'/Engine/BasicShapes/Cube.Cube', name:'A'}, {action:'move', actor_name:'A', location:{x,y,z}}"), true},
			{TEXT("description"), TEXT("string"), TEXT("Optional name of the undo entry"), false}};
		I.Annotations = FMCPToolAnnotations::Modifying(); return I;
	}
	virtual FMCPToolResult Execute(const TSharedRef<FJsonObject>& P) override;
};
