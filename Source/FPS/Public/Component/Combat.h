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

	/*  战斗输入的入口，在这里面实现真正逻辑  */
	void Initiate_CycleWeapon();
	void Initiate_Dash();
	void Initiate_Reload();
	void Initiate_Aim_Pressed();
	void Initiate_Aim_Released();
	void Initiate_Fire_Pressed();
	void Initiate_Fire_Released();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Abilities")
	TArray<FGameplayAbilitySpecHandle> CurrentWeaponAbilityHandles;

	AWeapon* GetCurrentWeapon() const { return CurrentWeapon; }

	void EquipWeapon(AWeapon* WeaponToEquip);
	void GrantWeaponAbilities(AWeapon* WeaponToEquip);
	void RemoveWeaponAbilities();
	void SpawnInventoryWeapons();
	void DestroyInventoryWeapons();

	UPROPERTY(BlueprintReadOnly, Category="FPS|Aim", ReplicatedUsing=OnRep_bIsAiming)
	bool bIsAiming;

	UFUNCTION()
	void OnRep_bIsAiming(bool PrevIsAiming);

	UFUNCTION()
	void SetIsAiming(bool IsAiming);

	void InitializeWeaponWidgets();
	
protected:
	UPROPERTY(Transient, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentWeapon)
	TObjectPtr<AWeapon> CurrentWeapon;

private:
	UFUNCTION()
	void OnRep_CurrentWeapon(AWeapon* PrevWeapon);

	/**
	 * ASC 访问的唯一出口。
	 * 走 IAbilitySystemInterface 而不是 Owner->GetComponentByClass，所以不关心
	 * ASC 到底挂在 Character 上还是 PlayerState 上 —— 改绑时这一处和全部调用点都不用动。
	 */
	UAbilitySystemComponent* GetOwnerASC() const;

	UPROPERTY(Transient, Replicated)
	TArray<AWeapon*> InventoryWeapons;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon")
	TArray<TSubclassOf<AWeapon>> DefaultWeaponClass;

	AWeapon* SpawnWeapon(TSubclassOf<AWeapon> WeaponClass) const;
};
