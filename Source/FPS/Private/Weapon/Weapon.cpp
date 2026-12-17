// Copyright Druid Mechanics


#include "Weapon/Weapon.h"

#include "Animation/AnimInstance.h"

#include "KismetTraceUtils.h"
#include "Character/GASCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "FPS/FPS.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"

// Sets default values
AWeapon::AWeapon()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
	
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	
	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	SetRootComponent(WeaponRoot);
	
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	FirstPersonMesh->bReceivesDecals = false;
	FirstPersonMesh->CastShadow = false;
	FirstPersonMesh->SetHiddenInGame(true);
	FirstPersonMesh->SetupAttachment(WeaponRoot);
	
	ThirdPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ThirdPersonMesh"));
	ThirdPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	ThirdPersonMesh->bReceivesDecals = false;
	ThirdPersonMesh->CastShadow = true;
	ThirdPersonMesh->SetHiddenInGame(true);	
	ThirdPersonMesh->SetupAttachment(WeaponRoot);
}

void AWeapon::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(AWeapon, AmmoInMag);
	DOREPLIFETIME_CONDITION(AWeapon, CurrentReserveAmmo, COND_OwnerOnly);
}

void AWeapon::OnRep_Instigator()
{
	Super::OnRep_Instigator();
	AttachToOwingPawn();
}

UMaterialInstanceDynamic* AWeapon::GetReticleDynamicMaterialInstance()
{
	if (!IsValid(DynMatInstance_Reticle))
	{
		DynMatInstance_Reticle = UMaterialInstanceDynamic::Create(ReticleMaterial, this);
	}

	return DynMatInstance_Reticle;
}

UMaterialInstanceDynamic* AWeapon::GetAmmoCounterDynamicMaterialInstance()
{
	if (!IsValid(DynMatInstance_AmmoCounter))
	{
		DynMatInstance_AmmoCounter = UMaterialInstanceDynamic::Create(AmmoCounterMaterial, this);
	}

	return DynMatInstance_AmmoCounter;
}

void AWeapon::OnRep_Ammo()
{
	NotifyAmmoChanged();
}

void AWeapon::OnRep_CurrentReserveAmmo()
{
	NotifyAmmoChanged();
}

void AWeapon::AttachToOwingPawn()
{
	APawn* OwningCharacter = GetInstigator();
	if (!IsValid(OwningCharacter) || !OwningCharacter->Implements<UPlayerInterface>())
	{
		return;
	}
	
	SetMeshVisibility(OwningCharacter);
	
	if (!IsValid(WeaponData))
	{
		return;
	}
	
	const FName AttachSocketName = WeaponData->GripPoints;
	USkeletalMeshComponent* CharacterFirstPersonMesh = IPlayerInterface::Execute_GetFirstPersonArms(OwningCharacter);
	USkeletalMeshComponent* CharacterThirdPersonMesh = IPlayerInterface::Execute_GetThirdPersonMesh(OwningCharacter);
	
	if (CharacterFirstPersonMesh)
	{
		FirstPersonMesh->AttachToComponent(CharacterFirstPersonMesh, FAttachmentTransformRules::KeepRelativeTransform, AttachSocketName);
	}
	if (CharacterThirdPersonMesh)
	{
		ThirdPersonMesh->AttachToComponent(CharacterThirdPersonMesh, FAttachmentTransformRules::KeepRelativeTransform, AttachSocketName);
	}
}

void AWeapon::DetachFromOwingPawn()
{
	if (IsValid(FirstPersonMesh))
	{
		if (UAnimInstance* AnimInstance = FirstPersonMesh->GetAnimInstance())
		{
			AnimInstance->StopAllMontages(0.1f);
		}

		FirstPersonMesh->DetachFromComponent(FDetachmentTransformRules::KeepRelativeTransform);
		FirstPersonMesh->SetHiddenInGame(true);
	}

	if (IsValid(ThirdPersonMesh))
	{
		if (UAnimInstance* AnimInstance = ThirdPersonMesh->GetAnimInstance())
		{
			AnimInstance->StopAllMontages(0.1f);
		}

		ThirdPersonMesh->DetachFromComponent(FDetachmentTransformRules::KeepRelativeTransform);
		ThirdPersonMesh->SetHiddenInGame(true);
	}
}

void AWeapon::WeaponTrace(FHitResult& OutHit)
{
	if (!WeaponData)
	{
		return;
	}
	
	FCollisionQueryParams QueryParams;
	QueryParams.bReturnPhysicalMaterial = true;
	QueryParams.AddIgnoredActor(GetOwner());
	
	FCollisionResponseParams ResponseParams;
	ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
	ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);
	ResponseParams.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
	ResponseParams.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
	ResponseParams.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Block);
	
	ensure(GetInstigator());
	if (APlayerController* PC = Cast<APlayerController>(GetInstigator()->GetController()))
	{
		FVector EyeWorldLocation;
		FRotator EyeWorldRotation;
		PC->GetActorEyesViewPoint(EyeWorldLocation, EyeWorldRotation);
	
		const FVector EyeWorldDirection = UKismetMathLibrary::GetForwardVector(EyeWorldRotation);
		
		const FVector Start = EyeWorldLocation;
		const FVector End = Start + EyeWorldDirection * WeaponData->Range;
		
		const bool bHit = GetWorld()->SweepSingleByChannel(
			OutHit,
			Start,
			End,
			FQuat::Identity,
			FPSTraceChannels::ECC_Weapon,
			FCollisionShape::MakeSphere(WeaponData->TraceRadius),
			QueryParams,
			ResponseParams);
		
		if (!bHit)
		{
			OutHit.ImpactPoint = End;
		}
	}
}

void AWeapon::WeaponTrace(FHitResult& OutHit, const FVector& ServerStartLocation, const FVector& ServerStartDirection)
{
	if (!WeaponData)
	{
		return;
	}
	
	FCollisionQueryParams QueryParams;
	QueryParams.bReturnPhysicalMaterial = true;
	QueryParams.AddIgnoredActor(GetOwner());
	
	FCollisionResponseParams ResponseParams;
	ResponseParams.CollisionResponse.SetAllChannels(ECR_Ignore);
	ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Block);
	ResponseParams.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
	ResponseParams.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
	ResponseParams.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Block);
	
	const FVector Start = ServerStartLocation;
	const FVector End   = Start + ServerStartDirection * WeaponData->Range;
	
	const bool bHit = GetWorld()->SweepSingleByChannel(
		OutHit,
		Start,
		End,
		FQuat::Identity,
		FPSTraceChannels::ECC_Weapon,
		FCollisionShape::MakeSphere(WeaponData->TraceRadius),
		QueryParams,
		ResponseParams);
	
	if (!bHit)
	{
		OutHit.ImpactPoint = End;
	}
}

void AWeapon::ServerWeaponStartViewPoint_Implementation(FVector EyeLocation, FVector EyeDirection)
{
	StoreClientViewPoint(EyeLocation, EyeDirection);
}

void AWeapon::ServerStreamViewPoint_Implementation(FVector EyeLocation, FVector EyeDirection)
{
	// 预热流与开火上报走同一条校验 + 落库路径
	StoreClientViewPoint(EyeLocation, EyeDirection);
}

void AWeapon::StoreClientViewPoint(FVector EyeLocation, FVector EyeDirection)
{
	/* 校验：上报起点不能离服务器认知的眼位太远，超限直接打回服务器值（防改包伪造超远视点） */
	if (const APawn* OwnerPawn = GetInstigator())
	{
		const FVector ServerEyeLocation = OwnerPawn->GetPawnViewLocation();
		constexpr float MaxDeviation = 300.f;
		if (FVector::DistSquared(EyeLocation, ServerEyeLocation) > FMath::Square(MaxDeviation))
		{
			EyeLocation = ServerEyeLocation;
		}
	}
	
	// 数据来自客户端且无需复制
	ClientViewLocation  = EyeLocation;
	ClientViewDirection = EyeDirection.GetSafeNormal();
}

void AWeapon::StreamViewPoint()
{
	const APawn* OwningPawn = GetInstigator();
	if (!OwningPawn || !OwningPawn->IsLocallyControlled())
	{
		return;
	}
	
	// 只推当前装备的武器：背包里未装备的武器不浪费带宽
	if (const UCombat* Combat = OwningPawn->FindComponentByClass<UCombat>())
	{
		if (Combat->GetCurrentWeapon() != this)
		{
			return;
		}
	}
	
	if (APlayerController* PC = Cast<APlayerController>(OwningPawn->GetController()))
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		ServerStreamViewPoint(ViewLocation, ViewRotation.Vector());
	}
}

void AWeapon::SetMeshVisibility(APawn* OwningPawn)
{
	if (OwningPawn->IsLocallyControlled())
	{
		FirstPersonMesh->SetHiddenInGame(false);
		ThirdPersonMesh->SetHiddenInGame(true);
	}
	else
	{
		FirstPersonMesh->SetHiddenInGame(true);
		ThirdPersonMesh->SetHiddenInGame(false);
	}
}

void AWeapon::NotifyAmmoChanged()
{
	APawn* OwningCharacter = GetInstigator();
	if (!IsValid(OwningCharacter))
	{
		return;
	}

	if (UCombat* Combat = UCombat::FindCombat(OwningCharacter))
	{
		/* 只有当前装备中的武器才能刷新 HUD。
		 * 背包里未装备的武器也会响应 BeginPlay / OnRep_Ammo / OnRep_CurrentReserveAmmo，
		 * 如果把它们的值广播到共享的 Combat 委托上，就会把当前武器（如步枪 30/30）
		 * 的显示覆盖成另一把枪的数据（如手枪 8/8）。
		 * 换枪时 EquipWeapon() 会主动调用 InitializeWeaponWidgets() 推送新武器数据。 */
		if (Combat->GetCurrentWeapon() != this)
		{
			return;
		}

		Combat->OnAmmoCounterChanged.Broadcast(
			GetAmmoCounterDynamicMaterialInstance(),
			AmmoInMag,
			MagCapacity);
		
		Combat->OnCurrentReserveAmmoChanged.Broadcast(
			CurrentReserveAmmo,
			AmmoInMag);
	}
}

void AWeapon::ConsumeAmmo()
{
	if (HasAuthority() && WeaponData)
	{
		AmmoInMag = FMath::Clamp(AmmoInMag - 1, 0, MagCapacity);
		NotifyAmmoChanged();
	}
}

bool AWeapon::CanReload()
{
	return (MagCapacity > 0 && 
			AmmoInMag < MagCapacity && 
			CurrentReserveAmmo > 0);
}

int32 AWeapon::CommitReload()
{
	if (!HasAuthority() || !CanReload())
	{
		return 0;
	}
	
	const int32 UsedAmmo = MagCapacity - AmmoInMag;
	const int32 AmmoToReload = FMath::Min(UsedAmmo, CurrentReserveAmmo);
	
	AmmoInMag += AmmoToReload;
	CurrentReserveAmmo -= AmmoToReload;
	
	NotifyAmmoChanged();
	
	return AmmoToReload;
}

bool AWeapon::AddReserveAmmo(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0 || !WeaponData)
	{
		return false;
	}
	
	const int32 NewAmmo = FMath::Clamp(CurrentReserveAmmo + Amount, 0, MaxReserveAmmo);
	if (NewAmmo == CurrentReserveAmmo)
	{
		return false;
	}
	
	CurrentReserveAmmo = NewAmmo;
	NotifyAmmoChanged();
	return true;
}

// Called when the game starts or when spawned
void AWeapon::BeginPlay()
{
	Super::BeginPlay();
	
	if (HasAuthority() && WeaponData)
	{
		AmmoInMag = MagCapacity;
		MaxReserveAmmo = MagCapacity * MaxReserveMags;
		CurrentReserveAmmo = FMath::Clamp(StartingReserveAmmo, 0, MaxReserveAmmo);
		NotifyAmmoChanged();
	}
	
	/*
	 * 【临时止血 · 视点预热流】
	 * 客户端开机即开始以 20Hz 持续向服务器推相机视点，
	 * 保证第一发开火时服务器已持有新鲜视点，规避"首发必歪"
	 * （激活 RPC 与视点 RPC 跨通道无序，首发的视点包可能晚于激活到达）。
	 * 服务器 / 主机不推：它们的服务器分支直接用本地 GetPlayerViewPoint。
	 * 具体推不推在 StreamViewPoint 里按"本地控制 + 当前装备"逐帧判断，
	 * 所以这里对非权威端无条件挂定时器即可。
	 *
	 * TODO(TargetData)：整套预热流是过渡方案，技能 / 属性系统完成后，
	 * 项目收尾阶段随 WaitTargetData 改造（Docs/Design/Fire-Shot-Chain-PlanA.md）整体删除。
	 */
	if (!HasAuthority())
	{
		GetWorld()->GetTimerManager().SetTimer(
			ViewpointStreamTimer,
			this,
			&AWeapon::StreamViewPoint,
			0.05f,
			/*bLoop=*/true);
	}
}

