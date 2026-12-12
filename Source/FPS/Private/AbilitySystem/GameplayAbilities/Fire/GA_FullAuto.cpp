// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/Fire/GA_FullAuto.h"

#include "Interface/PlayerInterface.h"

/* 全自动不需要使用cooldown */
UGA_FullAuto::UGA_FullAuto() = default;

void UGA_FullAuto::StartFire()
{
	Super::StartFire();
	
	if (!GetWorld()) { return; }
	
	GetWorld()->GetTimerManager().SetTimer(
		FireTimerHandle,
		this,
		&UGA_FullAuto::OnFireTimer,
		CurrentWeaponData ? 1.f / CurrentWeaponData->FireRatePerSecond : 0.1f,
		true);
	
}

void UGA_FullAuto::StopFire()
{
	if (!GetWorld()) { return; }
	GetWorld()->GetTimerManager().ClearTimer(FireTimerHandle);
	
	Super::StopFire();
}

void UGA_FullAuto::OnFireTimer()
{
	if (!IsActive())
	{
		GetWorld()->GetTimerManager().ClearTimer(FireTimerHandle);
		return;
	}
	
	FireOnce();
}

void UGA_FullAuto::PlayFirstPersonMontage()
{
	Super::PlayFirstPersonMontage();
	
	/* 全自动需要射速来调整蒙太奇速率 */
	bIsLocallyControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();
	if (bIsLocallyControlled)
	{
		UAnimMontage* FireMontage = CurrentWeaponData ? CurrentWeaponData->FirstPersonMontages.FireMontage: nullptr;
		USkeletalMeshComponent* FP_Mesh = IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get());
		if (IsValid(FireMontage) && IsValid(FP_Mesh))
		{
			const float FireInterval = 1.f / CurrentWeaponData->FireRatePerSecond;
			const float PlayRate = FireMontage->GetSectionLength(0) / FireInterval;
			FP_Mesh->GetAnimInstance()->Montage_Play(FireMontage, PlayRate);
		}
	}
}

void UGA_FullAuto::EndFirstPersonMontage()
{
	Super::EndFirstPersonMontage();
	
	bIsLocallyControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();
	if (bIsLocallyControlled)
	{
		UAnimMontage* FireMontage = CurrentWeaponData ? CurrentWeaponData->FirstPersonMontages.FireMontage: nullptr;
		USkeletalMeshComponent* FP_Mesh = IPlayerInterface::Execute_GetFirstPersonArms(CurrentActorInfo->AvatarActor.Get());
		if (IsValid(FireMontage) && IsValid(FP_Mesh))
		{
			/* 不给全自动混出时间 */
			FP_Mesh->GetAnimInstance()->Montage_Stop(0.0f, FireMontage);
		}
	}
}
