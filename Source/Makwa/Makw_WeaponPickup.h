#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Makw_Interactable.h"
#include "Makw_WeaponPickup.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class USoundBase;

// Single local-player weapon slot. The equipped component belongs to the character.
UCLASS(Blueprintable)
class MAKWA_API AMakw_WeaponPickup : public AActor, public IMakw_Interactable
{
    GENERATED_BODY()

public:
    AMakw_WeaponPickup();
    virtual void Makw_InteractNative(AMakwaCharacter* Interactor) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Weapon")
    TObjectPtr<USceneComponent> Makw_Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Weapon")
    TObjectPtr<UStaticMeshComponent> Makw_Mesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Weapon")
    TObjectPtr<UBoxComponent> Makw_InteractionBox;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Weapon")
    FName Makw_HandSocket = TEXT("Makw_WeaponSocket");

    // Socket-relative transform, independent of the pickup's world placement.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Weapon")
    FTransform Makw_EquippedTransform = FTransform::Identity;

private:
    UPROPERTY(EditDefaultsOnly, Category="Makw|Audio")
    TObjectPtr<USoundBase> Makw_PickupSound;

    bool bMakw_Collected = false;
    void Makw_UpdateNearbyCharacters(bool bNearby);

    UFUNCTION()
    void Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
