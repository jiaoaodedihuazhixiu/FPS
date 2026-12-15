// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/GA_Dash_Base.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Character/GASCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/RepLayout.h"
#include "Tags/FPSTags.h"

UGA_Dash_Base::UGA_Dash_Base()
{
	/* Defaults */
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	ReplicationPolicy  = EGameplayAbilityReplicationPolicy::ReplicateNo;
	
	/* Input ID */
	InputID = EFPSInputID::Dash;
	
	/* Tags */
	SetAssetTags(FGameplayTagContainer(FPSTags::Ability_Movement_Dash.GetTag()));
	
	ActivationOwnedTags.AddTag(FPSTags::State_Dashing.GetTag());
	
	ActivationBlockedTags.AddTag(FPSTags::State_Dashing.GetTag());
	ActivationBlockedTags.AddTag(FPSTags::State_Dead.GetTag());
}

bool UGA_Dash_Base::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(
		Handle, ActorInfo, 
		SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	
	const ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character)
	{
		return false;
	}

	if (Character->IsCrouched())
	{
		return false;
	}
	
	const UBaseAttributeSet* Attribute = ActorInfo->AbilitySystemComponent->GetSet<UBaseAttributeSet>();
	if (!Attribute)
	{
		return false;
	}
	
	if (Attribute->GetStamina() < FMath::Abs(DashCostStamina))
	{
		return false;
	}
	
	return true;
}

void UGA_Dash_Base::OnDashFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGA_Dash_Base::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle, 
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, 
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	/* 冲刺方向由输入端（UCombat::Initiate_Dash）通过 payload 传入，
	 * 客户端预测与服务器权威激活读到的是同一个向量，不会再互相拉扯 */
	FVector Direction = FVector::ZeroVector;
	if (TriggerEventData && TriggerEventData->TargetData.Num() > 0)
	{
		if (const FGameplayAbilityTargetData_LocationInfo* LocationInfo =
			static_cast<const FGameplayAbilityTargetData_LocationInfo*>(TriggerEventData->TargetData.Get(0)))
		{
			Direction = LocationInfo->SourceLocation.LiteralTransform.GetLocation();
		}
	}

	/* 兜底：payload 缺失时（如服务器自触发），用两端同步过的当前加速度 */
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetCharacterMovement()->GetCurrentAcceleration();
	}
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector();
	}

	Direction = Direction.GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}
	
	const UBaseAttributeSet* Attribute = ActorInfo->AbilitySystemComponent->GetSet<UBaseAttributeSet>();
	if (!Attribute)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	float ClampedVelocity = Attribute->GetMaxWalkSpeed();
	
	UAbilityTask_ApplyRootMotionConstantForce* DashTask = 
		UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this,
			NAME_None,
			Direction,
			DashStrength,
			DashDuration,
			false,                                          // bIsAdditive
			nullptr,                                        // StrengthOverTime 曲线（可挂曲线做前快后慢）
			ERootMotionFinishVelocityMode::ClampVelocity,  // 结束时保留速度，冲出惯性
			FVector::ZeroVector,
			ClampedVelocity,
			false                                           // bEnableGravity
		);
	
	DashTask->OnFinish.AddDynamic(this, &UGA_Dash_Base::OnDashFinished);
	DashTask->ReadyForActivation();
}

void UGA_Dash_Base::EndAbility(
	const FGameplayAbilitySpecHandle Handle, 
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, 
	bool bReplicateEndAbility, 
	bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UGameplayEffect* UGA_Dash_Base::GetCooldownGameplayEffect() const
{
	if (DashCooldown)
	{
		return DashCooldown.GetDefaultObject();
	}
	return Super::GetCooldownGameplayEffect();
}

UGameplayEffect* UGA_Dash_Base::GetCostGameplayEffect() const
{
	if (DashCost)
	{
		return DashCost.GetDefaultObject();
	}
	return Super::GetCostGameplayEffect();
}

void UGA_Dash_Base::ApplyCooldown(
	const FGameplayAbilitySpecHandle Handle, 
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	UGameplayEffect* Cooldown = GetCooldownGameplayEffect();
	
	if (!Cooldown) { return; }
	FGameplayEffectSpecHandle CooldownSpec = 
		MakeOutgoingGameplayEffectSpec(Cooldown->GetClass(), GetAbilityLevel());
	
	if (CooldownSpec.IsValid())
	{
		CooldownSpec.Data->SetSetByCallerMagnitude(
			FPSTags::Cooldown_Dash.GetTag(), DashCooldownDuration);
		
		ApplyGameplayEffectSpecToOwner(
			Handle,
			ActorInfo,
			ActivationInfo,
			CooldownSpec);
	}
}

void UGA_Dash_Base::ApplyCost(
	const FGameplayAbilitySpecHandle Handle, 
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	UGameplayEffect* Cost = GetCostGameplayEffect();
	if (!Cost) { return; }
	
	FGameplayEffectSpecHandle CostSpec =
		MakeOutgoingGameplayEffectSpec(Cost->GetClass(), GetAbilityLevel());
	
	if (CostSpec.IsValid())
	{
		CostSpec.Data->SetSetByCallerMagnitude(
		FPSTags::Data_Cost_Dash.GetTag(), DashCostStamina);
		
		ApplyGameplayEffectSpecToOwner(
			Handle,
			ActorInfo,
			ActivationInfo,
			CostSpec);
	}
}
