// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GASGamemodeBase.generated.h"

/**
 *
 */
UCLASS()
class FPS_API AGASGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable)
	void RequestRespawn(ACharacter* OldCharacter, AController* Controller);

	UFUNCTION(BlueprintCallable)
	void RespawnAtLocation(AController* Controller);

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Respawn")
	TSubclassOf<UGameplayEffect> ResetAttributesEffect;
};
