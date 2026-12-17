// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayPrediction.h"
#include "GameplayTagContainer.h"
#include "PredictedStaminaComponent.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPredictedStaminaChanged, float, NewPredictedStamina, float, MaxStamina);

/**
 * 本地玩家 HUD 的耐力预测显示值。
 *
 * 它只是客户端本地的显示数据：
 *  - 不是 Attribute，不参与复制，不通过 GE 修改；
 *  - 触发修改的是本地预测的 GA（冲刺等扣耐力的能力）；
 *  - HUD 读取 PredictedStamina，不直接读 ASC 的 Stamina。
 *
 * 真正的服务器权威仍然是 PlayerState -> ASC -> BaseAttributeSet.Stamina。
 * 这个组件只负责在本地提前显示“扣了多少、要等多久、之后怎么恢复”。
 */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPS_API UPredictedStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPredictedStaminaComponent();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 绑定到本地玩家的 ASC；PlayerState 就绪时由 PlayerController 调用。 */
	UFUNCTION(BlueprintCallable, Category = "FPS|Prediction")
	void InitializeFromAbilitySystem();

	/**
	 * 本地预测扣耐力。
	 * Cost 传正数（实际扣掉的量）；调用后会立刻扣显示值，并重新开始 RecoveryDelay 计时。
	 * 恢复期间再次调用就是“重置延迟”。
	 */
	UFUNCTION(BlueprintCallable, Category = "FPS|Prediction")
	void NotifyPredictedSpend(float Cost);

	/** 带预测键的版本：该预测被服务器拒绝时自动恢复为权威值。 */
	void NotifyPredictedSpend(float Cost, FPredictionKey PredictionKey);

	/** 丢弃本地时间线，显示值立刻回到权威 Stamina。 */
	UFUNCTION(BlueprintCallable, Category = "FPS|Prediction")
	void ResyncFromAbilitySystem();

	UFUNCTION(BlueprintPure, Category = "FPS|Prediction")
	float GetPredictedStamina() const { return PredictedStamina; }

	UFUNCTION(BlueprintPure, Category = "FPS|Prediction")
	float GetPredictedMaxStamina() const { return MaxStamina; }

	/** 本地显示值。HUD 绑这个，不绑 BaseAttributeSet.Stamina。 */
	UPROPERTY(BlueprintReadOnly, Category = "FPS|Prediction")
	float PredictedStamina = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "FPS|Prediction")
	float MaxStamina = 0.f;

	/**
	 * 预测时间线的恢复延迟。
	 * 初始化时或第一次预测扣耐力时，会从已授予的恢复 GA CDO（DelayDuration）读取并覆盖这里；
	 * 读不到时才保留这里的值作为回退。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS|Prediction", meta = (ClampMin = "0.0"))
	float RecoveryDelay = 2.f;

	/**
	 * 预测时间线的每秒恢复量。
	 * 从恢复 GA 的 RecoverEffect GE CDO 读取：Stamina 每跳回复量 / Period；
	 * 读不到时才保留这里的值作为回退。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS|Prediction", meta = (ClampMin = "0.0"))
	float RecoveryRatePerSecond = 10.f;

	UPROPERTY(BlueprintAssignable, Category = "FPS|Prediction")
	FOnPredictedStaminaChanged OnPredictedStaminaChanged;

	/* 调试状态：HUD 可用它区分“等待恢复”和“正在恢复”。 */
	UPROPERTY(BlueprintReadOnly, Category = "FPS|Prediction")
	bool bRecoveryTimelineActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "FPS|Prediction")
	bool bWaitingForRecovery = false;

	UPROPERTY(BlueprintReadOnly, Category = "FPS|Prediction")
	bool bRecovering = false;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UAbilitySystemComponent* GetOwnerAbilitySystemComponent() const;
	void BindToAbilitySystem(UAbilitySystemComponent* ASC);
	void UnbindFromAbilitySystem();
	void HandleStaminaChanged(const FOnAttributeChangeData& Data);
	void HandleMaxStaminaChanged(const FOnAttributeChangeData& Data);
	void HandleDeadTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void HandlePredictionRejected();
	void ApplyRecovery(float DeltaSeconds);
	void BroadcastPredictedStaminaChanged();
	void TryLoadRecoveryParamsFromAbilitySystem();

	TWeakObjectPtr<UAbilitySystemComponent> CachedASC;
	FDelegateHandle StaminaChangedHandle;
	FDelegateHandle MaxStaminaChangedHandle;
	FDelegateHandle DeadTagChangedHandle;

	float DelayEndWorldTime = 0.f;
	float LastRecoveryUpdateTime = 0.f;
	bool bInitialized = false;
	bool bRecoveryParamsLoaded = false;
	bool bRecoveryConfigWarningLogged = false;
};
