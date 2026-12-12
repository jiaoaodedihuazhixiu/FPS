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
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGA_Reload_Base::PlayFirstPersonMontage()
{
	UAnimMontage* Montage = ReloadingWeaponData ? ReloadingWeaponData->FirstPersonMontages.ReloadMontage : nullptr;
	USkeletalMeshComponent* Mesh = IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get());
	USkeletalMeshComponent* WeaponMesh = ReloadingWeapon->GetFirstPersonMesh();
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	
	if (!Montage || !AnimInstance || !WeaponMesh)
	{
		if (!HasAuthority(&CurrentActivationInfo))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		}
		return;
	}
	
	if (AnimInstance->Montage_Play(Montage) <= 0.f)
	{
		if (!HasAuthority(&CurrentActivationInfo))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		}
		return;
	}

	PlayWeaponMontage(WeaponMesh);

	// 主机的第一人称仅作表现，由服务器第三人称 Montage 控制 GA。
	if (!HasAuthority(&CurrentActivationInfo))
	{
		FOnMontageEnded EndDelegate;
		EndDelegate.BindUObject(this, &UGA_Reload_Base::OnFirstPersonMontageEnded);
		AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);
	}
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

void UGA_Reload_Base::OnFirstPersonMontageEnded(UAnimMontage* EndedMontage, bool bInterrupted)
{
	if (!IsActive() || !IsValid(ReloadingWeaponData))
	{
		return;
	}

	const UAnimMontage* ExpectedMontage = ReloadingWeaponData->FirstPersonMontages.ReloadMontage;
	if (EndedMontage != ExpectedMontage)
	{
		return;
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bInterrupted);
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
