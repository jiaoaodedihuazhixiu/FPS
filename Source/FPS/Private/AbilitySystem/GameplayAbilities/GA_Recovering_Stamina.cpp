// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/GA_Recovering_Stamina.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/AttributeSets/BaseAttributeSet.h"
#include "Player/Controller/GASPlayerController.h"
#include "Player/PlayerState/GASPlayerState.h"
#include "Tags/FPSTags.h"

UGA_Recovering_Stamina::UGA_Recovering_Stamina()
{
	/* Defaults */
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	/*
	 * 恢复只由服务器权威驱动：能力只在服务器激活、计时、施加 GE，客户端靠属性复制同步。
	 * 之前的 LocalPredicted 在服务器触发远程客户端时会走 ClientTryActivateAbility RPC，
	 * 激活被推迟到属性下降回调之后，导致第一次掉耐力不进入恢复。
	 */
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ReplicationPolicy  = EGameplayAbilityReplicationPolicy::ReplicateNo;
	
	/* Tags */
	SetAssetTags(FGameplayTagContainer(FPSTags::Ability_Recovering_Stamina.GetTag()));
	
	ActivationOwnedTags.AddTag(FPSTags::State_Recovering_Stamina.GetTag());
}

bool UGA_Recovering_Stamina::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags))
	{
		return false;
	}
	
	AGASPlayerState* PS = Cast<AGASPlayerState>(ActorInfo->AbilitySystemComponent->GetOwner());
	if (!PS)
	{
		return false;
	}
	
	const UBaseAttributeSet* AttributeSet = PS->GetAttributeSet();
	if (!AttributeSet)
	{
		return false;
	}
	
	return PS->bCanRecover();
}

void UGA_Recovering_Stamina::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		// 没有 ASC 就没法监听耐力变化；直接结束，避免能力卡在激活状态。
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	StaminaChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UBaseAttributeSet::GetStaminaAttribute()).AddUObject(
			this, &UGA_Recovering_Stamina::HandleStaminaChanged);
	
	/*
	 * 服务器权威激活时就启动恢复延迟，不依赖是否收到触发这次激活的那次耐力下降回调；
	 * 后续掉耐力仍由 HandleStaminaChanged 走进 StartRecoveryDelay 重置延迟。
	 */
	StartRecoveryDelay();
}

void UGA_Recovering_Stamina::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// 1. 先停掉延迟恢复计时器，避免能力结束之后到期再调用 ApplyEffect。
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TimerHandle);
	}
	
	// 2. 解绑属性变化委托，避免能力结束后继续收到回调，也避免再次激活时重复绑定。
	UAbilitySystemComponent* ASC = CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC)
	{
		ASC->GetGameplayAttributeValueChangeDelegate(
			UBaseAttributeSet::GetStaminaAttribute()).Remove(StaminaChangedHandle);
	}
	StaminaChangedHandle.Reset();
	
	// 3. 移除本能力施加的恢复 GE（不能只清计时器）。
	RemoveEffect();
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_Recovering_Stamina::HandleStaminaChanged(const FOnAttributeChangeData& Data)
{
	if (!IsActive())
	{
		return;
	}
	
	const UAbilitySystemComponent* ASC = CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UBaseAttributeSet* AttributeSet = ASC ? ASC->GetSet<UBaseAttributeSet>() : nullptr;
	if (!AttributeSet)
	{
		return;
	}
	
	if (Data.NewValue < Data.OldValue)
	{
		StartRecoveryDelay();
		return;
	}
	
	if (Data.NewValue >= AttributeSet->GetMaxStamina())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UGA_Recovering_Stamina::StartRecoveryDelay()
{
	// 重新计时前先移除正在生效的恢复 GE，保证恢复 GE 与新的延迟不会同时存在。
	RemoveEffect();
	
	if (UWorld* World = GetWorld())
	{
		// 同一个 TimerHandle 再次 SetTimer 会替换旧计时，等价于“把延迟重置为 DelayDuration”。
		World->GetTimerManager().SetTimer(
			TimerHandle,
			this,
			&UGA_Recovering_Stamina::ApplyEffect,
			DelayDuration,
			false);
	}
}

void UGA_Recovering_Stamina::ApplyEffect()
{
	// 计时器到期时能力可能已经结束，或者没有配置恢复 GE。
	if (!IsActive() || !RecoverEffect)
	{
		return;
	}
	
	// 保存句柄，RemoveEffect 只移除这一个 GE，不再按 GrantedTag 批量移除。
	RecoverEffectHandle = ApplyGameplayEffectToOwner(
		CurrentSpecHandle,
		CurrentActorInfo,
		CurrentActivationInfo,
		RecoverEffect.GetDefaultObject(),
		1,
		1);
}

void UGA_Recovering_Stamina::RemoveEffect()
{
	if (!RecoverEffectHandle.IsValid())
	{
		return;
	}
	
	UAbilitySystemComponent* ASC = CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC)
	{
		ASC->RemoveActiveGameplayEffect(RecoverEffectHandle);
	}
	
	// 不管这次移除是否成功都清掉句柄，避免之后误用已经失效的句柄。
	RecoverEffectHandle.Invalidate();
}
