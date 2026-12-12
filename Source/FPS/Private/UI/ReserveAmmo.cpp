// Copyright Druid Mechanics


#include "UI/ReserveAmmo.h"

#include "Character/GASCharacter.h"

class AWeapon;

void UReserveAmmo::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	
	Image_WeaponIcon->SetRenderOpacity(0.f);
	Text_Ammo->SetRenderOpacity(0.f);
	
	GetOwningPlayer()->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::OnPossessedPawnChanged);
	
	AGASCharacter* GASCharacter = Cast<AGASCharacter>(GetOwningPlayer()->GetPawn());
	if (!IsValid(GASCharacter)) { return; }
	
	OnPossessedPawnChanged(nullptr, GASCharacter);
	if (GASCharacter->HasWeaponFirstReplicated())
	{
		AWeapon* Weapon = GASCharacter->CombatComponent->GetCurrentWeapon();
		if (IsValid(Weapon))
		{
			// Reserve Ammo Amount for the Current Weapon
			OnCurrentReserveAmmoChanged(Weapon->CurrentReserveAmmo, Weapon->AmmoInMag);
		}
	}
	else
	{
		GASCharacter->OnWeaponFirstReplicated.AddDynamic(this, &ThisClass::OnWeaponFirstReplicated);
	}
	
	if (GASCharacter->HasAuthority())
	{
		AWeapon* Weapon = GASCharacter->CombatComponent->GetCurrentWeapon();
		if (!IsValid(Weapon))
		{
			return;
		}
		
		OnCurrentReserveAmmoChanged(Weapon->CurrentReserveAmmo, Weapon->AmmoInMag);
	}
}

void UReserveAmmo::OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	UCombat* OldCombat = UCombat::FindCombat(OldPawn);
	if (IsValid(OldCombat))
	{
		OldCombat->OnCurrentReserveAmmoChanged.RemoveDynamic(this, &ThisClass::OnCurrentReserveAmmoChanged);
	}
    	
	UCombat* NewCombat = UCombat::FindCombat(NewPawn);
	if (IsValid(NewCombat))
	{
		Image_WeaponIcon->SetRenderOpacity(1.f);
		Text_Ammo->SetRenderOpacity(1.f);
		NewCombat->OnCurrentReserveAmmoChanged.AddDynamic(this, &ThisClass::OnCurrentReserveAmmoChanged);
		NewCombat->InitializeWeaponWidgets();
	}
}

void UReserveAmmo::OnCurrentReserveAmmoChanged(int32 RoundsInReserve, int32 RoundsInWeapon)
{
	// 显示为  RoundsInWeapon / RoundInReserve
	if (!IsValid(Text_Ammo)) { return; }

	Text_Ammo->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), RoundsInWeapon, RoundsInReserve)));
}

void UReserveAmmo::OnWeaponFirstReplicated(AWeapon* Weapon)
{
	OnCurrentReserveAmmoChanged(Weapon->CurrentReserveAmmo, Weapon->AmmoInMag);
}
