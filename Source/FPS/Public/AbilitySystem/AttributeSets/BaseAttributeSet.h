// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BaseAttributeSet.generated.h"

/**
 *
 */
UCLASS()
class FPS_API UBaseAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UBaseAttributeSet();

	// Health Attributes
	// 水属性子弹命中恢复百分比已损最大生命值
	UPROPERTY(BlueprintReadOnly, Category="Attribute|Health", ReplicatedUsing=OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, Health);

	UPROPERTY(BlueprintReadOnly, Category="Attribute|Health", ReplicatedUsing=OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, MaxHealth);

	// Stamina Attributes
	// 冲刺的cost
	UPROPERTY(BlueprintReadOnly, Category="Attribute|Stamina", ReplicatedUsing=OnRep_Stamina)
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, Stamina);

	UPROPERTY(BlueprintReadOnly, Category="Attribute|Stamina", ReplicatedUsing=OnRep_MaxStamina)
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, MaxStamina);

	// WalkSpeed Attributes
	// 雷属性子弹命中加移速
	UPROPERTY(BlueprintReadOnly, Category="Attribute|WalkSpeed", ReplicatedUsing=OnRep_WalkSpeed)
	FGameplayAttributeData WalkSpeed;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, WalkSpeed);

	UPROPERTY(BlueprintReadOnly, Category="Attribute|WalkSpeed", ReplicatedUsing=OnRep_MaxWalkSpeed)
	FGameplayAttributeData MaxWalkSpeed;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, MaxWalkSpeed);

	// Damage Multiplier Attributes
	// 火属性子弹命中逐渐提升伤害倍率
	UPROPERTY(BlueprintReadOnly, Category="Attribute|DamageMultiplier", ReplicatedUsing=OnRep_DamageMultiplier)
	FGameplayAttributeData DamageMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, DamageMultiplier);

	UPROPERTY(BlueprintReadOnly, Category="Attribute|DamageMultiplier", ReplicatedUsing=OnRep_MaxDamageMultiplier)
	FGameplayAttributeData MaxDamageMultiplier;
	ATTRIBUTE_ACCESSORS_BASIC(UBaseAttributeSet, MaxDamageMultiplier);

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_WalkSpeed(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_MaxWalkSpeed(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_DamageMultiplier(const FGameplayAttributeData &Prev) const;

	UFUNCTION()
	void OnRep_MaxDamageMultiplier(const FGameplayAttributeData &Prev) const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// be used to Change CurrentValue
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
};
