// Copyright Natali Caggiano. MIT license; fork test fixture.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "VerificationSave.generated.h"

UCLASS()
class UVerificationSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY(SaveGame) int32 StoredValue = 0;
};
