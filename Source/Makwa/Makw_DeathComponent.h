#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "Makw_DeathComponent.generated.h"

class AMakwaCharacter;
class AMakw_PlayerCorpse;
class APlayerController;
class UUserWidget;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EMakw_LifeState : uint8
{
    Alive,
    Dead,
    Spirit
};

UCLASS(ClassGroup=(Makw), meta=(BlueprintSpawnableComponent))
class MAKWA_API UMakw_DeathComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UMakw_DeathComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UFUNCTION(BlueprintPure, Category="Makw|Death")
    EMakw_LifeState Makw_GetLifeState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Makw|Death")
    float Makw_GetHealth() const { return Health; }
    UFUNCTION(BlueprintCallable, Category="Makw|Death")
    void Makw_ApplyDamage(float Amount);
    UFUNCTION(BlueprintCallable, Category="Makw|Death")
    void Makw_Heal(float Amount);
    UFUNCTION(BlueprintCallable, Category="Makw|Death")
    bool Makw_SetCheckpoint();
    UFUNCTION(BlueprintCallable, Category="Makw|Death")
    bool Makw_ReleaseSpirit();
    UFUNCTION(BlueprintCallable, Category="Makw|Death")
    bool Makw_TryReclaim();
    UFUNCTION(BlueprintPure, Category="Makw|Death")
    bool Makw_CanReclaim() const;
    UFUNCTION(BlueprintCallable, Category="Makw|Death")
    void Makw_EmergencyRecover();

    void Makw_HandleLanding(float DownSpeed);
    bool Makw_HandleVoid();

    UPROPERTY(EditDefaultsOnly, Category="Makw|Health", meta=(ClampMin="0.0", UIMin="0.0"))
    float PassiveRegenPerSecond = 1.0f;

    UPROPERTY(EditDefaultsOnly, Category="Makw|Death", meta=(ClampMin="0.0"))
    float SafeImpactSpeed = 760.0f;
    UPROPERTY(EditDefaultsOnly, Category="Makw|Death", meta=(ClampMin="1.0"))
    float LethalImpactSpeed = 1400.0f;
    UPROPERTY(EditDefaultsOnly, Category="Makw|Death", meta=(ClampMin="50.0"))
    float ReclaimRange = 180.0f;

private:
    EMakw_LifeState State = EMakw_LifeState::Alive;
    float Health = 100.0f;
    FTimerHandle PassiveRegenTimer;
    void UpdatePassiveRegen();
    FTransform InitialCheckpoint;
    FTransform Checkpoint;
    bool bHasCheckpoint = false;
    bool bOwnInputLock = false;
    bool bGhostVisuals = false;
    bool bPlayerMeshHiddenByDeath = false;
    bool bOldSaturationOverride = false;
    float OldBlendWeight = 1.0f;
    FVector4 OldSaturation = FVector4(1, 1, 1, 1);
    TWeakObjectPtr<APlayerController> LockedController;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> HiddenWeapons;
    UPROPERTY(Transient)
    TObjectPtr<AMakw_PlayerCorpse> Corpse;
    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> Overlay;

    AMakwaCharacter* Player() const;
    void EnterDeath(bool bSpawnCorpse);
    void RestoreLife(float NewHealth);
    bool TeleportToCheckpoint();
    void SetGhostVisuals(bool bEnabled);
    void ReleaseInputLock();
    void SetSurvivalRunning(bool bRunning);
    void NotifyHealth();
    void ShowOverlay();
    void RemoveOverlay();
};
