#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Makw_Interactable.h"
#include "Makw_Ladder.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class MAKWA_API AMakw_Ladder : public AActor, public IMakw_Interactable
{
    GENERATED_BODY()

public:
    AMakw_Ladder();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Makw_InteractNative(AMakwaCharacter* Interactor) override;

    FVector Makw_GetClimbPoint(bool bTop, float HalfHeight, float CapsuleRadius = 42.0f) const;
    FVector Makw_GetExitPoint(bool bTop, float HalfHeight, float CapsuleRadius = 42.0f) const;
    FQuat Makw_GetFacing() const;
    bool Makw_CanShowPrompt(const AMakwaCharacter* Character) const;
    bool Makw_HasValidClimbTransform() const;
    double Makw_GetTopTransferZ(float HalfHeight) const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Ladder")
    TObjectPtr<UStaticMeshComponent> Makw_Mesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Ladder")
    TObjectPtr<UBoxComponent> Makw_InteractionBox;

    // Solid collision is independent of the larger interaction volume.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Ladder")
    TObjectPtr<UBoxComponent> Makw_SolidCollision;

    // Fit the built-in mesh to the ladder's local height and center its base at the actor origin.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder")
    bool bMakw_AutoFitMesh = true;

    // Length along the ladder local Z axis, in cm before actor scaling.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="100.0", UIMin="100.0"))
    float Makw_Height = 300.0f;

    // Actor +X is the climbing side. Positions are capsule CENTER offsets.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="1.0"))
    float Makw_ClimbOffset = 65.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="1.0"))
    float Makw_BottomExitOffset = 130.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="1.0"))
    float Makw_TopExitOffset = 85.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="1.0"))
    float Makw_MountRange = 180.0f;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UFUNCTION()
    void Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    void Makw_UpdateInteractionVolume();
    TArray<TWeakObjectPtr<AMakwaCharacter>> Makw_PromptCharacters;
    void Makw_UpdateSolidCollision();
    double Makw_GetMinimumClearance(float CapsuleRadius, float HalfHeight = 96.0f, bool bBack = false) const;
};
