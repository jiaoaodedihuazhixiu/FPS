// Copyright Druid Mechanics


#include "Component/Combat.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/GameplayAbilities/GA_Base.h"
#include "Character/GASCharacter.h"
#include "Net/UnrealNetwork.h"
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

void UCombat::Initiate_CycleWeapon()
{
	GEngine->AddOnScreenDebugMessage(
		-1, 
		5.f, 
		FColor::Green, 
		TEXT("Initiate_CycleWeapon"),
		false);
}

void UCombat::Initiate_Aim_Pressed()
{
	UAbilitySystemComponent* ASC = GetOwner()->GetComponentByClass<UAbilitySystemComponent>();
	if (ASC)
	{
		ASC->AbilityLocalInputPressed((int32)EFPSInputID::Aim);
	}
}

void UCombat::Initiate_Aim_Released()
{
	UAbilitySystemComponent* ASC = GetOwner()->GetComponentByClass<UAbilitySystemComponent>();
	if (ASC)
	{
		ASC->AbilityLocalInputReleased((int32)EFPSInputID::Aim);
	}
}

void UCombat::Initiate_Fire_Pressed()
{
	UAbilitySystemComponent* ASC = GetOwner()->GetComponentByClass<UAbilitySystemComponent>();
	if (ASC)
	{
		ASC->AbilityLocalInputPressed((int32)EFPSInputID::Fire);
	}
}

void UCombat::Initiate_Fire_Released()
{
	UAbilitySystemComponent* ASC = GetOwner()->GetComponentByClass<UAbilitySystemComponent>();
	if (ASC)
	{
		ASC->AbilityLocalInputReleased((int32)EFPSInputID::Fire);
	}
}

void UCombat::EquipWeapon(AWeapon* WeaponToEquip)
{
	if (!WeaponToEquip)
	{
		return;
	}
	
	/* 导致属性更改以触发OnRep函数 */
	CurrentWeapon = WeaponToEquip;
	CurrentWeapon->AttachToOwingPawn();
	
	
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
		OnReticleChanged.Broadcast(CurrentWeapon->GetReticalDynamicMaterialInstance());
		OnAmmoCounterChanged.Broadcast(
	CurrentWeapon->GetAmmoCounterDynamicMaterialInstance(),
	CurrentWeapon->AmmoInMag, CurrentWeapon->MagCapacity);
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

