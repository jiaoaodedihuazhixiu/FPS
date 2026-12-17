// Copyright Druid Mechanics


#include "Player/PlayerState/GASPlayerState.h"

#include "Tags/FPSTags.h"


AGASPlayerState::AGASPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(ASCReplicationMode);

	AttributeSet = CreateDefaultSubobject<UBaseAttributeSet>(FName("AttributeSet"));

	SetNetUpdateFrequency(100.f);
}

void AGASPlayerState::BeginPlay()
{
	Super::BeginPlay();

	GrantAbilities();
}

UAbilitySystemComponent* AGASPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

/* ToDo: 角色重生后AttributeSet的Health必须重新设为MaxHealth */
UBaseAttributeSet* AGASPlayerState::GetAttributeSet() const
{
	return AttributeSet;
}

void AGASPlayerState::AssignToCurrentAbilities(TArray<TSubclassOf<UGA_Base>>& AbilitiesToAssign,
                                               TArray<TSubclassOf<UGA_Base>>& TargetAbilities)
{
	if (AbilitiesToAssign.Num() == 0)
	{
		return;
	}

	for (TSubclassOf<UGA_Base> Ability : AbilitiesToAssign)
	{
		TargetAbilities.AddUnique(Ability);
	}
}

bool AGASPlayerState::bCanRecover()
{
	return AttributeSet->GetMaxStamina() > 0.f && AttributeSet->GetStamina() < AttributeSet->GetMaxStamina();
}

void AGASPlayerState::GrantAbilities()
{
	if (!AbilitySystemComponent) { return; }
	if (!HasAuthority()) { return; }
	if (StartAbilities.Num() == 0) { return; }

	for (TSubclassOf<UGA_Base> Ability : StartAbilities)
	{
		const int32 InputID = static_cast<int32>(Ability.GetDefaultObject()->InputID);

		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(Ability, 1, InputID));
	}
}
