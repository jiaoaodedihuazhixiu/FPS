// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Fire_Base.h"
#include "GA_SemiAuto.generated.h"

/**
 * 需要给半自动加Cooldown，避免连点触发多发。全自动不需要。
 */
UCLASS()
class FPS_API UGA_SemiAuto : public UGA_Fire_Base
{
	GENERATED_BODY()

public:
	
protected:
	virtual void PlayFirstPersonMontage() override;
	virtual void EndFirstPersonMontage() override;
};
