// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/GA_CycleWeapon.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "Character/GASCharacter.h"
#include "Component/Combat.h"
#include "Interface/PlayerInterface.h"
#include "Tags/FPSTags.h"
#include "Weapon/Weapon.h"

UGA_CycleWeapon::UGA_CycleWeapon()
{
	/* Defaults */
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	ReplicationPolicy  = EGameplayAbilityReplicationPolicy::ReplicateNo;

	InputID = EFPSInputID::CycleWeapon;

	/* Tags */
	SetAssetTags(FGameplayTagContainer(FPSTags::Ability_Weapon_Cycle.GetTag()));

	ActivationOwnedTags.AddTag(FPSTags::State_Cycling.GetTag());

	ActivationBlockedTags.AddTag(FPSTags::State_Dead.GetTag());

	CancelAbilitiesWithTag.AddTag(FPSTags::Ability_Weapon_Aim.GetTag());
	CancelAbilitiesWithTag.AddTag(FPSTags::Ability_Weapon_Fire.GetTag());
	CancelAbilitiesWithTag.AddTag(FPSTags::Ability_Weapon_Reload.GetTag());
}

bool UGA_CycleWeapon::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(
		Handle, ActorInfo,
		SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid())
	{
		return false;
	}

	AGASCharacter* GASCharacter = Cast<AGASCharacter>(ActorInfo->AvatarActor.Get());
	UCombat* Combat = IsValid(GASCharacter) ? GASCharacter->CombatComponent : nullptr;
	if (!IsValid(Combat) || !IsValid(Combat->GetCurrentWeapon()))
	{
		return false;
	}

	return Combat->CanCycleWeapon();
}

void UGA_CycleWeapon::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	/* 【准备切换】
	 * 1. 缓存 OldWeapon，并从本次激活数据中读取 Direction。 */
	if (!ActorInfo)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AGASCharacter* GASCharacter = Cast<AGASCharacter>(ActorInfo->AvatarActor.Get());
	UCombat* Combat = IsValid(GASCharacter) ? GASCharacter->CombatComponent : nullptr;
	if (!IsValid(Combat))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 该能力会放在角色上而非武器上
	// 不从spec里的source object取是因为可能取到空指针
	AWeapon* OldWeapon = Combat->GetCurrentWeapon();
	if (!IsValid(OldWeapon))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const int32 Direction = FMath::RoundToInt(
		TriggerEventData ? TriggerEventData->EventMagnitude : 0.f);
	if (Direction != -1 && Direction != 1)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	/* 2. 根据当前索引与 Direction 查找 NextIndex / NewWeapon：
	 *    - 使用循环取模，保证上一把不会出现负索引；
	 *    - 最多检查 InventoryWeapons.Num() 次，跳过无效条目；
	 *    - NewWeapon 必须有效且不同于 OldWeapon。 */
	const int32 NextIndex = Combat->UpdateWeaponIndex(Direction);
	AWeapon* NewWeapon = Combat->GetWeaponAtIndex(NextIndex);
	if (!IsValid(NewWeapon)
		|| NewWeapon == OldWeapon
		|| !IsValid(NewWeapon->WeaponData))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UWeaponData* NewWeaponData = NewWeapon->WeaponData;
	if (!NewWeaponData)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const bool bAuthority         = HasAuthority(&CurrentActivationInfo);
	const bool bLocallyControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();

	CyclingWeaponData = NewWeaponData;

	Combat->UnEquipWeapon(OldWeapon);
	Combat->EquipWeapon(NewWeapon);

	/* 【播放切换表现】
	* 8. 本地控制端播放 NewWeaponData 的 FP 手臂 EquipMontage，并在新武器
	*    FirstPersonMesh 上播放武器 EquipMontage；仅作本地表现，不驱动权威结算。*/
	if (bLocallyControlled)
	{
		PlayFirstPersonMontage(NewWeaponData);
	}

	/* 9. 服务器通过 PlayMontageAndWait 播放 TP 角色 EquipMontage，同时处理新武器
	*    ThirdPersonMesh 的 EquipMontage；实现时需明确模拟代理的武器动画复制路径。*/
	if (!bAuthority)
	{
		return;
	}

	PlayThirdPersonMontage(NewWeaponData);
}

void UGA_CycleWeapon::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                                 const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsLocallyControlled())
	{
		AActor* AvatarActor = CurrentActorInfo ? CurrentActorInfo->AvatarActor.Get() : nullptr;
		USkeletalMeshComponent* CharacterFPMesh = IsValid(AvatarActor)
			? IPlayerInterface::Execute_GetFirstPersonArms(AvatarActor)
			: nullptr;
		UAnimInstance* AnimInstance = IsValid(CharacterFPMesh)
			? CharacterFPMesh->GetAnimInstance()
			: nullptr;
		UAnimMontage* Montage = IsValid(CyclingWeaponData)
			? CyclingWeaponData->FirstPersonMontages.EquipMontage
			: nullptr;

		if (IsValid(Montage)
			&& IsValid(AnimInstance)
			&& AnimInstance->Montage_IsPlaying(Montage))
		{
			AnimInstance->Montage_Stop(0.1f, Montage);
		}
	}

	CyclingWeaponData = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_CycleWeapon::PlayFirstPersonMontage(UWeaponData* NewWeaponData)
{
	if (!CurrentActorInfo
		|| !IsValid(NewWeaponData)
		|| !IsValid(NewWeaponData->FirstPersonMontages.EquipMontage))
	{
		return;
	}

	AActor* AvatarActor = CurrentActorInfo->AvatarActor.Get();
	USkeletalMeshComponent* CharacterFPMesh = IsValid(AvatarActor)
		? IPlayerInterface::Execute_GetFirstPersonArms(AvatarActor)
		: nullptr;
	UAnimInstance* AnimInstance = IsValid(CharacterFPMesh)
		? CharacterFPMesh->GetAnimInstance()
		: nullptr;
	if (!IsValid(AnimInstance))
	{
		return;
	}

	AnimInstance->Montage_Play(NewWeaponData->FirstPersonMontages.EquipMontage);
}

void UGA_CycleWeapon::PlayThirdPersonMontage(UWeaponData* NewWeaponData)
{
	UAnimMontage* Montage = IsValid(NewWeaponData)
		? NewWeaponData->ThirdPersonMontages.EquipMontage
		: nullptr;
	if (!IsValid(Montage))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	UAbilityTask_PlayMontageAndWait* Task =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this,
			NAME_None,
			Montage,
			1.f,
			NAME_None,
			/*bStopWhenAbilityEnds=*/true,
			1.f);

	if (!Task)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	Task->OnCompleted.AddDynamic(this, &UGA_CycleWeapon::OnServerCycleCompleted);
	Task->OnCancelled.AddDynamic(this, &UGA_CycleWeapon::OnServerCycleCancelled);
	Task->OnInterrupted.AddDynamic(this, &UGA_CycleWeapon::OnServerCycleCancelled);

	Task->ReadyForActivation();
}

void UGA_CycleWeapon::OnServerCycleCompleted()
{
	if (!IsActive())
	{
		return;
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_CycleWeapon::OnServerCycleCancelled()
{
	if (!IsActive())
	{
		return;
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
