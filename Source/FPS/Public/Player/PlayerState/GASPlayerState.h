// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/AttributeSets/BaseAttributeSet.h"
#include "AbilitySystem/GameplayAbilities/GA_Base.h"
#include "GameFramework/PlayerState.h"
#include "GASPlayerState.generated.h"

/**
 *
 */
UCLASS()
class FPS_API AGASPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AGASPlayerState();

	UFUNCTION(BlueprintCallable)
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintCallable)
	virtual UBaseAttributeSet* GetAttributeSet() const;

	/* 这个函数写进接口更好 */
	UFUNCTION(BlueprintCallable)
	void AssignToCurrentAbilities(TArray<TSubclassOf<UGA_Base>>& AbilitiesToAssign, TArray<TSubclassOf<UGA_Base>>& TargetAbilities);

	UFUNCTION(BlueprintCallable)
	bool bCanRecover();
	
protected:
	UFUNCTION(BlueprintCallable)
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Abilities|Attributes")
	TObjectPtr<UBaseAttributeSet> AttributeSet;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Abilities")
	EGameplayEffectReplicationMode ASCReplicationMode = EGameplayEffectReplicationMode::Mixed;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TSubclassOf<UGA_Base>> StartAbilities;

private:
	virtual void GrantAbilities();
};
