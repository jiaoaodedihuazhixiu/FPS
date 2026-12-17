// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "Data/WeaponData.h"
#include "GameFramework/Actor.h"
#include "Weapon.generated.h"

UCLASS()
class FPS_API AWeapon : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AWeapon();
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	virtual void OnRep_Instigator() override;
	
	UFUNCTION(BlueprintPure)
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	
	UFUNCTION(BlueprintPure)
	USkeletalMeshComponent* GetThirdPersonMesh() const { return ThirdPersonMesh; }

	UMaterialInstanceDynamic* GetReticleDynamicMaterialInstance();
	UMaterialInstanceDynamic* GetAmmoCounterDynamicMaterialInstance();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|WeaponData")
	UWeaponData* WeaponData;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Ammo, Category = "FPS|Ammo")
	int32 AmmoInMag = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentReserveAmmo, Category = "FPS|Ammo")
	int32 CurrentReserveAmmo = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Ammo")
	int32 MagCapacity = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Ammo")
	int32 StartingAmmo = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Ammo")
	int32 MaxReserveAmmo = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Ammo")
	int32 MaxReserveMags = 3;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Ammo")
	int32 StartingReserveAmmo = 0;
	
	UFUNCTION()
	void OnRep_Ammo();
	
	UFUNCTION()
	void OnRep_CurrentReserveAmmo();
	
	bool HasAmmo() const { return AmmoInMag > 0; }
	void NotifyAmmoChanged();
	void ConsumeAmmo();               // 只在服务器调
	
	bool CanReload();
	int32 CommitReload();
	
	void AttachToOwingPawn();
	void DetachFromOwingPawn();
	
	void WeaponTrace(FHitResult& OutHit);
	void WeaponTrace(FHitResult& OutHit, const FVector& ServerStartLocation, const FVector& ServerStartDirection);
	
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "FPS|Trace")
	void ServerWeaponStartViewPoint(FVector EyeLocation, FVector EyeDirection);
	
	/*
	 * 【临时止血 · 视点预热流】
	 * 客户端以固定频率持续推视点，保证服务器在第一发开火前就持有新鲜视点，
	 * 规避"激活 RPC（ASC 通道）与视点 RPC（Weapon 通道）跨通道无序"导致的首发必歪。
	 * Unreliable：允许丢包，不占 reliable 队列；流式刷新下丢一帧无所谓。
	 *
	 * TODO(TargetData)：这只是过渡方案。等技能系统 / 属性系统做完后，
	 * 整个视点上报（本 RPC + ServerWeaponStartViewPoint + ClientView* 成员）
	 * 将整体替换为 WaitTargetData 方案（见 Docs/Design/Fire-Shot-Chain-PlanA.md），
	 * 在项目收尾阶段与射线权威 / 位置历史一起处理。
	 */
	UFUNCTION(Server, Unreliable, Category = "FPS|Trace")
	void ServerStreamViewPoint(FVector EyeLocation, FVector EyeDirection);
	
	/* 武器播放特效等表现层
	 * 这么做是因为资产包里的表现层资产是蓝图资产
	 */
	UFUNCTION(BlueprintImplementableEvent)
	void FireEffect(
		const FVector& ImpactPoint, 
		const FVector& ImpactNormal,
		EPhysicalSurface ImpactSurfaceType,
		bool bIsFirstPerson);
	
	/* 最近一次客户端上报的开火视点，仅服务器端有意义 */
	FVector ClientViewLocation = FVector::ZeroVector;
	FVector ClientViewDirection = FVector::ForwardVector;
	
	UFUNCTION(BlueprintCallable, Category = "FPS|Ammo")
	bool AddReserveAmmo(int32 Amount);
	
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	UPROPERTY(EditAnywhere, Category = "FPS|WeaponType")
	FGameplayTag WeaponType;
	
private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> WeaponRoot;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> ThirdPersonMesh;
	
	void SetMeshVisibility(APawn* OwningPawn);
	
	/* 视点校验 + 落库：ServerWeaponStartViewPoint 与 ServerStreamViewPoint 共用（服务器端） */
	void StoreClientViewPoint(FVector EyeLocation, FVector EyeDirection);
	
	/* 预热流的定时器回调：取本地相机视点并推给服务器（仅本地客户端） */
	void StreamViewPoint();
	
	/* 预热流定时器。TODO(TargetData)：随预热流一起删除 */
	FTimerHandle ViewpointStreamTimer;
	
	int32 Sequence = 0;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon")
	TObjectPtr<UMaterialInterface> ReticleMaterial;
	
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Weapon")
	TObjectPtr<UMaterialInterface> AmmoCounterMaterial;
	
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DynMatInstance_Reticle;
	
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DynMatInstance_AmmoCounter;
	
};
