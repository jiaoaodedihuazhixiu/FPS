// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Base.h"
#include "Weapon/Data/WeaponData.h"
#include "GA_CycleWeapon.generated.h"

/**
 * 武器循环切换能力：RollUp = -1（上一把），RollDown = +1（下一把）。
 *
 * 输入链：
 * IA_CycleWeapon
 * -> GASCharacter::Input_CycleWeapon(Direction)
 * -> Combat::Initiate_CycleWeapon(Direction)
 * -> ASC 激活 GA_CycleWeapon，并把 Direction 传入本次激活
 * -> CanActivateAbility -> ActivateAbility -> EndAbility
 *
 * 架构约定：
 * 1. CycleWeapon 操作角色库存，应作为角色常驻能力；不能随旧武器的
 *    CurrentWeaponAbilityHandles 一起清除，否则会在切换途中取消自身。
 * 2. 服务器权威决定 InventoryIndex / CurrentWeapon，并负责移除、授予武器能力。
 *    本地客户端可以预测表现，但最终装备结果以 CurrentWeapon 复制为准。
 * 3. 激活时立即提交权威切换；能力生命周期由服务器驱动：
 *    客户端只播放第一人称表现，不自行 EndAbility，等待服务器的
 *    ClientEndAbility / ClientCancelAbility（否则会取消服务器上的第三人称 Montage）。
 *    后续 Montage 被取消只清理表现，不回滚已提交的切换。
 * 4. State.Cycling 期间禁止重新开火；Dash 与 Cycle 是否互斥由战斗规则统一决定。
 * 5. 本阶段不更新武器图标，但仍须刷新已有弹药与准星 UI。
 */
UCLASS()
class FPS_API UGA_CycleWeapon : public UGA_Base
{
	GENERATED_BODY()

public:
	UGA_CycleWeapon();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual void PlayFirstPersonMontage(UWeaponData* NewWeaponData);
	virtual void PlayThirdPersonMontage(UWeaponData* NewWeaponData);
	
	UFUNCTION()
	void OnServerCycleCompleted();
	
	UFUNCTION()
	void OnServerCycleCancelled();

	/* 本次切换的目标武器数据。EndAbility 用它精确停止本次播放的第一人称 Montage，
	 * 避免当前武器变化或再次切换后停错动画。 */
	UPROPERTY()
	TObjectPtr<UWeaponData> CyclingWeaponData;
};
