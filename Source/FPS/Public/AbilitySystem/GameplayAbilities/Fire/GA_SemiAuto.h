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
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS|Cooldown")
	TSubclassOf<UGameplayEffect> SemiAutoCooldownEffect;
	
	virtual UGameplayEffect* GetCooldownGameplayEffect() const override;
	
	virtual bool CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, 
	const FGameplayTagContainer* SourceTags = nullptr,
	const FGameplayTagContainer* TargetTags = nullptr,
	OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	
protected:
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayAbilityActivationInfo ActivationInfo, 
		const FGameplayEventData* TriggerEventData) override;
	
	virtual void PlayFirstPersonMontage() override;
	virtual void EndFirstPersonMontage() override;
};
