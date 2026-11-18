// Copyright Natali Caggiano. MIT license; fork test fixture (lot 16).
// Tiny test game for simulated input: left click places a sphere under the cursor,
// Delete removes the last one, the wheel scales the next one, and the Enhanced Input
// action IA_UCToutSupprimer (key K) removes them all. Map: /Game/Maps/InputTest.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "Types/SlateEnums.h"
#include "InputTestFixture.generated.h"

class UInputAction;
class UInputMappingContext;

UCLASS()
class AUCInputTestController : public APlayerController
{
	GENERATED_BODY()
public:
	AUCInputTestController();
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ClearAction;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	// Lot 16 (Q2): UI made by widget_blueprint, if present (/Game/UI/WBP_UCTest).
	UFUNCTION() void OnPlaceButton();
	UFUNCTION() void OnNameCommitted(const FText& Text, ETextCommit::Type Method);
private:
	void Place();
	void PlaceAt(const FVector& Location);
	void RemoveLast();
	void WheelUp() { NextScale = FMath::Min(NextScale * 1.5f, 8.f); }
	void WheelDown() { NextScale = FMath::Max(NextScale / 1.5f, 0.25f); }
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Placed;
	float NextScale = 1.f;
	bool bClearWasDown = false;
	int32 Counter = 0;
};

UCLASS()
class AUCInputTestGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AUCInputTestGameMode();
};
