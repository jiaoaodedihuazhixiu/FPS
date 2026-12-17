// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Base.h"
#include "GameplayEffectTypes.h"
#include "Player/PlayerState/GASPlayerState.h"
#include "GA_Recovering_Stamina.generated.h"

/**
 * TODO:
 * 在蓝图里摸一遍预测流程再回到C++
 * 需要自己做预测层
 * 
 * 激活方式为在BaseAttributeSet里通过PostAttributeChange调用
 * 必须为TryActivateAbility，因为要做预测
 * 
 * 单独做预测层
 */
UCLASS()
class FPS_API UGA_Recovering_Stamina : public UGA_Base
{
	GENERATED_BODY()
	
public:
	UGA_Recovering_Stamina();
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	/** 供本地预测显示读取：延迟和恢复 GE 都以这里的 CDO 配置为准。 */
	UFUNCTION(BlueprintPure, Category = "FPS|Recovery")
	float GetRecoveryDelay() const { return DelayDuration; }

	UFUNCTION(BlueprintPure, Category = "FPS|Recovery")
	TSubclassOf<UGameplayEffect> GetRecoveryEffect() const { return RecoverEffect; }
	
protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS|GE")
	TSubclassOf<UGameplayEffect> RecoverEffect;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS|GE")
	float DelayDuration = 1.f;
	
	/** 耐力变化回调：Data.OldValue / Data.NewValue 是这次变化前后的值。 */
	void HandleStaminaChanged(const FOnAttributeChangeData& Data);
	
	/** 移除当前正在生效的恢复 GE，并把“开始恢复”的计时重新设为 DelayDuration 之后。 */
	void StartRecoveryDelay();
	
	UFUNCTION(BlueprintCallable)
	void ApplyEffect();
	
	/** 只移除本能力施加的恢复 GE（精确到 EffectHandle，不再按 GrantedTag 批量移除）。 */
	UFUNCTION(BlueprintCallable)
	void RemoveEffect();
	
	/** 延迟恢复计时器：到期后调用 ApplyEffect。 */
	FTimerHandle TimerHandle;
	
	/** ASC 属性变化委托句柄：EndAbility 用它精确解绑。 */
	FDelegateHandle StaminaChangedHandle;
	
	/** 本能力施加的恢复 GE 句柄：RemoveEffect 用它精确移除。 */
	FActiveGameplayEffectHandle RecoverEffectHandle;
};
