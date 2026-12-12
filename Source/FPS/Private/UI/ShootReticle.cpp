// Copyright Druid Mechanics


#include "UI/ShootReticle.h"

#include "Character/GASCharacter.h"
#include "Components/Image.h"

namespace Ammo
{
	const FName Rounds_Current = FName(TEXT("Rounds_Current"));
	const FName Rounds_Max = FName(TEXT("Rounds_Max"));
}

void UShootReticle::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	
	Image_Reticle->SetRenderOpacity(0.f);
	Image_AmmoCounter->SetRenderOpacity(0.f);
	
	GetOwningPlayer()->OnPossessedPawnChanged.AddDynamic(this, &UShootReticle::OnPossessedPawnChanged);

	AGASCharacter* GASCharacter = Cast<AGASCharacter>(GetOwningPlayer()->GetPawn());
	if (!IsValid(GASCharacter)) { return; }
	
	OnPossessedPawnChanged(nullptr, GASCharacter);
	
	if (GASCharacter->HasWeaponFirstReplicated())
	{
		// Get Dynamic Material Instance for Reticle
		AWeapon* Weapon = GASCharacter->CombatComponent->GetCurrentWeapon();
		if (IsValid(Weapon))
		{
			OnReticleChanged(Weapon->GetReticleDynamicMaterialInstance());
			OnAmmoCounterChanged(Weapon->GetAmmoCounterDynamicMaterialInstance(),
					 Weapon->AmmoInMag, Weapon->MagCapacity);
		}
	}
	else
	{
		GASCharacter->OnWeaponFirstReplicated.AddDynamic(this, &UShootReticle::OnWeaponFirstReplicated);
	}
	
	if (GASCharacter->HasAuthority())
	{
		AWeapon* Weapon = GASCharacter->CombatComponent->GetCurrentWeapon();
		if (!IsValid(Weapon)) { return; }
		
		OnReticleChanged(Weapon->GetReticleDynamicMaterialInstance());
		OnAmmoCounterChanged(Weapon->GetAmmoCounterDynamicMaterialInstance(),
				 Weapon->AmmoInMag, Weapon->MagCapacity);
	}
}

void UShootReticle::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
}

void UShootReticle::OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	// Unbind from delegates on old pawn
	// Bind to delegates on Combat Component
	UCombat* OldCombat = UCombat::FindCombat(OldPawn);
	if (IsValid(OldCombat))
	{
		OldCombat->OnReticleChanged.RemoveDynamic(this, &UShootReticle::OnReticleChanged);
		OldCombat->OnAmmoCounterChanged.RemoveDynamic(this, &UShootReticle::OnAmmoCounterChanged);
	}
	
	UCombat* NewCombat = UCombat::FindCombat(NewPawn);
	if (IsValid(NewCombat))
	{
		Image_Reticle->SetRenderOpacity(1.f);
		Image_AmmoCounter->SetRenderOpacity(1.f);
		
		NewCombat->OnReticleChanged.AddDynamic(this, &UShootReticle::OnReticleChanged);
		NewCombat->OnAmmoCounterChanged.AddDynamic(this, &UShootReticle::OnAmmoCounterChanged);
		NewCombat->InitializeWeaponWidgets();
	}
}

void UShootReticle::OnWeaponFirstReplicated(AWeapon* Weapon)
{
	OnReticleChanged(Weapon->GetReticleDynamicMaterialInstance());
	OnAmmoCounterChanged(Weapon->GetAmmoCounterDynamicMaterialInstance(), Weapon->AmmoInMag, Weapon->MagCapacity);
}

void UShootReticle::OnReticleChanged(UMaterialInstanceDynamic* ReticleDynamicMaterial)
{
	Current_Reticle_DynMatInstance = ReticleDynamicMaterial;
	
	FSlateBrush Brush;
	Brush.SetResourceObject(ReticleDynamicMaterial);
	
	if (IsValid(Image_Reticle))
	{
		Image_Reticle->SetBrush(Brush);
	}
}

void UShootReticle::OnAmmoCounterChanged(UMaterialInstanceDynamic* AmmoCounterDynamicMaterial, int32 RoundCurrent,
	int32 RoundMax)
{
	Current_AmmoCounter_DynMatInstance = AmmoCounterDynamicMaterial;
	Current_AmmoCounter_DynMatInstance->SetScalarParameterValue(Ammo::Rounds_Current, RoundCurrent);
	Current_AmmoCounter_DynMatInstance->SetScalarParameterValue(Ammo::Rounds_Max, RoundMax);
	
	FSlateBrush Brush;
	Brush.SetResourceObject(AmmoCounterDynamicMaterial);
	if (IsValid(Image_AmmoCounter))
	{
		Image_AmmoCounter->SetBrush(Brush);
	}
}
