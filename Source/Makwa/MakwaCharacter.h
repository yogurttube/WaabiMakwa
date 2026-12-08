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
class UMakw_JournalWidget;
class UTexture2D;
class USoundBase;

enum class EMakw_PassageDiscovery : uint8
{
	Note,
	BeamScratches,
	Spear,
	Crow,
	Bear,
	Count
};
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

	// Call from LETTER_1's successful read/close path, not from every interaction.
	UFUNCTION(BlueprintCallable, Category="Makw|Journal")
	void Makw_ReadQuestNote();

	UFUNCTION(BlueprintPure, Category="Makw|Journal")
	bool Makw_IsJournalUnlocked() const { return bMakw_JournalUnlocked; }

	void Makw_SetJournalResting(bool bResting);
	FText Makw_GetJournalEntry() const;

	// The Stage pin is retained for existing Blueprint calls.
	UFUNCTION(BlueprintCallable, Category="Makw|Journal")
	void Makw_RecordBeamJournal(int32 Stage);
	UFUNCTION(BlueprintCallable, Category="Makw|Journal")
	void Makw_RecordBearJournal();
	void Makw_RecordCrowJournal(bool bFed);
	void Makw_RecordSpearDiscovery();
	bool Makw_CanOpenPassage() const;

	UTexture2D* Makw_GetJournalBackground() const;
	UTexture2D* Makw_GetJournalSketch(int32 Slot) const;
	FText Makw_GetJournalReflection(int32 Slot) const;
	bool Makw_HasJournalDiscovery(int32 Slot) const;

	UFUNCTION(BlueprintPure, Category="Makw|Interaction")
	AActor* Makw_GetPromptActor(AActor* LegacyActor) const;

	void Makw_SetNearbyInteractable(AActor* Interactable, bool bNearby);

private:
	bool Makw_HasPassageDiscovery(EMakw_PassageDiscovery Discovery) const;
	void Makw_ConfirmRestDiscoveries();
	void Makw_QueuePassageReveal();
	void Makw_TryStartPassageReveal();
	void Makw_FinishPassageReveal();
	FTimerHandle Makw_PassageRevealTimer;
	bool bMakw_RevealPassageAfterMonologue = false;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Audio")
	TObjectPtr<USoundBase> Makw_MonologueZoomSound;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Audio")
	TObjectPtr<USoundBase> Makw_JournalPageSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Death", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UMakw_DeathComponent> Makw_Death;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal", meta=(MultiLine=true))
	FText Makw_QuestNoteEntry;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal", meta=(MultiLine=true))
	FText Makw_QuestRestThought;

	// Hard asset references on the character defaults also include textures in cooking.
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalBackground;
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalBeamLow;
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalBeamMiddle;
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalBeamHigh;
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalCrowFed;
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalCrowFallen;
	UPROPERTY(EditDefaultsOnly, Category="Makw|Journal|Artwork")
	TObjectPtr<UTexture2D> Makw_JournalBear;

	// Zero means unseen; crow outcome is write-once for this encounter.
	enum class EMakw_JournalCrow : uint8 { Unseen, Fed, Fallen };
	EMakw_JournalCrow Makw_JournalCrowOutcome = EMakw_JournalCrow::Unseen;
	bool bMakw_JournalBeamSeen = false;
	bool bMakw_JournalBearSeen = false;
	bool bMakw_FoundSpear = false;
	TBitArray<> Makw_ConfirmedPassageDiscoveries = TBitArray<>(false, static_cast<int32>(EMakw_PassageDiscovery::Count));

	UPROPERTY(Transient)
	TObjectPtr<UMakw_JournalWidget> Makw_JournalWidget;
	UPROPERTY(Transient)
	TObjectPtr<UMakw_JournalWidget> Makw_JournalRestButton;
	TWeakObjectPtr<APlayerController> Makw_JournalMouseController;
	bool bMakw_JournalOwnsMouseMode = false;
	void Makw_UpdateJournalControls();
	void Makw_ReleaseJournalMouse();
	friend class UMakw_JournalWidget;
	friend class FMakw_OmenTriggerTest;
	TWeakObjectPtr<APlayerController> Makw_JournalController;
	TWeakObjectPtr<AActor> Makw_JournalRestView;
	bool bMakw_QuestNoteRead = false;
	bool bMakw_JournalUnlocked = false;
	bool bMakw_UnlockJournalAfterReflection = false;
	bool bMakw_JournalResting = false;
	void Makw_ToggleJournal();
	void Makw_CloseJournal();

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
