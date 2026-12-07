#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Actor.h"
#include "Engine/HitResult.h"
#include "TimerManager.h"
#include "Makw_Interactable.h"
#include "Makw_CrowEncounter.generated.h"

class UAnimSequence;
class UBoxComponent;
class UProjectileMovementComponent;
class USkeletalMeshComponent;
class USphereComponent;
class USoundBase;
class ATargetPoint;
class APlayerController;
class ACameraActor;

DECLARE_MULTICAST_DELEGATE_TwoParams(FMakw_CrowImpact, const FVector&, float);

UCLASS()
class MAKWA_API UMakw_CrowPrompt : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

UCLASS(Blueprintable)
class MAKWA_API AMakw_CrowCorpse : public AActor
{
	GENERATED_BODY()

public:
	AMakw_CrowCorpse();
	float Makw_PlayImpact();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Crow")
	TObjectPtr<USkeletalMeshComponent> Makw_Mesh;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<UAnimSequence> Makw_GroundedAnimation;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<UAnimSequence> Makw_ImpactAnimation;

private:
	FTimerHandle Makw_PoseTimer;
	void Makw_FreezePose();
};

UCLASS(Blueprintable)
class MAKWA_API AMakw_DeadCrow : public AActor
{
	GENERATED_BODY()

public:
	AMakw_DeadCrow();
	bool Makw_HasCorpseClass() const;
	float Makw_StartFall(const FVector& LandingPoint);
	TSubclassOf<AMakw_CrowCorpse> Makw_GetCorpseClass() const { return Makw_CorpseClass; }
	FMakw_CrowImpact Makw_OnLanded;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Crow")
	TObjectPtr<USphereComponent> Makw_Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Crow")
	TObjectPtr<USkeletalMeshComponent> Makw_Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Crow")
	TObjectPtr<UProjectileMovementComponent> Makw_FallMovement;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<UAnimSequence> Makw_FallingAnimation;

	// Fallback pose if the corpse cannot be spawned.
	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<UAnimSequence> Makw_DeathAnimation;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TSubclassOf<AMakw_CrowCorpse> Makw_CorpseClass;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<USoundBase> Makw_ImpactSound;

private:
	bool bMakw_Impacted = false;

	FTimerHandle Makw_FallTimer;
	FVector Makw_FallStart = FVector::ZeroVector;
	FVector Makw_FallEnd = FVector::ZeroVector;
	double Makw_FallStartTime = 0.0;
	float Makw_FallDuration = 1.0f;
	void Makw_AdvanceFall();
	void Makw_OnImpact(const FVector& ImpactPoint);
};

UCLASS(Blueprintable)
class MAKWA_API AMakw_CrowEncounter : public AActor, public IMakw_Interactable
{
	GENERATED_BODY()

public:
	AMakw_CrowEncounter();
	virtual void Makw_InteractNative(AMakwaCharacter* Interactor) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Crow")
	TObjectPtr<USkeletalMeshComponent> Makw_Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Crow")
	TObjectPtr<UBoxComponent> Makw_InteractionBox;

	UPROPERTY(EditInstanceOnly, Category="Makw|Crow")
	FName Makw_ChoiceID;

	UPROPERTY(EditInstanceOnly, Category="Makw|Crow")
	TObjectPtr<ATargetPoint> Makw_DropPoint;

	UPROPERTY(EditInstanceOnly, Category="Makw|Crow")
	TObjectPtr<ATargetPoint> Makw_LandingPoint;

	UPROPERTY(EditInstanceOnly, Category="Makw|Crow|Camera")
	TObjectPtr<ACameraActor> Makw_DeathCamera;

	UPROPERTY(EditAnywhere, Category="Makw|Crow|Camera", meta=(ClampMin="0.1"))
	float Makw_ImpactHold = 1.5f;

	UPROPERTY(EditAnywhere, Category="Makw|Crow|Camera", meta=(ClampMin="1.0"))
	float Makw_FallTimeout = 8.0f;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TSubclassOf<AMakw_DeadCrow> Makw_DeadCrowClass;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<UAnimSequence> Makw_IdleAnimation;

	UPROPERTY(EditAnywhere, Category="Makw|Crow")
	TObjectPtr<UAnimSequence> Makw_EatAnimation;

	// These lines play only after the decline cinematic confirms an impact.
	UPROPERTY(EditAnywhere, Category="Makw|Narrative", meta=(MultiLine=true))
	FText Makw_DeathThought = NSLOCTEXT("MakwCrowNarrative", "DeathThought", "Was that meant for me?");

	UPROPERTY(EditAnywhere, Category="Makw|Narrative", meta=(MultiLine=true))
	FText Makw_DeathBonfireThought = NSLOCTEXT("MakwCrowNarrative", "DeathReflection", "I keep thinking about the crow. Perhaps I should have spared some of what I had.");

	UPROPERTY(EditAnywhere, Category="Makw|Narrative", meta=(ClampMin="0.5", ClampMax="30.0"))
	float Makw_DeathThoughtDuration = 5.0f;

private:
	bool bMakw_CrowLanded = false;
	bool bMakw_Resolved = false;
	bool bMakw_InputBound = false;
	FTimerHandle Makw_AnimationTimer;
	FTimerHandle Makw_CameraTimer;
	FTimerHandle Makw_SequenceTimer;
	TWeakObjectPtr<ACameraActor> Makw_RuntimeCamera;
	TWeakObjectPtr<AActor> Makw_PreviousViewTarget;
	TWeakObjectPtr<AMakw_DeadCrow> Makw_FallingCrow;
	bool bMakw_CinematicActive = false;
	uint8 Makw_PreviousMovementMode = 0;
	uint8 Makw_PreviousCustomMode = 0;
	FVector Makw_DeathFocus = FVector::ZeroVector;
	TWeakObjectPtr<AMakwaCharacter> Makw_ActiveCharacter;
	TWeakObjectPtr<APlayerController> Makw_ActiveController;

	UPROPERTY(Transient)
	TObjectPtr<UMakw_CrowPrompt> Makw_Prompt;

	void Makw_PlayIdle();
	void Makw_ResolveVisuals(bool bFed);
	void Makw_ShowPrompt(AMakwaCharacter* Character);
	void Makw_ClosePrompt();
	void Makw_Feed();
	void Makw_Decline();
	void Makw_TrackFallingCrow();
	void Makw_OnCrowLanded(const FVector& ImpactPoint, float AnimationDuration);
	void Makw_FinishDeathSequence();
	void Makw_RestoreControl();
	void Makw_ReplaceOriginal();
	bool Makw_CanChoose() const;

	UFUNCTION()
	void Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
