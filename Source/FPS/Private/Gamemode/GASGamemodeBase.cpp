// Copyright Druid Mechanics


#include "Gamemode/GASGamemodeBase.h"

#include "Character/GASCharacter.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Player/PlayerState/GASPlayerState.h"
#include "Tags/FPSTags.h"

void AGASGameModeBase::RequestRespawn(ACharacter* OldCharacter, AController* Controller)
{
	/* 前置 */
	if (!OldCharacter || !Controller) { return; }

	AGASPlayerState* PS = Controller->GetPlayerState<AGASPlayerState>();
	if (!IsValid(PS))
	{
		return;
	}

	UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
	if (!IsValid(ASC))
	{
		return;
	}

	/* 旧 Character UnPossess / Destroy */
	Controller->UnPossess();

	if (OldCharacter)
	{
		OldCharacter->Destroy();
	}

	/* 结束 GA_Death，移除死亡 GE / State.Dead */
	FGameplayTagContainer RemoveDeadContainer;
	RemoveDeadContainer.AddTag(FPSTags::State_Dead.GetTag());

	ASC->RemoveActiveEffectsWithGrantedTags(RemoveDeadContainer);

	if (ASC->HasMatchingGameplayTag(FPSTags::State_Dead.GetTag()))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Respawn aborted: State_Dead still exists. "
				 "Check GA_Death or the death GameplayEffect."));
		return;
	}

	/* 生成并 Possess 新 Character */
	RespawnAtLocation(Controller);

	AGASCharacter* NewCharacter = Cast<AGASCharacter>(Controller->GetCharacter());
	if (!NewCharacter)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Respawn aborted: NewCharacter Spawn Failed. "));
		return;
	}

	/* 新 Character 初始化 ASC Avatar */
	UAbilitySystemComponent* NewASC = NewCharacter->AGASCharacter::GetAbilitySystemComponent();
	if (!NewASC)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Respawn aborted: NewASC Spawn Failed. "));
		return;
	}




	if (!ASC->AbilityActorInfo.IsValid() ||
		ASC->AbilityActorInfo->AvatarActor.Get() != NewCharacter)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Respawn failed: AvatarActor was not updated."));
		return;
	}

	/* 重置 Health、Stamina 等属性 */
	if (!ResetAttributesEffect)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("ResetAttributesEffectClass is not configured."));
		return;
	}

	const FGameplayEffectContextHandle ResetAttributeContext =
		ASC->MakeEffectContext();

	const FGameplayEffectSpecHandle SpecHandle =
		ASC->MakeOutgoingSpec(
			ResetAttributesEffect,
			1.0f,
			ResetAttributeContext);

	if (SpecHandle.IsValid())
	{
		ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}

	/* 恢复输入 */
	APlayerController* PC = PS->GetPlayerController();
	if (!PC)
	{
		return;
	}

	NewCharacter->EnableInput(PC);
}

void AGASGameModeBase::RespawnAtLocation(AController* Controller)
{
	TArray<AActor*> PlayerStarts;
	UGameplayStatics::GetAllActorsOfClass(this, APlayerStart::StaticClass(), PlayerStarts);

	if (PlayerStarts.Num() == 0)
	{
		return;
	}

	int32 Selection = FMath::RandRange(0, PlayerStarts.Num() - 1);
	RestartPlayerAtPlayerStart(Controller, PlayerStarts[Selection]);
}
