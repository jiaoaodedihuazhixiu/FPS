// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/Fire/GA_SemiAuto.h"

#include "Interface/PlayerInterface.h"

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
