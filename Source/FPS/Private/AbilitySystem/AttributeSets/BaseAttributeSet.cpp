// Copyright Druid Mechanics


#include "AbilitySystem/AttributeSets/BaseAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "Abilities/Tasks/AbilityTask_WaitAttributeChange.h"
#include "Net/UnrealNetwork.h"
#include "Tags/FPSTags.h"

UBaseAttributeSet::UBaseAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitStamina(100.f);
	InitMaxStamina(100.f);
	InitWalkSpeed(600.f);
	InitMaxWalkSpeed(1000.f);
	InitDamageMultiplier(1.f);
	InitMaxDamageMultiplier(5.f);
}

void UBaseAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	/*DOREPLIFETIME_CONDITION_NOTIFY宏是 UE 属性复制系统的"注册入口"——告诉引擎：
	 *这个 UPROPERTY 要参与网络复制，
	 *按什么条件复制，
	 *复制到客户端后要不要触发 OnRep 回调。*/
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, WalkSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, MaxWalkSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, DamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBaseAttributeSet, MaxDamageMultiplier, COND_None, REPNOTIFY_Always);

}

/* GAMEPLAYATTRIBUTE_REPNOTIFY */
/*  GAMEPLAYATTRIBUTE_REPNOTIFY 会通知 ASC 属性发生了变化，这样客户端上监听属性变化的委托（比如血条 UI）才会被触发  */
void UBaseAttributeSet::OnRep_Health(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, Health, Prev);
}

void UBaseAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, MaxHealth, Prev);
}

void UBaseAttributeSet::OnRep_Stamina(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, Stamina, Prev);
}

void UBaseAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, MaxStamina, Prev);
}

void UBaseAttributeSet::OnRep_WalkSpeed(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, WalkSpeed, Prev);
}

void UBaseAttributeSet::OnRep_MaxWalkSpeed(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, MaxWalkSpeed, Prev);
}

void UBaseAttributeSet::OnRep_DamageMultiplier(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, DamageMultiplier, Prev);
}

void UBaseAttributeSet::OnRep_MaxDamageMultiplier(const FGameplayAttributeData& Prev) const
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UBaseAttributeSet, MaxDamageMultiplier, Prev);
}
/* ~GAMEPLAYATTRIBUTE_REPNOTIFY */

// be used to Change CurrentValue
void UBaseAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	// Clamp the Value
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxStamina());
	}
	else if (Attribute == GetWalkSpeedAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxWalkSpeed());
	}
	else if (Attribute == GetDamageMultiplierAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxDamageMultiplier());
	}
}

void UBaseAttributeSet::PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(GetHealth());
	}
	else if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		SetStamina(GetStamina());
	}
	else if (Data.EvaluatedData.Attribute == GetWalkSpeedAttribute())
	{
		SetWalkSpeed(GetWalkSpeed());
	}
	else if (Data.EvaluatedData.Attribute == GetDamageMultiplierAttribute())
	{
		SetDamageMultiplier(GetDamageMultiplier());
	}
}

void UBaseAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	if (Attribute == GetHealthAttribute()
		&& GetHealth() <= 0.f
		&& !ASC->HasMatchingGameplayTag(FPSTags::State_Dead))
	{
		FGameplayTagContainer DeathAbilityContainer;
		DeathAbilityContainer.AddTag(FPSTags::Ability_Death);
		ASC->TryActivateAbilitiesByTag(DeathAbilityContainer);
	}
	
	if (Attribute == GetStaminaAttribute()
		&& NewValue < OldValue
		&& ASC->IsOwnerActorAuthoritative())
	{
		FGameplayTagContainer Tags;
		Tags.AddTag(FPSTags::Ability_Recovering_Stamina);
		ASC->TryActivateAbilitiesByTag(Tags);
	}
}
