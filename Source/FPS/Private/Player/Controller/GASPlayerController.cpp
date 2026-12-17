// Copyright Druid Mechanics


#include "Player/Controller/GASPlayerController.h"

#include "EnhancedInputComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Character/GASCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"

// Constructor
AGASPlayerController::AGASPlayerController()
{
	bReplicates = true;

	PredictedStaminaComponent = CreateDefaultSubobject<UPredictedStaminaComponent>(
		TEXT("PredictedStaminaComponent"));
}

void AGASPlayerController::BeginPlay()
{
	Super::BeginPlay();

	UEnhancedInputLocalPlayerSubsystem* Subsystem;
	Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());

	if (IsValid(Subsystem))
	{
		Subsystem->AddMappingContext(GASIMC, 0);
	}

	/* 服务端 / 单机：PS 已在 PostInitializeComponents -> InitPlayerState 里创建好。
	 * 客户端不会走这里（PS 为 null），改由 OnRep_PlayerState 通知。 */
	if (IsLocalController() && GetPlayerState<APlayerState>())
	{
		NotifyPlayerStateReady();
	}
}

void AGASPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	/* 客户端专用时机：PlayerState 复制到位的确切时刻。
	 * 只通知本地控制器 —— 监听服务器上「其他玩家」的 PC 也活在这台机器上，
	 * 不能给它们建 HUD。 */
	if (IsLocalController())
	{
		NotifyPlayerStateReady();
	}
}

void AGASPlayerController::NotifyPlayerStateReady()
{
	/* BeginPlay（服务端/单机）与 OnRep_PlayerState（客户端）在异常时序下可能都会命中，
	 * 用一次性标记保证 HUD 只创建一次。 */
	if (bPlayerStateReadyNotified)
	{
		return;
	}

	bPlayerStateReadyNotified = true;

	/* HUD 在 OnPlayerStateReady 里创建并绑定，先把预测组件初始化好，
	 * 保证 HUD 拿到的是合法初始值。 */
	if (PredictedStaminaComponent)
	{
		PredictedStaminaComponent->InitializeFromAbilitySystem();
	}

	OnPlayerStateReady();
}

void AGASPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* GASInputComponent = CastChecked<UEnhancedInputComponent, UInputComponent>(InputComponent);
	GASInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AGASPlayerController::Input_Move);
	GASInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AGASPlayerController::Input_Look);
	GASInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AGASPlayerController::Input_Jump);
	GASInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &AGASPlayerController::Input_Crouch);
}

void AGASPlayerController::Input_Jump()
{
	if (!IsValid(GetCharacter()))	return;

	UCharacterMovementComponent* CMC = GetCharacter()->GetCharacterMovement();
	if (!IsValid(CMC))	return;

	if (CMC->bWantsToCrouch)
	{
		CMC->bWantsToCrouch = !CMC->bWantsToCrouch;
	}
	else
	{
		GetCharacter()->Jump();
	}

}

void AGASPlayerController::Input_Crouch()
{
	if (!IsValid(GetCharacter()))	return;

	UCharacterMovementComponent* CMC = GetCharacter()->GetCharacterMovement();
	if (!IsValid(CMC))	return;

	if (IsValid(CMC))
	{
		CMC->bWantsToCrouch = !CMC->bWantsToCrouch;
	}
}

void AGASPlayerController::Input_Look(const FInputActionValue& InputActionValue)
{
	const FVector2D InputAxisVector = InputActionValue.Get<FVector2D>();

	AddYawInput(InputAxisVector.X);
	AddPitchInput(InputAxisVector.Y);
}

void AGASPlayerController::Input_Move(const FInputActionValue& InputActionValue)
{
	const FVector2D InputAxisVector = InputActionValue.Get<FVector2D>();
	const FRotator Rotation = GetControlRotation();
	const FRotator YawRotation(0, Rotation.Yaw, 0);

	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->AddMovementInput(ForwardDirection, InputAxisVector.Y);
		ControlledPawn->AddMovementInput(RightDirection, InputAxisVector.X);
	}
}
