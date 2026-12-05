// Copyright Druid Mechanics


#include "AbilitySystem/GameplayAbilities/Fire/GA_Fire_Base.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "Component/Combat.h"
#include "Interface/PlayerInterface.h"
#include "Tags/FPSTags.h"
#include "Weapon/Weapon.h"

UGA_Fire_Base::UGA_Fire_Base()
{
	/* Defaults */
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;      
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;       
	ReplicationPolicy  = EGameplayAbilityReplicationPolicy::ReplicateNo;        
	
	InputID = EFPSInputID::Fire;
	
	/* Tags */
	SetAssetTags(FGameplayTagContainer(FPSTags::Ability_Weapon_Fire.GetTag()));
	
	ActivationOwnedTags.AddTag(FPSTags::State_Firing.GetTag());
	
	ActivationBlockedTags.AddTag(FPSTags::State_Dashing.GetTag());
	ActivationBlockedTags.AddTag(FPSTags::State_Dead.GetTag());
	ActivationBlockedTags.AddTag(FPSTags::State_Reloading.GetTag());
}

bool UGA_Fire_Base::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayTagContainer* SourceTags,
		const FGameplayTagContainer* TargetTags,
		OUT FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AWeapon* Weapon = ResolveWeapon(ActorInfo);
	if (!Weapon) { return false; }

	const UWeaponData* WeaponData = Weapon->WeaponData;
	if (!WeaponData) { return false; }

	// 如果以后按枪种拆能力，这里比对 WeaponType（现在 AWeapon::WeaponType 是 protected 没 getter）
	
	return true;
}

void UGA_Fire_Base::ActivateAbility(
		const FGameplayAbilitySpecHandle Handle, 
		const FGameplayAbilityActorInfo* ActorInfo, 
		const FGameplayAbilityActivationInfo ActivationInfo, 
		const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	AWeapon* Weapon = ResolveWeapon(ActorInfo);
	UWeaponData* WeaponData = ResolveWeaponData(ActorInfo);
	
	if (!WeaponData || !Weapon)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	CurrentWeapon = Weapon;
	CurrentWeaponData = WeaponData;
	
	// 先挂监听再开火：StartFire 里若因弹药耗尽直接 EndAbility，
	// 任务会随能力一起回收，不会留下"能力已结束、任务还在等"的孤儿。
	StartFire();
	if (!IsActive())
	{
		return;
	}
	
	UAbilityTask_WaitInputRelease* ReleaseTask =
		UAbilityTask_WaitInputRelease::WaitInputRelease(this, /*bTestAlreadyReleased=*/true);
	
	/* 
	 * WaitReleased
	 * 这个任务等的不是 Enhanced Input 的 Completed，而是 ASC 的通用复制事件 InputReleased。
	 * 唯一合法的触发路径是：ASC->AbilityLocalInputReleased(InputID)
	 *     AbilityLocalInputReleased
	 *         → InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputReleased)
	 *         → 本任务注册在 AbilityReplicatedEventDelegate 上的 OnReleaseCallback
	 *         → OnRelease(TimeHeld)
	 * 所以 GA 的 spec 必须带 InputID，且按键要经 ASC 转发（见 UCombat::Initiate_Fire_*）。
	 * 靠蓝图 TryActivateAbility / SendGameplayEvent 激活的话，这条链根本不会被踩到。
	 *
	 * bTestAlreadyReleased = true：激活瞬间若 Spec->InputPressed 已经是 false
	 * （说明这次不是"按住"触发的），任务立刻回调，效果退化成"打一发就结束"，
	 * 而不是把 State.Firing 卡在身上等一个永远不来的松手。
	 */
	if (ReleaseTask)
	{
		ReleaseTask->OnRelease.AddDynamic(this, &UGA_Fire_Base::OnInputReleased);
		ReleaseTask->ReadyForActivation();
	}
}

void UGA_Fire_Base::OnInputReleased(float TimeHeld)
{
	// 松手 = 停火。TimeHeld 目前没用，留给蓄力 / 三连发计数。
	StopFire();
}

void UGA_Fire_Base::EndAbility(const FGameplayAbilitySpecHandle Handle, 
                               const FGameplayAbilityActorInfo* ActorInfo, 
                               const FGameplayAbilityActivationInfo ActivationInfo,
                               bool bReplicateEndAbility,
                               bool bWasCancelled)
{
	EndFirstPersonMontage();
	
	Super::EndAbility(
		Handle, 
		ActorInfo, 
		ActivationInfo, 
		bReplicateEndAbility, 
		bWasCancelled);
}

void UGA_Fire_Base::FireOnce()
{
	// 实现顺序是倒着来的
	// ①
	// 弹药不够 → StopFire() + EndAbility，直接 return
	// 开火本身不再使用CommitCost, 但还会沿用Cooldown
	
	if (!CurrentWeapon->HasAmmo())
	{
		// TODO: 本地端播 DryFire 音效（Event.Weapon.DryFire）
		StopFire();
		return;
	}
	
	// ② 
	// 先只做服务器打射线，再做两端各打一次射线
	// 现在已经改成传起点
	// HasAuthority：服务器校验 + SpawnActor(子弹) + 把伤害Spec交给子弹
	// 为减轻服务器压力，需要本地打一条射线来完成表现
	if (!IsValid(CurrentWeapon)) { return; }

	const bool bAuthority         = HasAuthority(&CurrentActivationInfo);
	const bool bLocallyControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();

	PlayFirstPersonMontage();
	
	// 只在本机客户端跑：用真实相机视点打表现层射线，并把视点上报给服务器
	if (!bAuthority && bLocallyControlled)
	{
		APlayerController* LocalPC = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
		if (LocalPC)
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			LocalPC->GetPlayerViewPoint(ViewLocation, ViewRotation);   // CameraManager 的真实 POV
			
			FHitResult PredictedHit;
			CurrentWeapon->WeaponTrace(PredictedHit, ViewLocation, ViewRotation.Vector());
			PlayFirstPersonPresentationLayer(PredictedHit);
			
			/* 上报视点供服务器权威射线使用。Reliable RPC 保证按序到达，
			 * 仅激活后的第一发可能先于上报执行（见服务器分支的兜底） */
			CurrentWeapon->ServerWeaponStartViewPoint(ViewLocation, ViewRotation.Vector());
		}
	}
	
	// 服务器端
	if (!bAuthority) { return; }
	
	FVector ViewLocation;
	FVector ViewDirection;
	bool bHasViewpoint = false;
	
	if (bLocallyControlled)
	{
		// Listen Server 主机自己：本地相机就是真实视点，直接用
		APlayerController* PC = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
		if (PC)
		{
			FRotator ViewRotation;
			PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
			ViewDirection = ViewRotation.Vector();
			bHasViewpoint = true;
		}
	}
	else if (!CurrentWeapon->ClientViewLocation.IsZero())
	{
		// 远程客户端：用它上报、经过校验的视点
		ViewLocation  = CurrentWeapon->ClientViewLocation;
		ViewDirection = CurrentWeapon->ClientViewDirection;
		bHasViewpoint = true;
	}
	// else：第一发的上报 RPC 还没到，bHasViewpoint 保持 false，退回无参版本地视点兜底

	FHitResult ServerHit;
	if (bHasViewpoint)
	{
		CurrentWeapon->WeaponTrace(ServerHit, ViewLocation, ViewDirection);
	}
	else
	{
		CurrentWeapon->WeaponTrace(ServerHit);
	}
	PlayThirdPersonPresentationLayer(ServerHit);
	
	// 权威端伤害结算：命中的目标没有 ASC 时 GE 会静默失败（见 ApplyDamageEffect 内日志）
	if (ServerHit.bBlockingHit)
	{
		ApplyDamageEffect(ServerHit);
	}
	
	CurrentWeapon->ConsumeAmmo();   // 权威扣弹，OnRep 同步给客户端
}

EPhysicalSurface UGA_Fire_Base::GetImpactSurfaceType(const FHitResult& Hit)
{
	return Hit.PhysMaterial.IsValid() ? Hit.PhysMaterial->SurfaceType.GetValue() : SurfaceType_Default;
}

void UGA_Fire_Base::PlayFirstPersonPresentationLayer(const FHitResult& Hit)
{
	CurrentWeapon->FireEffect(Hit.ImpactPoint, Hit.ImpactNormal, GetImpactSurfaceType(Hit), true);
}

void UGA_Fire_Base::PlayThirdPersonPresentationLayer(const FHitResult& Hit)
{
	UAbilitySystemComponent* ASC = CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC) { return; }
	
	FGameplayCueParameters Params;

	// Instigator = OwnerActor(PlayerState)，EffectCauser = AvatarActor(角色)
	ASC->InitDefaultGameplayCueParameters(Params);

	// ① 命中点 ② 命中法线：这两个是引擎给 cue 留的正规槽位
	Params.Location = FVector_NetQuantize10(Hit.ImpactPoint);
	Params.Normal   = FVector_NetQuantizeNormal(Hit.ImpactNormal);
	Params.RawMagnitude = static_cast<float>(GetImpactSurfaceType(Hit));

	Params.AbilityLevel = GetAbilityLevel();
	if (IsValid(CurrentWeapon))
	{
		Params.EffectCauser = CurrentWeapon;   // 覆盖掉默认的 AvatarActor
	}

	ASC->ExecuteGameplayCue(FPSTags::GameplayCue_Fire_ThirdPerson.GetTag(), Params);
}

void UGA_Fire_Base::StartFire()
{
	const bool bAuthority = K2_HasAuthority();
	GEngine->AddOnScreenDebugMessage(-1, 3.f,
		bAuthority ? FColor::Red : FColor::Green,
		bAuthority ? TEXT("StartFire: 服务器") : TEXT("StartFire: 客户端"));
	FireOnce();
}

void UGA_Fire_Base::StopFire()
{
	/* 松手时能力可能已经被别的原因结束了（换弹 Cancel、死亡、弹药耗尽）。
	 * 重复 EndAbility 会让 ActivationOwnedTags / BlockedAbilityTags 的计数漂移，
	 * 表现成"有时候能挡、有时候挡不住"，所以先判活。 */
	if (!IsActive()) { return; }
	
	const bool bAuthority = K2_HasAuthority();
	GEngine->AddOnScreenDebugMessage(-1, 3.f,
		bAuthority ? FColor::Red : FColor::Green,
		bAuthority ? TEXT("StopFire: 服务器") : TEXT("StopFire: 客户端"));
	
	EndAbility(CurrentSpecHandle, 
		CurrentActorInfo, 
		CurrentActivationInfo, 
		true, 
		false);
}


AWeapon* UGA_Fire_Base::ResolveWeapon(const FGameplayAbilityActorInfo* ActorInfo) const
{
	if (!ActorInfo) { return nullptr; }
	
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	if (!Avatar) { return nullptr; }

	UCombat* Combat = Avatar->FindComponentByClass<UCombat>();
	return Combat ? Combat->GetCurrentWeapon() : nullptr;
}

UWeaponData* UGA_Fire_Base::ResolveWeaponData(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AWeapon* Weapon = ResolveWeapon(ActorInfo);
	return Weapon ? Weapon->WeaponData : nullptr;
}

void UGA_Fire_Base::PlayFirstPersonMontage()
{
	bIsLocallyControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();
}

void UGA_Fire_Base::EndFirstPersonMontage()
{
	bIsLocallyControlled = CurrentActorInfo && CurrentActorInfo->IsLocallyControlled();
}

void UGA_Fire_Base::ApplyDamageEffect(const FHitResult& Hit)
{
	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(
		DamageEffect, GetAbilityLevel());
	
	if (!SpecHandle.IsValid()) { return; }
	float Damage = CurrentWeaponData ? CurrentWeaponData->DamagePerAmmo * (-1) : 0;
	SpecHandle.Data->SetSetByCallerMagnitude(
		FPSTags::Data_Damage.GetTag(), 
		Damage);
	
	const FGameplayAbilityTargetDataHandle TargetData =
	UAbilitySystemBlueprintLibrary::AbilityTargetDataFromHitResult(Hit);
	
	ApplyGameplayEffectSpecToTarget(
		CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, 
		SpecHandle, TargetData);
}
