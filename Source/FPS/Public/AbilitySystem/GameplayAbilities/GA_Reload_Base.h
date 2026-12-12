// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GA_Base.h"
#include "Weapon/Weapon.h"
#include "GA_Reload_Base.generated.h"

/**
 * 
 */
UCLASS()
class FPS_API UGA_Reload_Base : public UGA_Base
{
	GENERATED_BODY()
	
public:
	UGA_Reload_Base();
	
	UPROPERTY()
	AWeapon* ReloadingWeapon;
	
	UPROPERTY()
	UWeaponData* ReloadingWeaponData;
	
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;	
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual void PlayFirstPersonMontage();
	virtual void PlayThirdPersonMontage();
	virtual void PlayWeaponMontage(USkeletalMeshComponent* WeaponMesh);

	void OnFirstPersonMontageEnded(UAnimMontage* EndedMontage, bool bInterrupted);

	UFUNCTION()
	void OnServerReloadCompleted();

	UFUNCTION()
	void OnServerReloadCancelled();
};
