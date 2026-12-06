// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "TimerManager.h"
#include "MakwaCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UAnimMontage;
class AMakw_Ladder;
struct FInputActionValue;
enum class EMakw_Resource : uint8;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_MULTICAST_DELEGATE_OneParam(FMakw_StaminaChanged, float);

UCLASS(abstract)
class AMakwaCharacter : public ACharacter
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

protected:
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Input")
	TObjectPtr<UInputAction> Makw_InteractAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Input")
	TObjectPtr<UInputAction> Makw_EatAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Input")
	TObjectPtr<UInputAction> Makw_DrinkAction = nullptr;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Stamina", meta=(ClampMin="1.0", ClampMax="100.0"))
	float Makw_JumpCost = 15.0f;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Stamina", meta=(ClampMin="1.0", ClampMax="100.0"))
	float Makw_RollCost = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Stamina", meta=(ClampMin="0.0"))
	float Makw_StaminaRegenDelay = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Stamina", meta=(ClampMin="1.0"))
	float Makw_StaminaRegenRate = 25.0f;

public:
	FMakw_StaminaChanged Makw_OnStaminaChanged;

	UFUNCTION(BlueprintPure, Category="Makw|Stamina")
	float Makw_GetStamina() const { return Makw_Stamina; }

	UFUNCTION(BlueprintCallable, Category="Makw|Stamina")
	bool Makw_TryRoll(UAnimMontage* Montage);

	UFUNCTION(BlueprintCallable, Category="Makw|Interaction")
	void Makw_TryInteract();

	UFUNCTION(BlueprintImplementableEvent, Category="Makw|Interaction")
	void Makw_InteractLegacy(AActor* HitActor);

	UFUNCTION(BlueprintImplementableEvent, Category="Makw|HUD")
	void Makw_ForwardHUDMessage(const FText& Message, float Duration);

	UFUNCTION(BlueprintPure, Category="Makw|Interaction")
	AActor* Makw_GetPromptActor(AActor* LegacyActor) const;

	void Makw_SetNearbyInteractable(AActor* Interactable, bool bNearby);

private:
	float Makw_Stamina = 100.0f;
	FTimerHandle Makw_StaminaTimer;
	double Makw_LastRegenTime = 0.0;
	TWeakObjectPtr<UAnimMontage> Makw_ActiveRoll;

	bool Makw_CanSpendStamina(float Cost) const;
	bool Makw_IsRollActive() const;
	void Makw_SpendStamina(float Cost);
	void Makw_RegenerateStamina();

	TArray<TWeakObjectPtr<AActor>> Makw_NearbyInteractables;

	double Makw_FoodConfirmUntil = -1.0;
	double Makw_WaterConfirmUntil = -1.0;

	void Makw_Eat();
	void Makw_Drink();
	void Makw_ConsumeResource(EMakw_Resource Resource);

public:
	AMakwaCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	bool Makw_TryMountLadder(AMakw_Ladder* Ladder);

	UFUNCTION(BlueprintPure, Category="Makw|Ladder")
	bool Makw_IsClimbing() const;

	UFUNCTION(BlueprintPure, Category="Makw|Ladder")
	float Makw_GetClimbVelocity() const;

	UFUNCTION(BlueprintCallable, Category="Makw|Ladder")
	void Makw_DetachLadder();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:
	void Move(const FInputActionValue& Value);

	void Look(const FInputActionValue& Value);

public:
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};
