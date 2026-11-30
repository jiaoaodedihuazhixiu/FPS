// Copyright Druid Mechanics


#include "AbilitySystem/GameplayCues/Burst/GC_Fire_ThirdPerson.h"

#include "Component/Combat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Interface/PlayerInterface.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "Tags/FPSTags.h"
#include "Weapon/Weapon.h"
#include "Weapon/Data/WeaponData.h"

UGC_Fire_ThirdPerson::UGC_Fire_ThirdPerson()
{
	/* Defaults */
	// Burst = 一次性表现，不需要实例化状态。
	// 服务器 ExecuteGameplayCue 时多播给所有模拟代理；
	// 拥有者客户端靠预测本地先执行，服务器广播带 prediction key 会自动去重，不会播两遍。

	/* Tags */
	// 硬约定：tag 必须在 GameplayCue. 根下，否则 GameplayCueManager 直接拒绝匹配。
	// 用 native tag 而不是手写字符串 —— 拼错是编译错误，不是运行时静默不触发。
	GameplayCueTag = FPSTags::GameplayCue_Fire_ThirdPerson.GetTag();
}

bool UGC_Fire_ThirdPerson::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	if (!IsValid(Target))
	{
		return false;
	}

	/* 与 GA_Fire_Base::ResolveWeapon 同一条解析路径：Target(角色) → Combat 组件 → 当前武器 → 武器数据 */
	const UCombat* Combat = Target->FindComponentByClass<UCombat>();
	const AWeapon* Weapon = Combat ? Combat->GetCurrentWeapon() : nullptr;
	const UWeaponData* WeaponData = IsValid(Weapon) ? Weapon->WeaponData : nullptr;

	PlayThirdPersonMontage(Target, WeaponData);
	PlayFireSound(Target, Weapon, WeaponData);
	PlayMuzzleFlash(Weapon, WeaponData);

	return Super::OnExecute_Implementation(Target, Parameters);
}

void UGC_Fire_ThirdPerson::PlayThirdPersonMontage(AActor* Target, const UWeaponData* WeaponData) const
{
	if (!IsValid(WeaponData) || !Target->Implements<UPlayerInterface>())
	{
		return;
	}

	USkeletalMeshComponent* ThirdPersonMesh = IPlayerInterface::Execute_GetThirdPersonMesh(Target);
	UAnimMontage* FireMontage = WeaponData->ThirdPersonMontages.FireMontage;

	if (!IsValid(ThirdPersonMesh) || !IsValid(FireMontage))
	{
		return;
	}

	if (UAnimInstance* AnimInstance = ThirdPersonMesh->GetAnimInstance())
	{
		AnimInstance->Montage_Play(FireMontage);
	}
}

void UGC_Fire_ThirdPerson::PlayFireSound(AActor* Target, const AWeapon* Weapon, const UWeaponData* WeaponData) const
{
	if (!IsValid(WeaponData) || !IsValid(WeaponData->FireSound))
	{
		return;
	}

	/* 优先枪口位置，拿不到武器就退到角色位置。
	 * 注意：拥有者客户端也会走到这里。目前第一人称链路没有自己的开火音效，
	 * 所以全员播这一个是对的；将来 FP 侧自己播音效后，
	 * 这里要加 Cast<APawn>(Target)->IsLocallyControlled() 判断，避免双声道。 */
	FVector Location = Target->GetActorLocation();
	if (IsValid(Weapon) && IsValid(Weapon->GetThirdPersonMesh()))
	{
		Location = Weapon->GetThirdPersonMesh()->GetSocketLocation(WeaponData->MuzzleSocketName);
	}

	UGameplayStatics::PlaySoundAtLocation(Target, WeaponData->FireSound, Location);
}

void UGC_Fire_ThirdPerson::PlayMuzzleFlash(const AWeapon* Weapon, const UWeaponData* WeaponData) const
{
	if (!IsValid(WeaponData) || !IsValid(WeaponData->MuzzleFlash) || !IsValid(Weapon))
	{
		return;
	}

	USkeletalMeshComponent* WeaponMesh = Weapon->GetThirdPersonMesh();
	if (!IsValid(WeaponMesh))
	{
		return;
	}

	// 挂在武器 TP 网格的枪口上，跟随武器动画；拥有者端武器网格不渲染，特效自然不可见
	UNiagaraFunctionLibrary::SpawnSystemAttached(
		WeaponData->MuzzleFlash,
		WeaponMesh,
		WeaponData->MuzzleSocketName,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		EAttachLocation::SnapToTarget,
		/*bAutoDestroy=*/true);
}
