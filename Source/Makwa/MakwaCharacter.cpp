// Copyright Epic Games, Inc. All Rights Reserved.

#include "MakwaCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Makwa.h"
#include "Makw_Interactable.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

AMakwaCharacter::AMakwaCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

}

void AMakwaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{

		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMakwaCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AMakwaCharacter::Look);

		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMakwaCharacter::Look);

		if (Makw_InteractAction)
		{
			EnhancedInputComponent->BindAction(Makw_InteractAction.Get(), ETriggerEvent::Started, this, &AMakwaCharacter::Makw_TryInteract);
		}
	}
	else
	{
		UE_LOG(LogMakwa, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AMakwaCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();

	DoMove(MovementVector.X, MovementVector.Y);
}

void AMakwaCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AMakwaCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AMakwaCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AMakwaCharacter::DoJumpStart()
{
	Jump();
}

void AMakwaCharacter::DoJumpEnd()
{
	StopJumping();
}

void AMakwaCharacter::Makw_TryInteract()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	UWorld* World = GetWorld();
	if (!IsValid(PC) || !IsValid(PC->PlayerCameraManager) || !World)
	{
		return;
	}

	// Use the active camera when resting at a bonfire.
	const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
	const FVector End = Start + PC->PlayerCameraManager->GetCameraRotation().Vector() * 1500.0f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MakwInteraction), false, this);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return;
	}

	AActor* Target = Hit.GetActor();
	if (!IsValid(Target))
	{
		return;
	}

	if (IMakw_Interactable* Native = Cast<IMakw_Interactable>(Target))
	{
		Native->Makw_InteractNative(this);
		return;
	}

	Makw_InteractLegacy(Target);
}

void AMakwaCharacter::Makw_SetNearbyInteractable(AActor* Interactable, bool bNearby)
{
	Makw_NearbyInteractables.RemoveAll([](const TWeakObjectPtr<AActor>& Actor)
	{
		return !Actor.IsValid();
	});

	if (!IsValid(Interactable))
	{
		return;
	}

	const TWeakObjectPtr<AActor> Entry(Interactable);
	if (bNearby)
	{
		Makw_NearbyInteractables.AddUnique(Entry);
	}
	else
	{
		Makw_NearbyInteractables.Remove(Entry);
	}
}

AActor* AMakwaCharacter::Makw_GetPromptActor(AActor* LegacyActor) const
{
	for (int32 Index = Makw_NearbyInteractables.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = Makw_NearbyInteractables[Index].Get();
		if (IsValid(Actor) && !Actor->IsHidden() && Actor->GetActorEnableCollision())
		{
			return Actor;
		}
	}

	return IsValid(LegacyActor) ? LegacyActor : nullptr;
}
