// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Base.h"
#include "GA_Death.generated.h"

/**
 * 该技能的作用就是通过GE给角色加标签
 * 该技能通过Attribute里PostAttributeChanged的TryActivateAbilityByTags触发
 * 该技能一开始不会有State.Dead，只有触发GA_Death后才会被GE赋予该标签
 * 角色需要持续监听State.Dead是否变化
 */
UCLASS()
class FPS_API UGA_Death : public UGA_Base
{
	GENERATED_BODY()

public:
	UGA_Death();

protected:
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
};
