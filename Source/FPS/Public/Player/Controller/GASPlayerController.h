// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/Prediction/PredictedStaminaComponent.h"
#include "GASPlayerController.generated.h"

struct FInputActionValue;
class UInputAction;
class UInputMappingContext;
/**
 *
 */
UCLASS()
class FPS_API AGASPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGASPlayerController();

	virtual void OnRep_PlayerState() override;

	/** 本地玩家的耐力显示预测值，HUD 通过它读数，不直接绑 ASC 的 Stamina。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Prediction")
	TObjectPtr<UPredictedStaminaComponent> PredictedStaminaComponent;

	UFUNCTION(BlueprintPure, Category = "FPS|Prediction")
	UPredictedStaminaComponent* GetPredictedStaminaComponent() const { return PredictedStaminaComponent; }

	/**
	 * PlayerState 就绪事件（ADR-001 步骤 4：补客户端时序）
	 *
	 * 创建 HUD / 绑血条必须在这个事件里做，不能在 BeginPlay 里做：
	 *  - 服务端 / 单机：PS 在 PostInitializeComponents -> InitPlayerState 里创建，BeginPlay 时已可用；
	 *  - 客户端：引擎对 NM_Client 直接跳过 InitPlayerState（PlayerController.cpp:1081），
	 *    PC 的 PlayerState 是 replicatedUsing=OnRep_PlayerState 的字段，
	 *    要等复制到位，而那时 BeginPlay 早已跑完 —— 在 BeginPlay 里取 PS 必然是 null。
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "FPS|UI", meta = (DisplayName = "On Player State Ready"))
	void OnPlayerStateReady();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputMappingContext> GASIMC;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditAnywhere, Category = "FPS|Input")
	TObjectPtr<UInputAction> MoveAction;
	
	void Input_Jump();
	void Input_Crouch();
	void Input_Look(const FInputActionValue& InputActionValue);
	void Input_Move(const FInputActionValue& InputActionValue);

	/** PS 就绪通知的唯一出口（去重，保证 OnPlayerStateReady 只触发一次） */
	void NotifyPlayerStateReady();

	bool bPlayerStateReadyNotified = false;
};
