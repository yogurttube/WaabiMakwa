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
class UMakw_DeathComponent;
class APlayerController;
class APlayerCameraManager;
struct FInputActionValue;
enum class EMakw_Resource : uint8;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_MULTICAST_DELEGATE_OneParam(FMakw_StaminaChanged, float);
DECLARE_MULTICAST_DELEGATE_OneParam(FMakw_HealthChanged, float);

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
	FMakw_HealthChanged Makw_OnHealthChanged;

	UFUNCTION(BlueprintPure, Category="Makw|Death")
	float Makw_GetHealth() const;
	UFUNCTION(BlueprintPure, Category="Makw|Death")
	bool Makw_IsAlive() const;
	UFUNCTION(BlueprintPure, Category="Makw|Death")
	bool Makw_IsSpirit() const;
	UFUNCTION(BlueprintCallable, Category="Makw|Death")
	bool Makw_SetDeathCheckpoint();
	UFUNCTION(BlueprintCallable, Category="Makw|Death")
	void Makw_ApplyHealthDamage(float Amount);
	UFUNCTION(BlueprintCallable, Category="Makw|Death")
	void Makw_HealHealth(float Amount);
	void Makw_CancelNarrativeForDeath();
	void Makw_EmergencyRecover();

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

	// Narrative text uses the existing bottom-screen message Blueprint event.
	UFUNCTION(BlueprintCallable, Category="Makw|Narrative")
	void Makw_ShowMonologue(const FText& Thought, float Duration = 5.0f);

	UFUNCTION(BlueprintCallable, Category="Makw|Narrative")
	void Makw_RecordReflection(FName DiscoveryID, const FText& Thought);

	void Makw_PlayBonfireReflection(const FText& OpeningThought, const FText& MealMessage, float LineDuration);

	UFUNCTION(BlueprintPure, Category="Makw|Interaction")
	AActor* Makw_GetPromptActor(AActor* LegacyActor) const;

	void Makw_SetNearbyInteractable(AActor* Interactable, bool bNearby);

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Death", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UMakw_DeathComponent> Makw_Death;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Narrative", meta=(ClampMin="0.0", ClampMax="20.0"))
	float Makw_MonologueZoomDegrees = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Narrative", meta=(ClampMin="0.05", ClampMax="1.0"))
	float Makw_MonologueBlendTime = 0.3f;

	FTimerHandle Makw_MonologueCameraTimer;
	TWeakObjectPtr<APlayerController> Makw_MonologueController;
	TWeakObjectPtr<APlayerCameraManager> Makw_MonologueCamera;
	bool bMakw_MonologueActive = false;
	float Makw_MonologueOriginalFOV = 90.0f;
	float Makw_MonologueTargetFOV = 80.0f;
	float Makw_MonologueActiveBlend = 0.3f;
	float Makw_MonologueDuration = 5.0f;
	double Makw_MonologueStartTime = 0.0;

	// Session-only discovery history; no SaveGame schema changes.
	TSet<FName> Makw_RecordedReflections;
	TArray<FText> Makw_PendingReflections;
	TArray<FText> Makw_ActiveReflectionLines;
	int32 Makw_NextReflectionLine = 0;
	float Makw_ReflectionLineDuration = 5.0f;
	double Makw_NextReflectionTime = 0.0;

	void Makw_UpdateMonologueCamera();
	void Makw_EndMonologueCamera();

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
	virtual void UnPossessed() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;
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
