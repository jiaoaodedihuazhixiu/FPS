// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "InputAction.h"
#include "AbilitySystem/AttributeSets/BaseAttributeSet.h"
#include "AbilitySystem/GameplayAbilities/GA_Base.h"
#include "Component/Combat.h"
#include "Enums/TurnInPlaceEnum.h"
#include "GameFramework/Character.h"
#include "Interface/PlayerInterface.h"
#include "GASCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWeaponFirstReplicated, AWeapon*, Weapon);

UCLASS()
class FPS_API AGASCharacter : public ACharacter, public IAbilitySystemInterface, public IPlayerInterface
{
	GENERATED_BODY()

public:
	AGASCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "First Person")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "First Person")
	float DefaultFieldOfView = 105.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	UCombat* CombatComponent;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void InitAbilitySystemComponent();
	void RegisterDeadTagListener();

	/* 转发到 PlayerState 的 ASC（ADR-001 决策 4）：保持蓝图节点与 HUD 读数链零改动 */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/* From IPlayerInterface */
	virtual USkeletalMeshComponent* GetFirstPersonArms_Implementation() const override;
	virtual USkeletalMeshComponent* GetThirdPersonMesh_Implementation() const override;
	virtual void WeaponReplicated_Implementation() override;

	virtual void BeginDestroy() override;

	UFUNCTION(BlueprintCallable)
	FRotator GetFixedRotation() const;

	UFUNCTION(BlueprintImplementableEvent)
	void OnAim(bool IsAiming);

	UPROPERTY(BlueprintReadOnly, Category = "FPS|FABRIK")
	FTransform FABRIK_SocketTransform;

	UFUNCTION(BlueprintCallable)
	bool HasCurrentWeapon() const;

	UPROPERTY(BlueprintReadOnly, Category = "FPS|TurnInPlace")
	float AO_Yaw;

	UPROPERTY(BlueprintReadOnly, Category = "FPS|TurnInPlace|Strafing")
	float MovementOffsetYaw;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|TurnInPlace")
	float InterpSpeed = 4.f;

	UPROPERTY(BlueprintReadOnly, Category = "FPS|TurnInPlace")
	ETurnInPlaceEnum TurningStatus = ETurnInPlaceEnum::NoTurning;

	UPROPERTY(BlueprintAssignable)
	FWeaponFirstReplicated OnWeaponFirstReplicated;

	bool HasWeaponFirstReplicated() const { return bWeaponFirstReplicated; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Respawn")
	float DeathTime = 3.f;

	virtual void OnDeadTagChanged(const FGameplayTag CallbackTag, int32 NewCount);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "FPS|Dead")
	void HandleDeath();

private:
	UPROPERTY(VisibleAnywhere, Category = "First Person")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, Category = "First Person")
	TObjectPtr<USkeletalMeshComponent> FirstPersonArms;

	FRotator StartingAimRotation;
	float InterpAO_Yaw;

	UPROPERTY(VisibleAnywhere, Category = "FPS|Dead")
	TObjectPtr<USpringArmComponent> DeathSpringArm;

	UPROPERTY(VisibleAnywhere, Category = "FPS|Dead")
	FTimerHandle DeathTimer;

	// ---- head 绑骨方案 ----
	UPROPERTY(EditAnywhere, Category = "FPS|Dead")
	FVector DeathCamHeadOffset = FVector(0.f, 13.f, 0.f);

	UPROPERTY(EditAnywhere, Category = "FPS|Dead")
	FRotator DeathCamHeadRotation = FRotator(0.f, 0.f, 0.f);
	// ---- head 绑骨方案结束 ----

	bool bIsDead = false;

	// Combat Inputs
	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> IA_CycleWeapon;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> IA_Fire;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> IA_Aim;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> IA_Dash;
	
	UPROPERTY(EditAnywhere, Category = "FPS|Input")
    TObjectPtr<UInputAction> IA_Reload;


	/*  Functions  */
	void Input_CycleWeapon();
	void Input_Dash();
	void Input_Reload();
	void Input_Aim_Pressed();
	void Input_Aim_Released();
	void Input_Fire_Pressed();
	void Input_Fire_Released();

	void CalculateFABRIKTransform();
	void CalculateTurnInPlaceParameters(float DeltaTime);
	void TurnInPlace(float DeltaTime);

	void DeathTimerFinished();

	bool bWeaponFirstReplicated;
	bool bDeadTagListenerRegistered;
};
