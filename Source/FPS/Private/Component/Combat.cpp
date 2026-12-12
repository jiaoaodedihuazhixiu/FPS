// Copyright Druid Mechanics


#include "Component/Combat.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/GameplayAbilities/GA_Base.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Character/GASCharacter.h"
#include "GameplayPrediction.h"
#include "Net/UnrealNetwork.h"
#include "Player/PlayerState/GASPlayerState.h"
#include "Tags/FPSTags.h"
#include "Weapon/Weapon.h"


UCombat::UCombat()
{
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}

void UCombat::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);


}

void UCombat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(UCombat, InventoryWeapons);
	DOREPLIFETIME(UCombat, CurrentWeapon);
	DOREPLIFETIME(UCombat, bIsAiming);
}

/*
 * 解析 Owner 身上的 ASC。
 *
 * 为什么不用 GetOwner()->GetComponentByClass<UAbilitySystemComponent>()：
 *   那是把「ASC 是 Character 的组件」这件事硬编码进来了。ASC 一旦挪到 PlayerState，
 *   这条路会静默返回 null（所有输入失效且不报错），比编译错误难查得多。
 *
 * 为什么走接口：
 *   接口只约定「谁能把 ASC 给我」，不约定 ASC 挂在哪一层。
 *   本阶段 AGASCharacter 返回自己的 ASC；改绑之后由它转发到 PlayerState，
 *   这里和 5 个调用点都不需要改。
 *
 * 注意：IAbilitySystemInterface 是纯 C++ 接口（方法上不是 UFUNCTION），
 *   引擎不会生成 IAbilitySystemInterface::Execute_GetAbilitySystemComponent()，
 *   所以不能写成 IAbilitySystemInterface::GetAbilitySystemComponent(Actor)，
 *   必须先在实例上 Cast 出接口指针，再通过箭头调用。
 */
UAbilitySystemComponent* UCombat::GetOwnerASC() const
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return nullptr;
	}

	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Owner))
	{
		return ASI->GetAbilitySystemComponent();
	}

	return nullptr;
}

void UCombat::Initiate_CycleWeapon()
{
	GEngine->AddOnScreenDebugMessage(
		-1,
		5.f,
		FColor::Green,
		TEXT("Initiate_CycleWeapon"),
		false);
}

void UCombat::Initiate_Dash()
{
	AGASCharacter* Character = Cast<AGASCharacter>(GetOwner());
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (!IsValid(ASC) || !IsValid(Character))
	{
		return;
	}

	/* 1. 方向只能在本机输入端计算（服务器的 GetLastMovementInputVector 恒为零），
	 *    所以由客户端算好，随 payload 一起发给服务器 */
	FVector Direction = Character->GetLastMovementInputVector();
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector();
	}
	Direction = Direction.GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromInputID((int32)EFPSInputID::Dash);
	if (!Spec)
	{
		return;
	}

	/* 2. 把方向塞进 TargetData（借 LocationInfo 的 SourceLocation 传一个世界空间向量） */
	//为了通过 FGameplayAbilityTargetDataHandle 进行多态管理和网络序列化，数据对象必须在堆上分配，必须用new
	FGameplayAbilityTargetData_LocationInfo* DirectionData = new FGameplayAbilityTargetData_LocationInfo();
	DirectionData->SourceLocation.LiteralTransform.SetLocation(Direction);

	FGameplayEventData Payload;
	Payload.Instigator = Character;
	Payload.Target = Character;
	Payload.TargetData.Add(DirectionData);

	/* 3. 预测窗口 + TriggerAbilityFromGameplayEvent：
	 *    本机立即预测激活，同时自动发送 ServerTryActivateAbilityWithEventData，
	 *    payload 随激活 RPC 一起到达服务器，两端拿到同一个方向 */
	FScopedPredictionWindow PredictionWindow(ASC, true);
	ASC->TriggerAbilityFromGameplayEvent(
		Spec->Handle,
		ASC->AbilityActorInfo.Get(),
		FPSTags::Event_Movement_Dash.GetTag(),
		&Payload,
		*ASC);
}

void UCombat::Initiate_Reload()
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (IsValid(ASC)
		&& IsValid(CurrentWeapon)
		&& CurrentWeapon->CanReload())
	{
		ASC->AbilityLocalInputPressed(
			static_cast<int32>(EFPSInputID::Reload));
	}
}

void UCombat::Initiate_Aim_Pressed()
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (IsValid(ASC))
	{
		ASC->AbilityLocalInputPressed((int32)EFPSInputID::Aim);
	}
}

void UCombat::Initiate_Aim_Released()
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (IsValid(ASC))
	{
		ASC->AbilityLocalInputReleased((int32)EFPSInputID::Aim);
	}
}

void UCombat::Initiate_Fire_Pressed()
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (IsValid(ASC))
	{
		ASC->AbilityLocalInputPressed((int32)EFPSInputID::Fire);
	}
}

void UCombat::Initiate_Fire_Released()
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (IsValid(ASC))
	{
		ASC->AbilityLocalInputReleased((int32)EFPSInputID::Fire);
	}
}

void UCombat::EquipWeapon(AWeapon* WeaponToEquip)
{
	if (!WeaponToEquip || WeaponToEquip == CurrentWeapon)
	{
		return;
	}

	/* 导致属性更改以触发OnRep函数 */
	CurrentWeapon = WeaponToEquip;
	CurrentWeapon->AttachToOwingPawn();

	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	GrantWeaponAbilities(WeaponToEquip);
}

void UCombat::GrantWeaponAbilities(AWeapon* WeaponToEquip)
{
	if (!WeaponToEquip)
	{
		return;
	}

	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	RemoveWeaponAbilities();

	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (!IsValid(ASC) || !IsValid(CurrentWeapon->WeaponData))
	{
		return;
	}

	for (TSubclassOf<UGA_Base> AbilityClass : CurrentWeapon->WeaponData->AbilitiesToGrant)
	{
		if (!AbilityClass)
		{
			continue;
		}

		const int32 InputID = static_cast<int32>(AbilityClass.GetDefaultObject()->InputID);

		/* 记录来源武器 */
		FGameplayAbilitySpec Spec(AbilityClass, 1, InputID);
		Spec.SourceObject = CurrentWeapon;

		/* GiveAbility(Spec) 返回的 FGameplayAbilitySpecHandle 存入 CurrentWeaponAbilityHandles */
		CurrentWeaponAbilityHandles.Add(ASC->GiveAbility(Spec));
	}
}

void UCombat::RemoveWeaponAbilities()
{
	UAbilitySystemComponent* ASC = GetOwnerASC();

	if (IsValid(ASC))
	{
		for (const FGameplayAbilitySpecHandle& Handle : CurrentWeaponAbilityHandles)
		{
			ASC->ClearAbility(Handle);
		}
	}

	CurrentWeaponAbilityHandles.Empty();
}

void UCombat::SpawnInventoryWeapons()
{
	/* 因为此时在服务器端生成，
	 * 在运行时如果开全客户端会生成DefaultWeaponClass里的所有武器*/
	if (GetOwner()->GetLocalRole() < ROLE_Authority) return;

	for (TSubclassOf<AWeapon>& WeaponClass : DefaultWeaponClass)
	{
		AWeapon* NewWeapon = SpawnWeapon(WeaponClass);
		InventoryWeapons.AddUnique(NewWeapon);
	}

	if (InventoryWeapons.Num() > 0)
	{
		EquipWeapon(InventoryWeapons[0]);
		InitializeWeaponWidgets();
	}
}

void UCombat::DestroyInventoryWeapons()
{
	// No Inventory Now
	for (AWeapon* Weapon : InventoryWeapons)
	{
		if (IsValid(Weapon))
		{
			Weapon->Destroy();
		}
	}
}

void UCombat::OnRep_bIsAiming(bool PrevIsAiming)
{
	if (AGASCharacter* Character = Cast<AGASCharacter>(GetOwner()))
	{
		Character->OnAim(bIsAiming);
	}
}

void UCombat::SetIsAiming(bool IsAiming)
{
	bIsAiming = IsAiming;
}

void UCombat::InitializeWeaponWidgets()
{
	if (IsValid(CurrentWeapon))
	{
		OnReticleChanged.Broadcast(CurrentWeapon->GetReticleDynamicMaterialInstance());
		OnAmmoCounterChanged.Broadcast(
			CurrentWeapon->GetAmmoCounterDynamicMaterialInstance(),
			CurrentWeapon->AmmoInMag,
			CurrentWeapon->MagCapacity);
		OnCurrentReserveAmmoChanged.Broadcast(
			CurrentWeapon->CurrentReserveAmmo,
			CurrentWeapon->AmmoInMag);
	}
}

void UCombat::OnRep_CurrentWeapon(AWeapon* PrevWeapon)
{
	if (!IsValid(CurrentWeapon)) return;

	CurrentWeapon->AttachToOwingPawn();
	IPlayerInterface::Execute_WeaponReplicated(GetOwner());
	InitializeWeaponWidgets();
}

AWeapon* UCombat::SpawnWeapon(TSubclassOf<AWeapon> WeaponClass) const
{
	AActor* OwningActor = GetOwner();
	if (!OwningActor)
	{
		return nullptr;
	}

	if (OwningActor->GetLocalRole() < ROLE_Authority)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnInfo;
	SpawnInfo.Instigator = Cast<APawn>(OwningActor);
	SpawnInfo.Owner = OwningActor;
	SpawnInfo.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	return GetWorld()->SpawnActor<AWeapon>(WeaponClass, SpawnInfo);
}
