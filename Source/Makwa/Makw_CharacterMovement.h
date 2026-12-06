#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Makw_CharacterMovement.generated.h"

class AMakw_Ladder;

UCLASS()
class MAKWA_API UMakw_CharacterMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    static constexpr uint8 Makw_LadderMode = 1;

    bool Makw_IsClimbing() const;
    bool Makw_TryMount(AMakw_Ladder* Ladder);
    void Makw_Detach();
    void Makw_JumpOffLadder();

    // Distance along the rail from which Space jumps onto the upper ledge.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="0.0"))
    float Makw_TopJumpRange = 90.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="1.0"))
    float Makw_TopJumpZ = 550.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Ladder", meta=(ClampMin="1.0"))
    float Makw_ClimbSpeed = 140.0f;

protected:
    virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
    virtual void PhysicsRotation(float DeltaTime) override;
    virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

private:
    TWeakObjectPtr<AMakw_Ladder> Makw_ActiveLadder;
    bool Makw_MoveTo(const FVector& Target, const FQuat& Facing);
    bool Makw_TryExit(bool bTop);
};
