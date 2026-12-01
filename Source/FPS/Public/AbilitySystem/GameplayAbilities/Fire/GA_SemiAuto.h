// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Fire_Base.h"
#include "GA_SemiAuto.generated.h"

/**
 * 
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
