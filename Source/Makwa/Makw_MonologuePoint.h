#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Makw_Interactable.h"
#include "Makw_MonologuePoint.generated.h"

class UBoxComponent;
class AMakwaCharacter;

// Place over an existing environmental prop; the box is not a physical obstacle.
UCLASS(Blueprintable)
class MAKWA_API AMakw_MonologuePoint : public AActor, public IMakw_Interactable
{
    GENERATED_BODY()

public:
    AMakw_MonologuePoint();
    virtual void Makw_InteractNative(AMakwaCharacter* Interactor) override;
    bool Makw_CanExamineTarget(const AActor* Target, const AMakwaCharacter* Interactor) const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Narrative")
    TObjectPtr<UBoxComponent> Makw_InteractionBox;

    // Optional existing passive prop. Its own visibility collision receives the E trace.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Makw|Narrative")
    TObjectPtr<AActor> Makw_ExamineActor;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Narrative", meta=(MultiLine=true))
    FText Makw_Thought;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Narrative", meta=(ClampMin="0.5", ClampMax="30.0"))
    float Makw_Duration = 5.0f;

    // Optional longer thought, played once at a later bonfire rest.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Narrative", meta=(MultiLine=true))
    FText Makw_BonfireThought;

    // Unique across the level; actor name is the fallback for this session.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Narrative")
    FName Makw_DiscoveryID;

    UPROPERTY(EditInstanceOnly, Category="Makw|Journal")
    bool bMakw_RecordBearJournal = false;

    // 0 = not a beam discovery; 1..3 = highest set of scratches observed.
    UPROPERTY(EditInstanceOnly, Category="Makw|Journal", meta=(ClampMin="0", ClampMax="3"))
    int32 Makw_JournalBeamStage = 0;

private:
    UFUNCTION()
    void Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    TArray<TWeakObjectPtr<AMakwaCharacter>> Makw_NearbyCharacters;
    void Makw_RegisterCharacter(AMakwaCharacter* Character);
};
