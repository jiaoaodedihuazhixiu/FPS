// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Base.h"
#include "GA_Dash_Base.generated.h"

/**
 * 
 */
UCLASS()
class FPS_API UGA_Dash_Base : public UGA_Base
{
	GENERATED_BODY()
	
public:
	UGA_Dash_Base();
	
	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayTagContainer* SourceTags = nullptr, 
		const FGameplayTagContainer* TargetTags = nullptr, 
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	float DashStrength = 2000.f;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	float DashDuration = 0.2f;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	float DashCooldownDuration = 2.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	float DashCostStamina = -30.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	TSubclassOf<UGameplayEffect> DashCost;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Dash")
	TSubclassOf<UGameplayEffect> DashCooldown;
	
	UFUNCTION(BlueprintCallable, Category = "FPS|Dash")
	virtual void OnDashFinished();
	
	virtual UGameplayEffect* GetCooldownGameplayEffect() const override;
	virtual UGameplayEffect* GetCostGameplayEffect() const override;

	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	
protected:
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayAbilityActivationInfo ActivationInfo, 
		const FGameplayEventData* TriggerEventData) override;
	
	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayAbilityActivationInfo ActivationInfo, 
		bool bReplicateEndAbility, 
		bool bWasCancelled) override;
	
	
};
