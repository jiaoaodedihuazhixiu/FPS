// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Weapon/Weapon.h"
#include "ReserveAmmo.generated.h"

/**
 * 
 */
UCLASS()
class FPS_API UReserveAmmo : public UUserWidget
{
	GENERATED_BODY()
	
public:
	virtual void NativeOnInitialized() override;
	
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Text_Ammo;
	
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> Image_WeaponIcon;
	
private:
	UFUNCTION()
	void OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);
	
	UFUNCTION()
	void OnCurrentReserveAmmoChanged(int32 RoundsInReserve, int32 RoundsInWeapon);
	
	UFUNCTION()
	void OnWeaponFirstReplicated(AWeapon* Weapon);
};
