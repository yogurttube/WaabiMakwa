#pragma once

#include "Camera/CameraShakeBase.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "Makw_Interactable.h"
#include "Makw_OmenTrigger.generated.h"

class APlayerCameraManager;
class UAudioComponent;
class UBoxComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UParticleSystem;
class UStaticMesh;
class USceneComponent;
class USoundAttenuation;
class USoundBase;

UCLASS()
class UMakw_OmenTriggerState final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UMakw_OmenTriggerState();
	bool IsPassageRevealed() const { return HasDiscoverySceneFinished() && bBonfireReviewComplete; }
	bool HasDiscoverySceneFinished() const { return bDiscoverySceneFinished; }
	void FinishDiscoveryScene();
	void CompleteBonfireReview();

private:
	friend class AMakw_OmenTrigger;
	FSimpleMulticastDelegate OnPassageRevealed;
	bool bDiscoverySceneFinished = false;
	bool bBonfireReviewComplete = false;
	void NotifyPassageReady(bool bWasRevealed);

	UPROPERTY()
	TObjectPtr<USoundBase> PassageReadySound;
	TSet<FName> FiredTriggers;
	TSet<FName> OpenedPassages;
};

UCLASS()
class UMakw_CaveTremorShake final : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UMakw_CaveTremorShake(const FObjectInitializer& ObjectInitializer);
};

UCLASS(meta=(DisplayName="Makw Omen Trigger"))
class MAKWA_API AMakw_OmenTrigger : public AActor, public IMakw_Interactable
{
	GENERATED_BODY()

public:
	AMakw_OmenTrigger();
	virtual void Makw_InteractNative(AMakwaCharacter* Player) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class FMakw_OmenTriggerTest;

	UPROPERTY(VisibleAnywhere, Category="Makw|Omen")
	TObjectPtr<UBoxComponent> TriggerVolume;

	UPROPERTY(VisibleAnywhere, Category="Makw|Passage")
	TObjectPtr<UBoxComponent> TunnelEntryVolume;

	UPROPERTY(EditInstanceOnly, Category="Makw|Passage", meta=(DisplayName="Blocking Rock"))
	TObjectPtr<AActor> BlockingRock;

	UPROPERTY(EditInstanceOnly, Category="Makw|Passage")
	TObjectPtr<AActor> TunnelBlockingRock;

	UPROPERTY(EditAnywhere, Category="Makw|Passage")
	TObjectPtr<UParticleSystem> PassageDust;

	UPROPERTY(EditAnywhere, Category="Makw|Passage")
	TObjectPtr<USoundBase> DislodgeSound;

	UPROPERTY(EditAnywhere, Category="Makw|Passage")
	TObjectPtr<USoundBase> TunnelEntrySound;

	UPROPERTY(EditAnywhere, Category="Makw|Passage")
	TObjectPtr<UStaticMesh> FallingRockMesh;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="1"))
	int32 MinimumGreed = 3;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	bool bTriggerOnce = true;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="0.1", Units="s"))
	float Duration = 4.0f;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="0.0"))
	float ShakeIntensity = 1.0f;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TSubclassOf<UCameraShakeBase> CameraShake;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<USoundBase> RumbleSound;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="0.0"))
	float RumbleVolume = 0.65f;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<USoundAttenuation> RumbleAttenuation;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<UNiagaraSystem> DustEffect;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<UNiagaraSystem> DebrisEffect;

	FTimerHandle EffectTimer;
	TWeakObjectPtr<APlayerCameraManager> ActiveCamera;
	TWeakObjectPtr<UCameraShakeBase> ActiveShake;
	TWeakObjectPtr<UAudioComponent> ActiveRumble;
	FTimerHandle RockEffectsTimer;
	FTimerHandle FallingRocksTimer;
	TWeakObjectPtr<AActor> FallingRocksActor;
	TArray<TWeakObjectPtr<USceneComponent>> RockEffects;
	TArray<TWeakObjectPtr<USceneComponent>> TunnelEffects;
	bool bPassageOpened = false;
	bool bPassageAvailable = false;

	UFUNCTION()
	void OnPlayerEntered(UPrimitiveComponent* Volume, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	UFUNCTION()
	void OnPlayerExited(UPrimitiveComponent* Volume, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 BodyIndex);

	UFUNCTION()
	void OnTunnelEntered(UPrimitiveComponent* Volume, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	void PlayOpeningOmen(const AMakwaCharacter* Player);
	void RefreshPassageVisibility();
	void SpawnPassageEffects(const FVector& Location, TArray<TWeakObjectPtr<USceneComponent>>& Effects);
	void SpawnFallingRocks(const FVector& Location, const FVector& Forward);
	void StopRockEffects();
	void StopEffects();
};
