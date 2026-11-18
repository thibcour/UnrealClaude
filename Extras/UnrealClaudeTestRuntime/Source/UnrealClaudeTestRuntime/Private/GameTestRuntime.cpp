// Copyright Natali Caggiano. MIT license; fork additions.
#include "GameTestRegistry.h"
#include "Modules/ModuleManager.h"
namespace
{
	TMap<FString, FGameTestRegistry::FFactory>& Factories() { static TMap<FString, FGameTestRegistry::FFactory> Values; return Values; }
}
bool FGameTestRegistry::Register(const FString& Name, FFactory Factory)
{
	check(IsInGameThread());
	if (Name.IsEmpty() || Factories().Contains(Name) || !Factory) return false;
	for (TCHAR C : Name) if (!FChar::IsAlnum(C) && C != TEXT('.') && C != TEXT('_')) return false;
	Factories().Add(Name, MoveTemp(Factory)); return true;
}
void FGameTestRegistry::Unregister(const FString& Name) { check(IsInGameThread()); Factories().Remove(Name); }
TUniquePtr<IGameTestScenario> FGameTestRegistry::Create(const FString& Name)
{
	check(IsInGameThread()); auto* F = Factories().Find(Name); return F ? (*F)() : nullptr;
}
// Lot 16: built-in scenarios (UC.Input) registered with the module.
void RegisterBuiltInGameTests();
void UnregisterBuiltInGameTests();
class FUnrealClaudeTestRuntimeModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override { RegisterBuiltInGameTests(); }
	virtual void ShutdownModule() override { UnregisterBuiltInGameTests(); }
};
IMPLEMENT_MODULE(FUnrealClaudeTestRuntimeModule, UnrealClaudeTestRuntime)
