// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "AbilitySystem/GameplayAbilities/Fire/GA_Fire_Base.h"
#include "GA_FullAuto.generated.h"

/**
 * 
 */
UCLASS()
class FPS_API UGA_FullAuto : public UGA_Fire_Base
{
	GENERATED_BODY()
	
public:
	UGA_FullAuto();
	
	virtual void StartFire() override;
	virtual void StopFire() override;
	
protected:
	UPROPERTY(VisibleAnywhere, Category="FPS|Fire")
	FTimerHandle FireTimerHandle;
	
	void OnFireTimer();
	
	virtual void PlayFirstPersonMontage() override;
	virtual void EndFirstPersonMontage() override;
};
