// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapon/Data/WeaponData.h"
#include "Combat.generated.h"

class AWeapon;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FReticleChanged, UMaterialInstanceDynamic*, ReticleMaterial);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FAmmoCounterChanged,
	UMaterialInstanceDynamic*, AmmoCounterMaterial,
	int32, RoundCurrent,
	int32, RoundMax);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCurrentReserveAmmoChanged, int32, RoundsInReserve, int32, RoundsInWeapon);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FPS_API UCombat : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombat();

	UFUNCTION(BlueprintPure, Category="FPS|Combat")
	static UCombat* FindCombat(const AActor* Owner)
	{return (IsValid(Owner) ? Cast<UCombat>(Owner->FindComponentByClass<UCombat>()) : nullptr); }

	UPROPERTY(BlueprintAssignable)
	FReticleChanged OnReticleChanged;

	UPROPERTY(BlueprintAssignable)
	FAmmoCounterChanged OnAmmoCounterChanged;
	
	UPROPERTY(BlueprintAssignable)
	FCurrentReserveAmmoChanged OnCurrentReserveAmmoChanged;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/* 战斗输入的入口，在这里面实现真正逻辑。 */
	void Initiate_CycleWeapon(int32 Direction);
	void Initiate_Dash();
	void Initiate_Reload();
	void Initiate_Aim_Pressed();
	void Initiate_Aim_Released();
	void Initiate_Fire_Pressed();
	void Initiate_Fire_Released();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Abilities")
	TArray<FGameplayAbilitySpecHandle> CurrentWeaponAbilityHandles;

	UFUNCTION(BlueprintCallable, Category = "FPS|Weapon")
	AWeapon* GetCurrentWeapon() const { return CurrentWeapon; }
	
	int32 UpdateWeaponIndex(int32 Direction);

	/* 安全返回库存中指定索引的武器；索引越界或对象失效时返回 nullptr。 */
	AWeapon* GetWeaponAtIndex(int32 WeaponIndex) const;

	void EquipWeapon(AWeapon* WeaponToEquip);
	void UnEquipWeapon(AWeapon* EquippedWeapon);
	void GrantWeaponAbilities(AWeapon* WeaponToEquip);
	void RemoveWeaponAbilities();

	/* 预检当前武器与库存，确认至少存在一把不同的有效武器可供切换。 */
	bool CanCycleWeapon();
	void SpawnInventoryWeapons();
	void DestroyInventoryWeapons();

	UPROPERTY(BlueprintReadOnly, Category="FPS|Aim", ReplicatedUsing=OnRep_bIsAiming)
	bool bIsAiming;

	UFUNCTION()
	void OnRep_bIsAiming(bool PrevIsAiming);

	UFUNCTION()
	void SetIsAiming(bool IsAiming);

	/* 装备完成及 OnRep_CurrentWeapon 后调用；Listen Server 本地端也需主动刷新。 */
	void InitializeWeaponWidgets();

protected:
	/* 服务器权威装备结果；本地预测与复制不一致时，以该属性的复制值为准。 */
	UPROPERTY(Transient, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentWeapon)
	TObjectPtr<AWeapon> CurrentWeapon;

private:
	UFUNCTION()
	void OnRep_CurrentWeapon(AWeapon* PrevWeapon);

	UAbilitySystemComponent* GetOwnerASC() const;

	UPROPERTY(Transient, Replicated)
	TArray<AWeapon*> InventoryWeapons;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon")
	TArray<TSubclassOf<AWeapon>> DefaultWeaponClass;

	AWeapon* SpawnWeapon(TSubclassOf<AWeapon> WeaponClass) const;
};
