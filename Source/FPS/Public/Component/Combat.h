// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapon/Data/WeaponData.h"
#include "Combat.generated.h"

class AWeapon;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FReticleChanged, UMaterialInstanceDynamic*, ReticleMaterial);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAmmoCounterChanged, UMaterialInstanceDynamic*, AmmoCounterMaterial,
                                     int32, RoundCurrent, int32, RoundMax);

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
	
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	/*  战斗输入的入口，在这里面实现真正逻辑  */
	void Initiate_CycleWeapon();
	void Initiate_Dash();
	void Initiate_Aim_Pressed();
	void Initiate_Aim_Released();
	void Initiate_Fire_Pressed();
	void Initiate_Fire_Released();
	
	/* 暂时用不到 */
	// UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon")
	// TObjectPtr<UWeaponData> WeaponData;
	
	AWeapon* GetCurrentWeapon() const { return CurrentWeapon; }
	
	void EquipWeapon(AWeapon* WeaponToEquip);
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
	
	UPROPERTY(Transient, Replicated)
	TArray<AWeapon*> InventoryWeapons;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon")
	TArray<TSubclassOf<AWeapon>> DefaultWeaponClass;
	
	AWeapon* SpawnWeapon(TSubclassOf<AWeapon> WeaponClass) const;
	
};

