// Copyright Druid Mechanics

#include "Player/Prediction/PredictedStaminaComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/AttributeSets/BaseAttributeSet.h"
#include "AbilitySystem/GameplayAbilities/GA_Recovering_Stamina.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "Player/PlayerState/GASPlayerState.h"
#include "Tags/FPSTags.h"

namespace
{
	/**
	 * 从恢复 GE 的 CDO 计算每秒恢复量。
	 * 只支持周期 GE 且 Stamina 修饰器为可静态求值的 AddBase：
	 * 每秒恢复量 = 每跳回复量 / Period。
	 * 如果修饰器是 SetByCaller、AttributeBased、Custom 或乘除运算，CDO 里没有足够信息，返回 false。
	 */
	bool TryCalculateRecoveryRateFromEffect(const UGameplayEffect* Effect, float Level, float& OutRate)
	{
		if (!Effect)
		{
			return false;
		}

		const float Period = Effect->Period.GetValueAtLevel(Level);
		if (Period <= 0.f)
		{
			return false;
		}

		float TotalMagnitude = 0.f;
		bool bFoundStaminaModifier = false;

		for (const FGameplayModifierInfo& Modifier : Effect->Modifiers)
		{
			if (Modifier.Attribute != UBaseAttributeSet::GetStaminaAttribute())
			{
				continue;
			}

			bFoundStaminaModifier = true;

			/* HUD 只能按“每次增加固定量”来累计；乘除和覆盖类修饰器不能换算成每秒回复量。 */
			if (Modifier.ModifierOp != EGameplayModOp::AddBase)
			{
				return false;
			}

			float Magnitude = 0.f;
			if (!Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(Level, Magnitude))
			{
				return false;
			}

			TotalMagnitude += Magnitude;
		}

		if (!bFoundStaminaModifier || TotalMagnitude <= 0.f)
		{
			return false;
		}

		OutRate = TotalMagnitude / Period;
		return true;
	}
}

UPredictedStaminaComponent::UPredictedStaminaComponent()
{
	/* 这是本地显示时间线，需要每帧推进恢复值。 */
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UPredictedStaminaComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromAbilitySystem();
	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* UPredictedStaminaComponent::GetOwnerAbilitySystemComponent() const
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		return nullptr;
	}

	const AGASPlayerState* PS = PC->GetPlayerState<AGASPlayerState>();
	return PS ? PS->GetAbilitySystemComponent() : nullptr;
}

void UPredictedStaminaComponent::InitializeFromAbilitySystem()
{
	/* 预测值只属于本地玩家：服务器 PC 和模拟端不需要维护它。 */
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	if (CachedASC.Get() != ASC)
	{
		UnbindFromAbilitySystem();
		CachedASC = ASC;
		BindToAbilitySystem(ASC);
	}

	bInitialized = true;

	/* 恢复 GA 的 CDO 提供延迟和 GE 类，GE 的 CDO 提供周期和每跳数值。 */
	TryLoadRecoveryParamsFromAbilitySystem();

	/* 一开始就需要权威值来初始化 */
	ResyncFromAbilitySystem();
}

void UPredictedStaminaComponent::BindToAbilitySystem(UAbilitySystemComponent* ASC)
{
	/* 只用于属性发生变化时回调 */
	/* 本地预测时间线活跃期间，HandleStaminaChanged 会忽略它的上涨。 */
	StaminaChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UBaseAttributeSet::GetStaminaAttribute()).AddUObject(
		this, &UPredictedStaminaComponent::HandleStaminaChanged);

	MaxStaminaChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UBaseAttributeSet::GetMaxStaminaAttribute()).AddUObject(
		this, &UPredictedStaminaComponent::HandleMaxStaminaChanged);

	/* 死亡时不应该继续显示恢复时间线。 */
	DeadTagChangedHandle = ASC->RegisterGameplayTagEvent(
		FPSTags::State_Dead, EGameplayTagEventType::NewOrRemoved).AddUObject(
		this, &UPredictedStaminaComponent::HandleDeadTagChanged);
}

void UPredictedStaminaComponent::UnbindFromAbilitySystem()
{
	if (UAbilitySystemComponent* ASC = CachedASC.Get())
	{
		if (StaminaChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UBaseAttributeSet::GetStaminaAttribute())
				.Remove(StaminaChangedHandle);
		}
		if (MaxStaminaChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UBaseAttributeSet::GetMaxStaminaAttribute())
				.Remove(MaxStaminaChangedHandle);
		}
		if (DeadTagChangedHandle.IsValid())
		{
			ASC->UnregisterGameplayTagEvent(
				DeadTagChangedHandle, FPSTags::State_Dead, EGameplayTagEventType::NewOrRemoved);
		}
	}

	StaminaChangedHandle.Reset();
	MaxStaminaChangedHandle.Reset();
	DeadTagChangedHandle.Reset();
	CachedASC.Reset();
	bInitialized = false;
}

void UPredictedStaminaComponent::ResyncFromAbilitySystem()
{
	UAbilitySystemComponent* ASC = CachedASC.Get();
	if (!ASC)
	{
		return;
	}

	/* 丢掉本地预测时间线，直接显示权威值。*/
	bRecoveryTimelineActive = false;
	bWaitingForRecovery = false;
	bRecovering = false;

	/* 主动读取当前值并广播 */
	MaxStamina = FMath::Max(0.f, ASC->GetNumericAttribute(UBaseAttributeSet::GetMaxStaminaAttribute()));
	PredictedStamina = FMath::Clamp(
		ASC->GetNumericAttribute(UBaseAttributeSet::GetStaminaAttribute()), 0.f, MaxStamina);
	BroadcastPredictedStaminaChanged();
}

void UPredictedStaminaComponent::NotifyPredictedSpend(float Cost)
{
	if (!bInitialized || !CachedASC.IsValid())
	{
		return;
	}

	/* 初始化时能力 Spec 可能还没复制到客户端，第一次扣耐力时再补一次读取。 */
	if (!bRecoveryParamsLoaded)
	{
		TryLoadRecoveryParamsFromAbilitySystem();
	}

	const float Spend = FMath::Abs(Cost);

	/* 1. 立刻扣显示值。 */
	PredictedStamina = FMath::Clamp(PredictedStamina - Spend, 0.f, MaxStamina);

	/* 2. 不管之前是在等延迟还是已经在恢复，都重新进入延迟。 */
	bRecoveryTimelineActive = true;
	bWaitingForRecovery = true;
	bRecovering = false;
	DelayEndWorldTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.f, RecoveryDelay);

	BroadcastPredictedStaminaChanged();
}

void UPredictedStaminaComponent::NotifyPredictedSpend(float Cost, FPredictionKey PredictionKey)
{
	NotifyPredictedSpend(Cost);

	if (PredictionKey.IsValidKey())
	{
		/* 服务器拒绝预测时，FPredictionKey 的 Rejected 回调会触发，
		 * 我们直接丢弃本地时间线，回到权威 Stamina。
		 * 注意：确认成功时不回滚，因为服务器权威值里包含了 RTT 期间
		 * 多恢复的那一截，立刻对齐会把 HUD 顶上去。 */
		PredictionKey.NewRejectedDelegate().BindUObject(
			this, &UPredictedStaminaComponent::HandlePredictionRejected);
	}
}

void UPredictedStaminaComponent::HandlePredictionRejected()
{
	ResyncFromAbilitySystem();
}

void UPredictedStaminaComponent::TickComponent(
	float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bInitialized || !bRecoveryTimelineActive)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();

	if (bWaitingForRecovery)
	{
		if (Now < DelayEndWorldTime)
		{
			return;
		}

		/* 延迟结束。从精确的到期时刻开始算恢复，避免一帧的迟滞。 */
		bWaitingForRecovery = false;
		bRecovering = true;
		
		/* 因为 Tick 通常比到期时刻晚一点（最多一帧），把起点记成准确的到期时间，
		 * 下一行就能把这一帧内已经过去的那部分恢复量补上，避免延迟结束时少算一点。 */
		LastRecoveryUpdateTime = DelayEndWorldTime;
	}

	if (!bRecovering)
	{
		return;
	}
	
	/* 保证每段经过的时间只计算一次，不会重复累计；
	 * 即使中间卡了一帧，卡住的时间也会在下一帧通过更大的 Elapsed 补回来。 */
	const float Elapsed = Now - LastRecoveryUpdateTime;
	LastRecoveryUpdateTime = Now;
	ApplyRecovery(Elapsed);
}

void UPredictedStaminaComponent::ApplyRecovery(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f || RecoveryRatePerSecond <= 0.f)
	{
		return;
	}

	/* 用时间差而不是每帧加固定值：帧率高低不影响恢复速度，60fps 和 144fps 结果一致。 */
	const float NewValue = FMath::Clamp(
		PredictedStamina + RecoveryRatePerSecond * DeltaSeconds, 0.f, MaxStamina);

	if (FMath::IsNearlyEqual(PredictedStamina, NewValue))
	{
		return;
	}

	PredictedStamina = NewValue;

	if (MaxStamina > 0.f && PredictedStamina >= MaxStamina)
	{
		/* 本地预测回满了，结束这条本地时间线；之后重新跟随权威 Stamina。 */
		bRecovering = false;
		bWaitingForRecovery = false;
		bRecoveryTimelineActive = false;
	}

	BroadcastPredictedStaminaChanged();
}

void UPredictedStaminaComponent::HandleStaminaChanged(const FOnAttributeChangeData& Data)
{
	if (!bInitialized)
	{
		return;
	}

	/* 本地预测时间线活跃时，忽略权威 Stamina 的变化。
	 * 服务器在收到冲刺 RPC 前还会继续恢复，并在之后复制过来；
	 * 如果这里直接覆盖，就会重新出现“多涨一截”。 */
	if (bRecoveryTimelineActive)
	{
		return;
	}

	const float NewValue = FMath::Clamp(Data.NewValue, 0.f, MaxStamina);
	if (!FMath::IsNearlyEqual(PredictedStamina, NewValue))
	{
		PredictedStamina = NewValue;
		BroadcastPredictedStaminaChanged();
	}
}

void UPredictedStaminaComponent::HandleMaxStaminaChanged(const FOnAttributeChangeData& Data)
{
	MaxStamina = FMath::Max(0.f, Data.NewValue);
	PredictedStamina = FMath::Clamp(PredictedStamina, 0.f, MaxStamina);
	BroadcastPredictedStaminaChanged();
}

void UPredictedStaminaComponent::HandleDeadTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount > 0)
	{
		ResyncFromAbilitySystem();
	}
}

void UPredictedStaminaComponent::BroadcastPredictedStaminaChanged()
{
	OnPredictedStaminaChanged.Broadcast(PredictedStamina, MaxStamina);
}

void UPredictedStaminaComponent::TryLoadRecoveryParamsFromAbilitySystem()
{
	UAbilitySystemComponent* ASC = CachedASC.Get();
	if (!ASC || bRecoveryParamsLoaded)
	{
		return;
	}

	/* 从本地 ASC 已授予的能力里找恢复 GA。
	 * Spec.Ability 是该能力类的 CDO，所以蓝图子类 Class Defaults 里配置的
	 * DelayDuration / RecoverEffect 可以直接读到；不依赖具体资源路径。 */
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		const UGA_Recovering_Stamina* RecoveryCDO = Cast<UGA_Recovering_Stamina>(Spec.Ability);
		if (!RecoveryCDO)
		{
			continue;
		}

		const TSubclassOf<UGameplayEffect> EffectClass = RecoveryCDO->GetRecoveryEffect();
		if (!EffectClass)
		{
			if (!bRecoveryConfigWarningLogged)
			{
				bRecoveryConfigWarningLogged = true;
				UE_LOG(LogTemp, Warning,
					TEXT("PredictedStamina: 恢复 GA 的 RecoverEffect 为空，继续使用回退的恢复参数。"));
			}
			continue;
		}

		const UGameplayEffect* EffectCDO = EffectClass.GetDefaultObject();
		float LoadedRate = 0.f;

		/* 和 GA 的 ApplyEffect 中 ApplyGameplayEffectToOwner(..., EffectLevel=1) 保持一致。 */
		if (!TryCalculateRecoveryRateFromEffect(EffectCDO, 1.f, LoadedRate))
		{
			if (!bRecoveryConfigWarningLogged)
			{
				bRecoveryConfigWarningLogged = true;
				UE_LOG(LogTemp, Warning,
					TEXT("PredictedStamina: 无法从恢复 GE %s 的 CDO 计算每秒恢复量，"
						 "需要 Stamina AddBase 修饰器和大于 0 的 Period。"),
					EffectCDO ? *EffectCDO->GetName() : TEXT("None"));
			}
			continue;
		}

		RecoveryDelay = FMath::Max(0.f, RecoveryCDO->GetRecoveryDelay());
		RecoveryRatePerSecond = LoadedRate;
		bRecoveryParamsLoaded = true;
		return;
	}
}
