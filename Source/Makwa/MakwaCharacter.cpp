// Copyright Epic Games, Inc. All Rights Reserved.

#include "MakwaCharacter.h"
#include "Makw_CharacterMovement.h"
#include "Makw_Ladder.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Makwa.h"
#include "Makw_Interactable.h"
#include "Makw_SurvivalSubsystem.h"
#include "Engine/GameInstance.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

AMakwaCharacter::AMakwaCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UMakw_CharacterMovement>(ACharacter::CharacterMovementComponentName))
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

void AMakwaCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (UGameInstance* Instance = GetGameInstance())
	{
		if (UMakw_SurvivalSubsystem* Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>())
		{
			Survival->Makw_StartDepletion();
		}
	}
}

void AMakwaCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(Makw_StaminaTimer);
	Super::EndPlay(EndPlayReason);
}

bool AMakwaCharacter::Makw_CanSpendStamina(float Cost) const
{
	return FMath::IsFinite(Cost) && Cost > 0.0f && Makw_Stamina >= Cost;
}

bool AMakwaCharacter::Makw_IsRollActive() const
{
	if (!Makw_ActiveRoll.IsValid())
	{
		return false;
	}
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	return AnimInstance && AnimInstance->Montage_IsActive(Makw_ActiveRoll.Get());
}

bool AMakwaCharacter::CanJumpInternal_Implementation() const
{
	return Super::CanJumpInternal_Implementation() && !Makw_IsRollActive() &&
		(bWasJumping || Makw_CanSpendStamina(Makw_JumpCost));
}

void AMakwaCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	Makw_SpendStamina(Makw_JumpCost);
}

bool AMakwaCharacter::Makw_TryRoll(UAnimMontage* Montage)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!IsValid(PC) || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored() ||
		!GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround() ||
		!IsValid(Montage) || Makw_IsRollActive() || !Makw_CanSpendStamina(Makw_RollCost))
	{
		return false;
	}

	if (PlayAnimMontage(Montage) <= 0.0f)
	{
		return false;
	}

	Makw_ActiveRoll = Montage;
	Makw_SpendStamina(Makw_RollCost);
	return true;
}

void AMakwaCharacter::Makw_SpendStamina(float Cost)
{
	UWorld* World = GetWorld();
	if (!World || !Makw_CanSpendStamina(Cost))
	{
		return;
	}

	Makw_Stamina = FMath::Max(0.0f, Makw_Stamina - Cost);
	const float Delay = FMath::Max(0.0f, Makw_StaminaRegenDelay);
	constexpr float Interval = 0.05f;
	Makw_LastRegenTime = World->GetTimeSeconds() + Delay;
	// Each successful action restarts the recovery delay.
	GetWorldTimerManager().SetTimer(Makw_StaminaTimer, this,
		&AMakwaCharacter::Makw_RegenerateStamina, Interval, true, Delay + Interval);
	Makw_OnStaminaChanged.Broadcast(Makw_Stamina);
}

void AMakwaCharacter::Makw_RegenerateStamina()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const float Elapsed = static_cast<float>(FMath::Max(0.0, Now - Makw_LastRegenTime));
	Makw_LastRegenTime = Now;
	const float Previous = Makw_Stamina;
	Makw_Stamina = FMath::Min(100.0f, Makw_Stamina + Elapsed * Makw_StaminaRegenRate);
	if (Makw_Stamina >= 100.0f)
	{
		GetWorldTimerManager().ClearTimer(Makw_StaminaTimer);
	}
	if (Makw_Stamina != Previous)
	{
		Makw_OnStaminaChanged.Broadcast(Makw_Stamina);
	}
}

void AMakwaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{

		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AMakwaCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMakwaCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AMakwaCharacter::Look);

		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMakwaCharacter::Look);

		if (Makw_InteractAction)
		{
			EnhancedInputComponent->BindAction(Makw_InteractAction.Get(), ETriggerEvent::Started, this, &AMakwaCharacter::Makw_TryInteract);
		}

		if (Makw_EatAction)
		{
			EnhancedInputComponent->BindAction(Makw_EatAction.Get(), ETriggerEvent::Started, this, &AMakwaCharacter::Makw_Eat);
		}

		if (Makw_DrinkAction)
		{
			EnhancedInputComponent->BindAction(Makw_DrinkAction.Get(), ETriggerEvent::Started, this, &AMakwaCharacter::Makw_Drink);
		}
	}
	else
	{
		UE_LOG(LogMakwa, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AMakwaCharacter::Makw_Eat()
{
	Makw_ConsumeResource(EMakw_Resource::Food);
}

void AMakwaCharacter::Makw_Drink()
{
	Makw_ConsumeResource(EMakw_Resource::Water);
}

void AMakwaCharacter::Makw_ConsumeResource(EMakw_Resource Resource)
{
	const bool bFood = Resource == EMakw_Resource::Food;
	const double ConfirmUntil = bFood ? Makw_FoodConfirmUntil : Makw_WaterConfirmUntil;
	Makw_FoodConfirmUntil = -1.0;
	Makw_WaterConfirmUntil = -1.0;

	const APlayerController* PC = Cast<APlayerController>(GetController());
	UWorld* World = GetWorld();
	UGameInstance* Instance = GetGameInstance();
	if (!IsValid(PC) || !PC->IsLocalController() || PC->IsLookInputIgnored() ||
		!World || !Instance)
	{
		return;
	}

	UMakw_SurvivalSubsystem* Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>();
	if (!IsValid(Survival))
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const bool bConfirmed = Now <= ConfirmUntil;
	if (Survival->Makw_GetCount(Resource) > 0 &&
		Survival->Makw_RequiresExcessConfirmation(Resource) && !bConfirmed)
	{
		// A second press of the same action confirms excess consumption.
		double& Deadline = bFood ? Makw_FoodConfirmUntil : Makw_WaterConfirmUntil;
		Deadline = Now + 3.0;
		Makw_ForwardHUDMessage(bFood
			? NSLOCTEXT("MakwSurvivalInput", "ConfirmFood", "You have eaten enough. Press eat again to continue.")
			: NSLOCTEXT("MakwSurvivalInput", "ConfirmWater", "You have had enough water. Press drink again to continue."), 3.0f);
		return;
	}

	FText Message;
	Survival->Makw_Consume(Resource, bConfirmed, Message);
	if (!Message.IsEmpty())
	{
		Makw_ForwardHUDMessage(Message, 3.0f);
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

bool AMakwaCharacter::Makw_TryMountLadder(AMakw_Ladder* Ladder)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	UMakw_CharacterMovement* Movement = Cast<UMakw_CharacterMovement>(GetCharacterMovement());
	if (!IsValid(Movement))
	{
		UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: character does not have Makw_CharacterMovement."));
		return false;
	}
	if (!IsValid(PC) || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored() || Makw_IsRollActive())
	{
		UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: mount blocked by controller input or roll state."));
		return false;
	}
	return Movement->Makw_TryMount(Ladder);
}

bool AMakwaCharacter::Makw_IsClimbing() const
{
	const UMakw_CharacterMovement* Movement = Cast<UMakw_CharacterMovement>(GetCharacterMovement());
	return IsValid(Movement) && Movement->Makw_IsClimbing();
}

float AMakwaCharacter::Makw_GetClimbVelocity() const
{
	return Makw_IsClimbing() ? static_cast<float>(GetVelocity().Z) : 0.0f;
}

void AMakwaCharacter::Makw_DetachLadder()
{
	if (UMakw_CharacterMovement* Movement = Cast<UMakw_CharacterMovement>(GetCharacterMovement()))
	{
		Movement->Makw_Detach();
	}
}

void AMakwaCharacter::DoMove(float Right, float Forward)
{
	if (Makw_IsClimbing())
	{
		AddMovementInput(FVector::UpVector, Forward);
		return;
	}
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
	if (Makw_IsClimbing())
	{
		if (GetController() && !GetController()->IsMoveInputIgnored())
		{
			if (UMakw_CharacterMovement* Movement = Cast<UMakw_CharacterMovement>(GetCharacterMovement()))
			{
				Movement->Makw_JumpOffLadder();
			}
		}
		return;
	}
	if (Makw_CanSpendStamina(Makw_JumpCost) && !Makw_IsRollActive())
	{
		Jump();
	}
}

void AMakwaCharacter::DoJumpEnd()
{
	StopJumping();
}

void AMakwaCharacter::Makw_TryInteract()
{
	if (Makw_IsClimbing())
	{
		return;
	}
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
	World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
	AActor* Target = Hit.GetActor();

	if (IMakw_Interactable* Native = Cast<IMakw_Interactable>(Target))
	{
		Native->Makw_InteractNative(this);
		return;
	}

	// A camera ray can miss a narrow ladder or hit the wall behind it.
	// Search only on interaction input; no per-frame actor scan.
	if (!PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() && !Makw_IsRollActive())
	{
		const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Position = GetActorLocation();
		AMakw_Ladder* Nearest = nullptr;
		double BestDistance = TNumericLimits<double>::Max();
		for (TActorIterator<AMakw_Ladder> It(World); It; ++It)
		{
			AMakw_Ladder* Ladder = *It;
			if (!IsValid(Ladder) || Ladder->IsHidden() || !Ladder->GetActorEnableCollision())
			{
				continue;
			}
			const FVector Bottom = Ladder->Makw_GetClimbPoint(false, HalfHeight);
			const FVector Top = Ladder->Makw_GetClimbPoint(true, HalfHeight);
			const bool bTop = FMath::Abs(Position.Z - Top.Z) < FMath::Abs(Position.Z - Bottom.Z);
			const FVector Entry = bTop ? Top : Bottom;
			const FVector Exit = Ladder->Makw_GetExitPoint(bTop, HalfHeight);
			const double Distance = FMath::Min(FVector::DistSquared(Position, Entry), FVector::DistSquared(Position, Exit));
			const double Range = FMath::Max(1.0, static_cast<double>(Ladder->Makw_MountRange));
			if (Distance <= FMath::Square(Range) && Distance < BestDistance)
			{
				BestDistance = Distance;
				Nearest = Ladder;
			}
		}
		if (IsValid(Nearest))
		{
			UE_LOG(LogTemp, Display, TEXT("Makw Ladder: nearby candidate %s."), *GetNameSafe(Nearest));
			if (Makw_TryMountLadder(Nearest))
			{
				return;
			}
		}
	}
	if (IsValid(Target))
	{
		Makw_InteractLegacy(Target);
	}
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
			if (const AMakw_Ladder* Ladder = Cast<AMakw_Ladder>(Actor))
			{
				if (!Ladder->Makw_CanShowPrompt(this))
				{
					continue;
				}
			}
			return Actor;
		}
	}

	if (const AMakw_Ladder* Ladder = Cast<AMakw_Ladder>(LegacyActor))
	{
		return Ladder->Makw_CanShowPrompt(this) ? LegacyActor : nullptr;
	}
	return IsValid(LegacyActor) ? LegacyActor : nullptr;
}
