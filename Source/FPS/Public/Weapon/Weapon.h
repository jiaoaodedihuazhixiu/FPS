// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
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
	
	virtual void OnRep_Instigator() override;
	
	UFUNCTION(BlueprintPure)
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	
	UFUNCTION(BlueprintPure)
	USkeletalMeshComponent* GetThirdPersonMesh() const { return ThirdPersonMesh; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|WeaponData")
	UWeaponData* WeaponData;
	
	void AttachToOwingPawn();
	void WeaponTrace(FHitResult& OutHit);
	
	/* 武器播放特效等表现层
	 * 这么做是因为资产包里的表现层资产是蓝图资产
	 */
	UFUNCTION(BlueprintImplementableEvent)
	void FireEffect(
		const FVector& ImpactPoint, 
		const FVector& ImpactNormal,
		EPhysicalSurface ImpactSurfaceType,
		bool bIsFirstPerson);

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
};
