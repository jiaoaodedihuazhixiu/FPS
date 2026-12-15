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

void UCombat::Initiate_CycleWeapon(int32 Direction)
{
	if (Direction != -1 && Direction != 1)
	{
		return;
	}

	// get and check ASC
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (!IsValid(ASC))
	{
		return;
	}
	
	FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromInputID((int32)EFPSInputID::CycleWeapon);
	if (!Spec)
	{
		return;
	}

	/* EventMagnitude 携带切换方向：-1 = 上一把，+1 = 下一把。 */
	AActor* Owner = GetOwner();
	FGameplayEventData Payload;
	Payload.Instigator = Owner;
	Payload.Target = Owner;
	Payload.EventMagnitude = static_cast<float>(Direction);

	/* 本地预测激活，并把同一份 Payload 随激活 RPC 发送到服务器。 */
	FScopedPredictionWindow PredictionWindow(ASC, true);
	ASC->TriggerAbilityFromGameplayEvent(
		Spec->Handle,
		ASC->AbilityActorInfo.Get(),
		FPSTags::Event_Weapon_Cycle.GetTag(),
		&Payload,
		*ASC);
}

void UCombat::Initiate_Dash()
{
	AGASCharacter* Character = Cast<AGASCharacter>(GetOwner());
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (!IsValid(ASC) || !IsValid(Character))
	{
		return;
	}
	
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

	//为了通过 FGameplayAbilityTargetDataHandle 进行多态管理和网络序列化，数据对象必须在堆上分配，必须用new
	FGameplayAbilityTargetData_LocationInfo* DirectionData = new FGameplayAbilityTargetData_LocationInfo();
	DirectionData->SourceLocation.LiteralTransform.SetLocation(Direction);

	FGameplayEventData Payload;
	Payload.Instigator = Character;
	Payload.Target = Character;
	Payload.TargetData.Add(DirectionData);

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

int32 UCombat::UpdateWeaponIndex(int32 Direction)
{
	const int32 InventorySize = InventoryWeapons.Num();
	if (InventorySize <= 1
		|| (Direction != -1 && Direction != 1))
	{
		return INDEX_NONE;
	}

	/* 以 CurrentWeapon 在库存中的实际位置为准，不依赖未复制的本地缓存索引：
	 * 客户端预测端与服务器权威端各自计算时才能得到同一个目标武器。 */
	const int32 CurrentIndex = InventoryWeapons.IndexOfByKey(CurrentWeapon.Get());
	if (CurrentIndex == INDEX_NONE)
	{
		return INDEX_NONE;
	}

	for (int32 Offset = 1; Offset <= InventorySize; ++Offset)
	{
		int32 CandidateIndex = (CurrentIndex + Direction * Offset) % InventorySize;
		if (CandidateIndex < 0)
		{
			CandidateIndex += InventorySize;
		}

		AWeapon* CandidateWeapon = InventoryWeapons[CandidateIndex];
		if (IsValid(CandidateWeapon) && CandidateWeapon != CurrentWeapon)
		{
			return CandidateIndex;
		}
	}

	return INDEX_NONE;
}

AWeapon* UCombat::GetWeaponAtIndex(int32 WeaponIndex) const
{
	if (!InventoryWeapons.IsValidIndex(WeaponIndex))
	{
		return nullptr;
	}

	AWeapon* Weapon = InventoryWeapons[WeaponIndex];
	return IsValid(Weapon) ? Weapon : nullptr;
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

	/* 本地预测换枪时，本端 CurrentWeapon 已先改成服务器将要下发的值，
	 * 收到复制包时 RepNotify 会因“新旧值相同”被跳过；Listen Server 主机
	 * 也不会对自己触发 RepNotify。所以这里必须主动刷新一次 UI，
	 * 不能只依赖 OnRep_CurrentWeapon。 */
	InitializeWeaponWidgets();

	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	GrantWeaponAbilities(WeaponToEquip);
}

void UCombat::UnEquipWeapon(AWeapon* EquippedWeapon)
{
	if (!IsValid(EquippedWeapon) || EquippedWeapon != CurrentWeapon)
	{
		return;
	}
	
	EquippedWeapon->DetachFromOwingPawn();
	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	RemoveWeaponAbilities();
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

bool UCombat::CanCycleWeapon()
{
	if (!IsValid(CurrentWeapon) || InventoryWeapons.Num() <= 1)
	{
		return false;
	}

	for (AWeapon* Weapon : InventoryWeapons)
	{
		if (IsValid(Weapon)
			&& Weapon != CurrentWeapon
			&& IsValid(Weapon->WeaponData))
		{
			return true;
		}
	}

	return false;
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
	if (IsValid(PrevWeapon) && PrevWeapon != CurrentWeapon)
	{
		PrevWeapon->DetachFromOwingPawn();
	}
	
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
