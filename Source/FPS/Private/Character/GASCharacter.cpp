// Copyright Druid Mechanics


#include "Character/GASCharacter.h"

#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "AbilitySystem/GameplayAbilities/GA_Aim_Base.h"
#include "AbilitySystem/GameplayAbilities/Fire/GA_Fire_Base.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SlateWrapperTypes.h"
#include "FPS/FPS.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Gamemode/GASGamemodeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Player/Controller/GASPlayerController.h"
#include "Player/PlayerState/GASPlayerState.h"


// Sets default values
AGASCharacter::AGASCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	// FP SpringArm
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(FName("SpringArm"));
	SpringArm->SetupAttachment(GetRootComponent());
	SpringArm->TargetArmLength = 0.f;
	SpringArm->bEnableCameraLag = false;
	SpringArm->CameraLagSpeed = 15.f;
	SpringArm->bUsePawnControlRotation = true;

	// FP Camera
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(FName("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(SpringArm);
	FirstPersonCamera->bUsePawnControlRotation = false;

	// FP Arms
	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(FName("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(FirstPersonCamera);
	FirstPersonArms->bOnlyOwnerSee = true;
	FirstPersonArms->bOwnerNoSee = false;
	FirstPersonArms->bCastDynamicShadow = false;
	FirstPersonArms->bReceivesDecals = false;
	FirstPersonArms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	FirstPersonArms->PrimaryComponentTick.TickGroup = TG_PrePhysics; // Tick before the camera so that the animation is up to date when the camera renders

	/* 死亡相机 */
	DeathSpringArm = CreateDefaultSubobject<USpringArmComponent>(FName("DeathSpringArm"));
	DeathSpringArm->SetupAttachment(GetMesh());
	DeathSpringArm->TargetArmLength = 350.f;
	DeathSpringArm->SocketOffset = FVector(0.f, 0.f, 80.f);
	DeathSpringArm->bUsePawnControlRotation = false;
	DeathSpringArm->bDoCollisionTest = true;
	DeathSpringArm->bInheritPitch = DeathSpringArm->bInheritYaw = DeathSpringArm->bInheritRoll = false;

	// Get normal Character Mesh that others can see and set it to not be visible to the owner
	GetMesh()->bOnlyOwnerSee = false;
	GetMesh()->bOwnerNoSee = true;
	GetMesh()->bReceivesDecals = false;

	// Component for Combat
	CombatComponent = CreateDefaultSubobject<UCombat>(TEXT("CombatComponent"));
	CombatComponent->SetIsReplicated(true);

	bWeaponFirstReplicated = false;
	bDeadTagListenerRegistered = false;
}

void AGASCharacter::BeginPlay()
{
	Super::BeginPlay();

	FirstPersonCamera->SetFieldOfView(DefaultFieldOfView);
	StartingAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);
}

bool AGASCharacter::HasCurrentWeapon() const
{
	return IsValid(CombatComponent) && CombatComponent->GetCurrentWeapon() != nullptr;
}

void AGASCharacter::OnDeadTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount <= 0)
	{
		return;
	}

	if (HasAuthority())
	{
		CombatComponent->RemoveWeaponAbilities();
		CombatComponent->DestroyInventoryWeapons();

		GetWorld()->GetTimerManager().SetTimer(
			DeathTimer, this, &AGASCharacter::DeathTimerFinished, DeathTime);
	}

	if (NewCount > 0)
	{
		HandleDeath();
	}
}

void AGASCharacter::DeathTimerFinished()
{
	AGASGameModeBase* GM = Cast<AGASGameModeBase>(UGameplayStatics::GetGameMode(this));

	if (IsValid(GM))
	{
		GM->RequestRespawn(this, GetController());
	}
}

void AGASCharacter::HandleDeath_Implementation()
{
	/* PC */
	AGASPlayerController* PC = Cast<AGASPlayerController>(GetController());
	if (IsValid(PC))
	{
		DisableInput(PC);
	}

	/* Physics */
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();

	/* Impulse */
	FVector Impulse = GetActorForwardVector() * -20000;
	Impulse.Z = 15000;
	GetMesh()->AddImpulseAtLocation(Impulse, GetActorLocation());

	/* View Change */
	AWeapon* Weapon = CombatComponent->GetCurrentWeapon();
	USkeletalMeshComponent* TP = Weapon->GetThirdPersonMesh();
	if (IsValid(Weapon))
	{
		TP->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);

		/* 掉枪用物理道具配置：能落地、不挡人、不被玩家推动 */
		TP->SetCollisionProfileName(TEXT("PhysicsActor"));
		TP->SetCollisionResponseToChannel(ECC_Pawn,   ECR_Ignore);   // 保险：项目 ini 若改过 profile 也压住
		TP->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);   // 别让枪把死亡弹簧臂顶回来
		TP->SetSimulatePhysics(true);
	}

	if (IsLocallyControlled())
	{
		if (IsValid(Weapon))
		{
			Weapon->GetFirstPersonMesh()->SetHiddenInGame(true);
			TP->SetHiddenInGame(false);
			TP->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			TP->SetSimulatePhysics(true);
		}

		GetMesh()->SetOwnerNoSee(false);
		FirstPersonArms->SetVisibility(false);

		// ---- head 绑骨方案 ----
		const FName DeathCamBone = FName(TEXT("head"));
		if (GetMesh()->DoesSocketExist(DeathCamBone))
		{
			FirstPersonCamera->AttachToComponent(
				GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, DeathCamBone);
			FirstPersonCamera->SetRelativeLocationAndRotation(DeathCamHeadOffset, DeathCamHeadRotation);
			bIsDead = true;
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[DeathCam] 角色 Mesh 上没有 head 骨骼，相机保持原位"));
		}
		// ---- head 绑骨方案结束 ----
	}
}

// Called every frame
void AGASCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CalculateTurnInPlaceParameters(DeltaTime);
	CalculateFABRIKTransform();
	// UpdateDeathCamera();
}

void AGASCharacter::CalculateFABRIKTransform()
{
	if (
		IsValid(CombatComponent) &&
		IsValid(CombatComponent->GetCurrentWeapon()) &&
		IsValid(CombatComponent->GetCurrentWeapon()->GetThirdPersonMesh()))
	{
		FName Current_FABRIK_SocketName = CombatComponent->GetCurrentWeapon()->WeaponData->FABRIK_SocketName;
		FABRIK_SocketTransform = CombatComponent->GetCurrentWeapon()->GetThirdPersonMesh()->GetSocketTransform(Current_FABRIK_SocketName, RTS_World);

		FVector OutLocation;
		FRotator OutRotation;
		GetMesh()->TransformToBoneSpace(
			"hand_r",
			FABRIK_SocketTransform.GetLocation(),
			FABRIK_SocketTransform.GetRotation().Rotator(),
			OutLocation,
			OutRotation);
		FABRIK_SocketTransform.SetLocation(OutLocation);
		FABRIK_SocketTransform.SetRotation(OutRotation.Quaternion());
	}
}

void AGASCharacter::CalculateTurnInPlaceParameters(float DeltaTime)
{
	// Get Velocity && Velocity == 0?
	// if Character is falling
	FVector Velocity = GetVelocity();
	Velocity.Z = 0.f;
	float Speed = Velocity.Size();
	bool IsInAir = GetCharacterMovement()->IsFalling();

	// if standing still and not jumping
	if (Speed == 0.f && !IsInAir)
	{
		// get current aim rotation
		FRotator CurrentAimRotation(0.f, GetBaseAimRotation().Yaw, 0.f);

		// get delta aim rotation -> the difference between current and initial aim rotation
		// initial aim rotation calculated in BeginPlay
		FRotator DeltaAimRotation = UKismetMathLibrary::NormalizedDeltaRotator(
			CurrentAimRotation, StartingAimRotation);
		AO_Yaw = DeltaAimRotation.Yaw;

		if (TurningStatus == ETurnInPlaceEnum::NoTurning)
		{
			InterpAO_Yaw = AO_Yaw;
		}

		TurnInPlace(DeltaTime);
	}

	// if running or jumping
	if (Speed > 0.f || IsInAir)
	{
		// reset initial aim rotation to the current actual aim rotation
		StartingAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);
		AO_Yaw = 0.f;

		// Get Base Aim Rotation
		// Get our Movement Rotation - this is the rotation of our Velocity
		/* 速度的Z方向被清零过, 所以这里取完整速度 */
		FRotator BaseAimRotation = GetBaseAimRotation();
		FRotator MovementAimRotation = UKismetMathLibrary::MakeRotFromX(GetVelocity());

		// Movement Offset Yaw = the delta between our movement rotation and our aim rotation
		MovementOffsetYaw = UKismetMathLibrary::NormalizedDeltaRotator(
			MovementAimRotation, BaseAimRotation).Yaw;

		TurningStatus = ETurnInPlaceEnum::NoTurning;
	}

	AO_Yaw *= 1.f;
}

void AGASCharacter::TurnInPlace(float DeltaTime)
{
	if (AO_Yaw > 90.f)
	{
		TurningStatus = ETurnInPlaceEnum::Right;
	}
	else if (AO_Yaw < -90.f)
	{
		TurningStatus = ETurnInPlaceEnum::Left;
	}

	if (TurningStatus != ETurnInPlaceEnum::NoTurning)
	{
		// InterpAO_Yaw to zero
		InterpAO_Yaw = FMath::FInterpTo(InterpAO_Yaw, 0.f, DeltaTime, InterpSpeed);
		AO_Yaw = InterpAO_Yaw;

		if (FMath::Abs(AO_Yaw) < 5.f)
		{
			TurningStatus = ETurnInPlaceEnum::NoTurning;

			// reset initial aim rotation to our actual aim rotation
			StartingAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);
		}
	}
}


// Called to bind functionality to input
void AGASCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* CombatInputComponent = CastChecked<UEnhancedInputComponent>(GetOwner()->InputComponent);

	if (!IsValid(CombatInputComponent)) { return; }
	/*  战斗相关输入绑定  */
	CombatInputComponent->BindAction(IA_Aim, ETriggerEvent::Started, this, &AGASCharacter::Input_Aim_Pressed);
	CombatInputComponent->BindAction(IA_Aim, ETriggerEvent::Completed, this, &AGASCharacter::Input_Aim_Released);
	CombatInputComponent->BindAction(IA_Fire, ETriggerEvent::Started, this, &AGASCharacter::Input_Fire_Pressed);
	CombatInputComponent->BindAction(IA_Fire, ETriggerEvent::Completed,this, &AGASCharacter::Input_Fire_Released);
	CombatInputComponent->BindAction(IA_Dash, ETriggerEvent::Started, this, &AGASCharacter::Input_Dash);
	CombatInputComponent->BindAction(IA_Reload, ETriggerEvent::Started, this, &AGASCharacter::Input_Reload);
	CombatInputComponent->BindAction(IA_CycleWeapon, ETriggerEvent::Triggered, this, &AGASCharacter::Input_CycleWeapon);
}

/* 只作为转发函数调用 CombatComponent 里的 Initiate 函数。 */
void AGASCharacter::Input_CycleWeapon(const FInputActionValue& Value)
{
	if (!IsValid(CombatComponent))
	{
		return;
	}

	const float AxisValue = Value.Get<float>();
	if (FMath::IsNearlyZero(AxisValue))
	{
		return;
	}

	const int32 Direction = AxisValue < 0.f ? -1 : 1;
	CombatComponent->Initiate_CycleWeapon(Direction);
}

void AGASCharacter::Input_Dash()
{
	CombatComponent->Initiate_Dash();
}

void AGASCharacter::Input_Reload()
{
	CombatComponent->Initiate_Reload();
}

void AGASCharacter::Input_Aim_Pressed()
{
	GEngine->AddOnScreenDebugMessage(-1, 3.f,
			FColor::Red,
			TEXT("Input_Aim_Pressed"));
	CombatComponent->Initiate_Aim_Pressed();
}

void AGASCharacter::Input_Aim_Released()
{
	GEngine->AddOnScreenDebugMessage(-1, 3.f,
			FColor::Red,
			TEXT("Input_Aim_Released"));
	CombatComponent->Initiate_Aim_Released();
}

void AGASCharacter::Input_Fire_Pressed()
{
	CombatComponent->Initiate_Fire_Pressed();
}

void AGASCharacter::Input_Fire_Released()
{
	CombatComponent->Initiate_Fire_Released();
}

void AGASCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitAbilitySystemComponent();
	RegisterDeadTagListener(); // 服务器端：此时 PlayerState 已存在，ASC 可用

	if (IsValid(CombatComponent))
	{
		CombatComponent->SpawnInventoryWeapons();
	}
}

void AGASCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	InitAbilitySystemComponent();
	RegisterDeadTagListener(); // 客户端：PlayerState 复制完成后，ASC 可用

	if (CombatComponent)
	{
		CombatComponent->InitializeWeaponWidgets();
	}
}

void AGASCharacter::RegisterDeadTagListener()
{
	if (bDeadTagListenerRegistered) { return; }

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->RegisterGameplayTagEvent(FPSTags::State_Dead)
			.AddUObject(this, &AGASCharacter::OnDeadTagChanged);
		bDeadTagListenerRegistered = true;
	}
}

void AGASCharacter::InitAbilitySystemComponent()
{
	if (AGASPlayerState* PS = GetPlayerState<AGASPlayerState>())
	{
		if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
		{
			ASC->InitAbilityActorInfo(PS, this);
		}
	}
}

UAbilitySystemComponent* AGASCharacter::GetAbilitySystemComponent() const
{
	const AGASPlayerState* PS = GetPlayerState<AGASPlayerState>();
	return PS ? PS->GetAbilitySystemComponent() : nullptr;
}

USkeletalMeshComponent* AGASCharacter::GetFirstPersonArms_Implementation() const
{
	return FirstPersonArms;
}

USkeletalMeshComponent* AGASCharacter::GetThirdPersonMesh_Implementation() const
{
	return GetMesh();
}

void AGASCharacter::WeaponReplicated_Implementation()
{
	if (!bWeaponFirstReplicated)
	{
		bWeaponFirstReplicated = true;
		OnWeaponFirstReplicated.Broadcast(CombatComponent->GetCurrentWeapon());
	}
}

void AGASCharacter::BeginDestroy()
{
	Super::BeginDestroy();

	if (CombatComponent)
	{
		CombatComponent->DestroyInventoryWeapons();
	}
}

FRotator AGASCharacter::GetFixedRotation() const
{
	FRotator AimRotation = GetBaseAimRotation();
	if (AimRotation.Pitch > 90.f && !IsLocallyControlled()/* 保证非本地角色 */)
	{
		// 将俯仰[270, 360)映射到[-90, 0]
		FVector2D InRange(270.f, 360.f);
		FVector2D OutRange(-90.f, 0.f);
		AimRotation.Pitch = FMath::GetMappedRangeValueClamped(InRange, OutRange, AimRotation.Pitch);
	}

	return AimRotation;
}
