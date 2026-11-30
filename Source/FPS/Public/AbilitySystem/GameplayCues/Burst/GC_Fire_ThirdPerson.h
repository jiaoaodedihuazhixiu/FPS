// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Burst.h"
#include "GC_Fire_ThirdPerson.generated.h"

class AWeapon;
class UWeaponData;

/**
 * 第三人称开火表现（Burst Cue）。
 *
 * 为什么不用 PlayMontageAndWait：能力只在 拥有者客户端+服务器 执行，
 * 而第三人称网格的观众是模拟代理 —— 能力根本不会在那边实例化。
 * GameplayCue 是 ASC 层面的复制事件：服务器执行后 NetMulticast 广播，
 * 只要求对端机器上有这个 ASC，与能力是否激活无关。
 *
 * 职责边界：一次性播完"观察者视角"的整套开火表现 —— TP 蒙太奇 + 枪口音效 + 枪口特效。
 * 本类零资产引用：播什么全部由当前武器的 WeaponData 决定（换枪自动跟随），
 * 这里只负责怎么播。
 */
UCLASS()
class FPS_API UGC_Fire_ThirdPerson : public UGameplayCueNotify_Burst
{
	GENERATED_BODY()

public:
	UGC_Fire_ThirdPerson();

protected:
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

	/* PlayMontage */
	void PlayThirdPersonMontage(AActor* Target, const UWeaponData* WeaponData) const;

	/* PlaySound */
	void PlayFireSound(AActor* Target, const AWeapon* Weapon, const UWeaponData* WeaponData) const;

	/* PlayVFX */
	void PlayMuzzleFlash(const AWeapon* Weapon, const UWeaponData* WeaponData) const;
};
