// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/Fire/GA_SemiAuto.h"

#include "Interface/PlayerInterface.h"
#include "Tags/FPSTags.h"

void UGA_SemiAuto::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                                   const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (SemiAutoCooldownEffect)
	{
		FGameplayEffectSpecHandle CooldownEffectSpec =
			MakeOutgoingGameplayEffectSpec(SemiAutoCooldownEffect, GetAbilityLevel());
		
		if (CooldownEffectSpec.IsValid())
		{
			const UWeaponData* Data = CurrentWeaponData ? CurrentWeaponData : ResolveWeaponData(ActorInfo);
			const float FireInterval = (Data && Data->FireRatePerSecond > 0.f)
				? 1.f / Data->FireRatePerSecond : 0.25f;
			
			CooldownEffectSpec.Data->SetSetByCallerMagnitude(
			FPSTags::Cooldown_SemiAuto.GetTag(),   // 需要在 FPSTags 里加这个 native tag
			FireInterval);
			
			ApplyGameplayEffectSpecToOwner(
				CurrentSpecHandle,
				CurrentActorInfo,
				CurrentActivationInfo,
				CooldownEffectSpec);
		}
	}
			
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

bool UGA_SemiAuto::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const 
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;
	if (!CheckCooldown(Handle, ActorInfo, OptionalRelevantTags)) return false;
	return true;
}

void UGA_SemiAuto::PlayFirstPersonMontage()
{
	Super::PlayFirstPersonMontage();
	
	/* 半自动不需要射速调整蒙太奇速率 */
	if (bIsLocallyControlled)
	{
		UAnimMontage* FireMontage = CurrentWeaponData ? CurrentWeaponData->FirstPersonMontages.FireMontage: nullptr;
		USkeletalMeshComponent* FP_Mesh = IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get());
		if (IsValid(FireMontage) && IsValid(FP_Mesh))
		{
			FP_Mesh->GetAnimInstance()->Montage_Play(FireMontage);
		}
	}
}

void UGA_SemiAuto::EndFirstPersonMontage()
{
	Super::EndFirstPersonMontage();
	
	if (bIsLocallyControlled)
	{
		UAnimMontage* FireMontage = CurrentWeaponData ? CurrentWeaponData->FirstPersonMontages.FireMontage: nullptr;
		USkeletalMeshComponent* FP_Mesh = IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get());
		if (IsValid(FireMontage) && IsValid(FP_Mesh))
		{
			/* 半自动需要混出时间 */
			FP_Mesh->GetAnimInstance()->Montage_Stop(0.1f, FireMontage);
		}
	}
}

UGameplayEffect* UGA_SemiAuto::GetCooldownGameplayEffect() const
{
	if (SemiAutoCooldownEffect)
	{
		return SemiAutoCooldownEffect.GetDefaultObject();
	}
	return Super::GetCooldownGameplayEffect();
}
