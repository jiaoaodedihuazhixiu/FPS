// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/GA_Reload_Base.h"

#include "Interface/PlayerInterface.h"
#include "Tags/FPSTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"


UGA_Reload_Base::UGA_Reload_Base()
{
	/* Defaults */
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted; 
	ReplicationPolicy  = EGameplayAbilityReplicationPolicy::ReplicateNo;
	
	InputID = EFPSInputID::Reload;
	
	/* Tags */
	SetAssetTags(FGameplayTagContainer(FPSTags::Ability_Weapon_Reload.GetTag()));
	
	ActivationOwnedTags.AddTag(FPSTags::State_Reloading.GetTag());

	ActivationBlockedTags.AddTag(FPSTags::State_Dashing.GetTag());
	ActivationBlockedTags.AddTag(FPSTags::State_Dead.GetTag());
	ActivationBlockedTags.AddTag(FPSTags::State_Cycling.GetTag());
	
	CancelAbilitiesWithTag.AddTag(FPSTags::Ability_Weapon_Fire.GetTag());
	CancelAbilitiesWithTag.AddTag(FPSTags::Ability_Weapon_Aim.GetTag());
}

bool UGA_Reload_Base::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(
		Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();
	if (!Spec)
	{
		return false;
	}

	AWeapon* Weapon = Cast<AWeapon>(Spec->SourceObject);
	UWeaponData* WeaponData = Weapon ? Weapon->WeaponData : nullptr;

	return Weapon
		&& WeaponData
		&& Weapon->CanReload();
}

void UGA_Reload_Base::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                      const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                      const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// 缓存本次 ReloadingWeapon
	const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();

	ReloadingWeapon = Spec ? Cast<AWeapon>(Spec->SourceObject) : nullptr;
	ReloadingWeaponData = ReloadingWeapon ? ReloadingWeapon->WeaponData : nullptr;

	if (!ReloadingWeapon
		|| !ReloadingWeaponData
		|| !ReloadingWeapon->CanReload())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	const bool bHasAuthority = HasAuthority(&CurrentActivationInfo);
	const bool bIsLocalControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();
	
	// 播放换弹表现
	if (bIsLocalControlled)
	{
		PlayFirstPersonMontage();
	}
	
	// 服务器端
	if (!bHasAuthority)
	{
		return;
	}

	PlayThirdPersonMontage();
}

void UGA_Reload_Base::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// 服务器可能在第一人称 Montage 自然结束前提交换弹并结束 GA。
	// 客户端收到结束复制后，主动混出残余的第一人称动画。
	if (CurrentActorInfo && CurrentActorInfo->IsLocallyControlled())
	{
		UAnimMontage* Montage = ReloadingWeaponData
			? ReloadingWeaponData->FirstPersonMontages.ReloadMontage
			: nullptr;
		USkeletalMeshComponent* Mesh = CurrentActorInfo->AvatarActor.IsValid()
			? IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get())
			: nullptr;
		UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;

		if (IsValid(Montage) && AnimInstance && AnimInstance->Montage_IsPlaying(Montage))
		{
			AnimInstance->Montage_Stop(0.1f, Montage);
		}

		UAnimMontage* WeaponMontage = ReloadingWeaponData
			? ReloadingWeaponData->WeaponMontages.ReloadMontage
			: nullptr;
		USkeletalMeshComponent* WeaponMesh = IsValid(ReloadingWeapon)
			? ReloadingWeapon->GetFirstPersonMesh()
			: nullptr;
		UAnimInstance* WeaponAnimInstance = WeaponMesh ? WeaponMesh->GetAnimInstance() : nullptr;

		if (IsValid(WeaponMontage) && WeaponAnimInstance && WeaponAnimInstance->Montage_IsPlaying(WeaponMontage))
		{
			WeaponAnimInstance->Montage_Stop(0.1f, WeaponMontage);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_Reload_Base::PlayFirstPersonMontage()
{
	UAnimMontage* Montage = ReloadingWeaponData ? ReloadingWeaponData->FirstPersonMontages.ReloadMontage : nullptr;
	USkeletalMeshComponent* Mesh = IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get());
	USkeletalMeshComponent* WeaponMesh = ReloadingWeapon->GetFirstPersonMesh();
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	
	// 第一人称仅作表现。播放失败不影响服务器完成换弹。
	if (!Montage || !AnimInstance || !WeaponMesh)
	{
		return;
	}
	
	if (AnimInstance->Montage_Play(Montage) <= 0.f)
	{
		return;
	}

	PlayWeaponMontage(WeaponMesh);

	// 不绑定第一人称结束回调。GA 统一由服务器 CommitReload 后结束并复制到客户端。
}

void UGA_Reload_Base::PlayThirdPersonMontage()
{
	UAnimMontage* Montage = ReloadingWeaponData ? ReloadingWeaponData->ThirdPersonMontages.ReloadMontage : nullptr;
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
			true,
			1.f
		);

	if (!Task)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	Task->OnCompleted.AddDynamic(this, &UGA_Reload_Base::OnServerReloadCompleted);
	Task->OnInterrupted.AddDynamic(this, &UGA_Reload_Base::OnServerReloadCancelled);
	Task->OnCancelled.AddDynamic(this, &UGA_Reload_Base::OnServerReloadCancelled);
	Task->ReadyForActivation();

	PlayWeaponMontage(ReloadingWeapon->GetThirdPersonMesh());
}

void UGA_Reload_Base::OnServerReloadCompleted()
{
	if (!IsActive())
	{
		return;
	}

	if (!IsValid(ReloadingWeapon)
		|| !IsValid(ReloadingWeaponData)
		|| !ReloadingWeapon->CanReload())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	ReloadingWeapon->CommitReload();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_Reload_Base::OnServerReloadCancelled()
{
	if (!IsActive())
	{
		return;
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGA_Reload_Base::PlayWeaponMontage(USkeletalMeshComponent* WeaponMesh)
{
	if (!WeaponMesh)
	{
		return;
	}
	
	UAnimMontage* Montage = ReloadingWeaponData ? ReloadingWeaponData->WeaponMontages.ReloadMontage : nullptr;
	if (!IsValid(Montage))
	{
		return;
	}
	
	WeaponMesh->GetAnimInstance()->Montage_Play(Montage);
}
