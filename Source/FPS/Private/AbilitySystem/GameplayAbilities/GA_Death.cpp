// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/GA_Death.h"

#include "Tags/FPSTags.h"

UGA_Death::UGA_Death()
{
	/* Defaults */
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ReplicationPolicy  = EGameplayAbilityReplicationPolicy::ReplicateNo;

	/* Tags */
	SetAssetTags(FGameplayTagContainer(FPSTags::Ability_Death.GetTag()));

	ActivationBlockedTags.AddTag(FPSTags::State_Dead.GetTag());
}

void UGA_Death::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
