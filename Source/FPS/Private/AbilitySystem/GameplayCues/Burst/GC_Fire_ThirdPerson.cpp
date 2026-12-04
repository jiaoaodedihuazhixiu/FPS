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
	if (!IsValid(Target)) { return false; }

	const FVector       ImpactPoint  = Parameters.Location;   // FVector_NetQuantize10 是 FVector 子类
	const FVector       ImpactNormal = Parameters.Normal;
	const EPhysicalSurface SurfaceType =
		static_cast<EPhysicalSurface>(FMath::RoundToInt(Parameters.RawMagnitude));

	// 原来这里没判空：Cast 失败后下一行直接解引用，会崩
	AWeapon* Weapon = Cast<AWeapon>(Parameters.EffectCauser.Get());
	if (!IsValid(Weapon)) { return false; }
	
	UAnimMontage* FireMontage = Weapon ? Weapon->WeaponData->ThirdPersonMontages.FireMontage : nullptr;
	USkeletalMeshComponent* TP_Mesh = IPlayerInterface::Execute_GetThirdPersonMesh(Weapon->GetOwner());
	if (IsValid(FireMontage) && IsValid(TP_Mesh))
	{
		TP_Mesh->GetAnimInstance()->Montage_Play(FireMontage);
	}

	/*
	 * 选哪个网格体必须由"执行端本机"决定，不能用调用方传死的标志。
	 * cue 是 multicast，每台机器本地执行一次，各自该用自己视角的 mesh：
	 *   - 本机控制的角色（含 listen server 主机自己）：FP mesh 正在渲染，姿势最新；
	 *   - 其他客户端看这个角色：FP arms 是 bOnlyOwnerSee 不渲染，
	 *     武器 FP mesh 是 OnlyTickPoseWhenRendered，姿势冻结，socket 读出来是歪的。
	 * 服务器路径原来恒传 false，主机自己开火时会选到隐藏+冻结的 3P mesh，
	 * 起点看起来就像从第一人称网格体附近歪出来的。
	 */
	const APawn* OwningPawn = Weapon->GetInstigator();
	const bool bFirstPerson = IsValid(OwningPawn) && OwningPawn->IsLocallyControlled();
	
	const bool bLocallyControlled = IsValid(OwningPawn) && OwningPawn->IsLocallyControlled();
	const bool bAuthority = Target && Target->GetLocalRole() == ROLE_Authority;

	// 本机控制的纯客户端：预测路径已播过 FireEffect，跳过防止双弹线
	// 注意 listen server 主机是"权威 + 本机控制"，它的 FP 表现只有 cue 这一条路，不能跳
	if (bLocallyControlled && !bAuthority)
	{
		return Super::OnExecute_Implementation(Target, Parameters);
	}
	
	Weapon->FireEffect(ImpactPoint, ImpactNormal, SurfaceType, bFirstPerson);

	return Super::OnExecute_Implementation(Target, Parameters);
}

