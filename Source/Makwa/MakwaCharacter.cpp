// Copyright Epic Games, Inc. All Rights Reserved.

#include "MakwaCharacter.h"
#include "Makw_DeathComponent.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Makw_CharacterMovement.h"
#include "Makw_Ladder.h"
#include "Makw_MonologuePoint.h"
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
	Makw_Death = CreateDefaultSubobject<UMakw_DeathComponent>(TEXT("Makw_Death"));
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
	Makw_EndMonologueCamera();
	GetWorldTimerManager().ClearTimer(Makw_StaminaTimer);
	Super::EndPlay(EndPlayReason);
}

void AMakwaCharacter::UnPossessed()
{
	Makw_EndMonologueCamera();
	Super::UnPossessed();
}

void AMakwaCharacter::Makw_ShowMonologue(const FText& Thought, float Duration)
{
	if (!Makw_IsAlive() || Thought.IsEmpty() || !IsLocallyControlled() || bMakw_MonologueActive)
	{
		return;
	}

	const float SafeDuration = FMath::IsFinite(Duration) ? FMath::Clamp(Duration, 0.5f, 30.0f) : 5.0f;
	APlayerController* PC = Cast<APlayerController>(GetController());
	UWorld* World = GetWorld();
	APlayerCameraManager* Camera = nullptr;
	if (IsValid(PC))
	{
		Camera = PC->PlayerCameraManager;
	}
	if (!World || !IsValid(PC) || !IsValid(Camera) || !PC->IsLocalController())
	{
		Makw_ForwardHUDMessage(Thought, SafeDuration);
		return;
	}

	// The active camera can be the bonfire camera, not just FollowCamera.
	Makw_MonologueController = PC;
	Makw_MonologueCamera = Camera;
	Makw_MonologueOriginalFOV = Camera->GetFOVAngle();
	Makw_MonologueTargetFOV = FMath::Max(5.0f, Makw_MonologueOriginalFOV - FMath::Clamp(Makw_MonologueZoomDegrees, 0.0f, 20.0f));
	Makw_MonologueActiveBlend = FMath::Min(FMath::Clamp(Makw_MonologueBlendTime, 0.05f, 1.0f), SafeDuration * 0.5f);
	Makw_MonologueDuration = SafeDuration;
	Makw_MonologueStartTime = World->GetTimeSeconds();
	bMakw_MonologueActive = true;

	// IgnoreLookInput stacks: release exactly this lock when the thought ends.
	PC->SetIgnoreLookInput(true);
	GetWorldTimerManager().SetTimer(Makw_MonologueCameraTimer, this,
		&AMakwaCharacter::Makw_UpdateMonologueCamera, 1.0f / 60.0f, true);
	Makw_ForwardHUDMessage(Thought, SafeDuration);
}

void AMakwaCharacter::Makw_RecordReflection(FName DiscoveryID, const FText& Thought)
{
	if (!Makw_IsAlive() || !IsLocallyControlled() || DiscoveryID.IsNone() || Thought.IsEmpty() || Makw_RecordedReflections.Contains(DiscoveryID))
	{
		return;
	}
	Makw_RecordedReflections.Add(DiscoveryID);
	Makw_PendingReflections.Add(Thought);
}

void AMakwaCharacter::Makw_PlayBonfireReflection(const FText& OpeningThought, const FText& MealMessage, float LineDuration)
{
	if (bMakw_MonologueActive || !IsLocallyControlled())
	{
		return;
	}
	TArray<FText> Lines;
	if (!MealMessage.IsEmpty()) { Lines.Add(MealMessage); }
	if (!OpeningThought.IsEmpty()) { Lines.Add(OpeningThought); }
	// Keep the scene short; remaining discoveries wait for the next rest.
	const int32 Count = FMath::Min(3, Makw_PendingReflections.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Lines.Add(Makw_PendingReflections[Index]);
	}
	if (Lines.IsEmpty()) { return; }
	const float Seconds = FMath::IsFinite(LineDuration) ? FMath::Clamp(LineDuration, 2.0f, 15.0f) : 5.0f;
	Makw_ShowMonologue(Lines[0], Seconds);
	if (!bMakw_MonologueActive) { return; }
	Makw_ActiveReflectionLines = MoveTemp(Lines);
	Makw_NextReflectionLine = 1;
	Makw_ReflectionLineDuration = Seconds;
	Makw_NextReflectionTime = Makw_MonologueStartTime + Seconds;
	Makw_MonologueDuration = Seconds * Makw_ActiveReflectionLines.Num();
	// Remove only the queued discoveries selected for this scene.
	if (Count > 0) { Makw_PendingReflections.RemoveAt(0, Count); }
}

void AMakwaCharacter::Makw_UpdateMonologueCamera()
{
	UWorld* World = GetWorld();
	APlayerController* PC = Makw_MonologueController.Get();
	APlayerCameraManager* Camera = Makw_MonologueCamera.Get();
	if (!bMakw_MonologueActive || !World || !IsValid(PC) || !IsValid(Camera) ||
		GetController() != PC || PC->PlayerCameraManager != Camera)
	{
		Makw_EndMonologueCamera();
		return;
	}

	// Display one thought at a time, holding the same camera lock throughout.
	if (Makw_ActiveReflectionLines.IsValidIndex(Makw_NextReflectionLine) &&
		World->GetTimeSeconds() >= Makw_NextReflectionTime)
	{
		Makw_ForwardHUDMessage(Makw_ActiveReflectionLines[Makw_NextReflectionLine++], Makw_ReflectionLineDuration);
		Makw_NextReflectionTime = World->GetTimeSeconds() + Makw_ReflectionLineDuration;
		// A long frame should not truncate the remaining lines.
		Makw_MonologueDuration = static_cast<float>(Makw_NextReflectionTime - Makw_MonologueStartTime) +
			(Makw_ActiveReflectionLines.Num() - Makw_NextReflectionLine) * Makw_ReflectionLineDuration;
	}
	const float Elapsed = static_cast<float>(FMath::Max(0.0, static_cast<double>(World->GetTimeSeconds()) - Makw_MonologueStartTime));
	if (Elapsed >= Makw_MonologueDuration + Makw_MonologueActiveBlend)
	{
		Makw_EndMonologueCamera();
		return;
	}

	const float LinearAlpha = Elapsed < Makw_MonologueDuration
		? FMath::Clamp(Elapsed / Makw_MonologueActiveBlend, 0.0f, 1.0f)
		: 1.0f - FMath::Clamp((Elapsed - Makw_MonologueDuration) / Makw_MonologueActiveBlend, 0.0f, 1.0f);
	const float Alpha = LinearAlpha * LinearAlpha * (3.0f - 2.0f * LinearAlpha);
	Camera->SetFOV(FMath::Lerp(Makw_MonologueOriginalFOV, Makw_MonologueTargetFOV, Alpha));
}

void AMakwaCharacter::Makw_EndMonologueCamera()
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(Makw_MonologueCameraTimer);
	}
	if (bMakw_MonologueActive)
	{
		if (APlayerCameraManager* Camera = Makw_MonologueCamera.Get())
		{
			Camera->UnlockFOV();
		}
		if (APlayerController* PC = Makw_MonologueController.Get())
		{
			PC->SetIgnoreLookInput(false);
		}
	}
	bMakw_MonologueActive = false;
	Makw_ActiveReflectionLines.Reset();
	Makw_NextReflectionLine = 0;
	Makw_MonologueController.Reset();
	Makw_MonologueCamera.Reset();
}

float AMakwaCharacter::Makw_GetHealth() const
{
	return Makw_Death ? Makw_Death->Makw_GetHealth() : 100.0f;
}

bool AMakwaCharacter::Makw_IsAlive() const
{
	return !Makw_Death || Makw_Death->Makw_GetLifeState() == EMakw_LifeState::Alive;
}

bool AMakwaCharacter::Makw_IsSpirit() const
{
	return Makw_Death && Makw_Death->Makw_GetLifeState() == EMakw_LifeState::Spirit;
}

bool AMakwaCharacter::Makw_SetDeathCheckpoint()
{
	return Makw_Death && Makw_Death->Makw_SetCheckpoint();
}

void AMakwaCharacter::Makw_ApplyHealthDamage(float Amount)
{
	if (Makw_Death) { Makw_Death->Makw_ApplyDamage(Amount); }
}

void AMakwaCharacter::Makw_HealHealth(float Amount)
{
	if (Makw_Death) { Makw_Death->Makw_Heal(Amount); }
}

void AMakwaCharacter::Makw_CancelNarrativeForDeath()
{
	Makw_EndMonologueCamera();
}

void AMakwaCharacter::Makw_EmergencyRecover()
{
	if (Makw_Death) { Makw_Death->Makw_EmergencyRecover(); }
}

void AMakwaCharacter::Landed(const FHitResult& Hit)
{
	const float DownSpeed = static_cast<float>(FMath::Max(0.0, -GetVelocity().Z));
	Super::Landed(Hit);
	if (Makw_Death) { Makw_Death->Makw_HandleLanding(DownSpeed); }
}

void AMakwaCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	if (!Makw_Death || !Makw_Death->Makw_HandleVoid()) { Super::FellOutOfWorld(DamageType); }
}

bool AMakwaCharacter::Makw_CanSpendStamina(float Cost) const
{
	return FMath::IsFinite(Cost) && Cost > 0.0f && (Makw_IsSpirit() || (Makw_IsAlive() && Makw_Stamina >= Cost));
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
	if (!Makw_IsAlive()) { return; }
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
	PlayerInputComponent->BindKey(EKeys::K, IE_Pressed, this, &AMakwaCharacter::Makw_EmergencyRecover).bConsumeInput = false;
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
	if (!Makw_IsAlive()) { return; }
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
	if (!Makw_IsAlive() && !Makw_IsSpirit())
	{
		if (Makw_Death) { Makw_Death->Makw_ReleaseSpirit(); }
		return;
	}
	if (bMakw_MonologueActive || Makw_IsClimbing())
	{
		return;
	}
	if (Makw_IsSpirit() && Makw_Death && Makw_Death->Makw_TryReclaim()) { return; }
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
		if (Makw_IsAlive() || Cast<AMakw_Ladder>(Target))
		{
			Native->Makw_InteractNative(this);
			return;
		}
	}

	// Resolve an explicitly linked passive prop using the same E trace and nearby registry.
	// Native interactables above retain precedence; unrelated targets are never consumed.
	if (Makw_IsAlive() && IsValid(Target) && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() && !Makw_IsRollActive())
	{
		for (int32 Index = Makw_NearbyInteractables.Num() - 1; Index >= 0; --Index)
		{
			AMakw_MonologuePoint* Point = Cast<AMakw_MonologuePoint>(Makw_NearbyInteractables[Index].Get());
			if (IsValid(Point) && Point->Makw_CanExamineTarget(Target, this))
			{
				Point->Makw_InteractNative(this);
				return;
			}
		}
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
	if (Makw_IsAlive() && IsValid(Target))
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
	if (!Makw_IsAlive() && !Makw_IsSpirit()) { return nullptr; }
	for (int32 Index = Makw_NearbyInteractables.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = Makw_NearbyInteractables[Index].Get();
		if (IsValid(Actor) && !Actor->IsHidden() && Actor->GetActorEnableCollision())
		{
			if (Makw_IsSpirit() && !Cast<AMakw_Ladder>(Actor)) { continue; }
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
	return Makw_IsAlive() && IsValid(LegacyActor) ? LegacyActor : nullptr;
}
