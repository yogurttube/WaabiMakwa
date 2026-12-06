#include "Makw_CharacterMovement.h"
#include "Makw_Ladder.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/ScopedMovementUpdate.h"
#include "GameFramework/Character.h"

bool UMakw_CharacterMovement::Makw_IsClimbing() const
{
    return MovementMode == MOVE_Custom && CustomMovementMode == Makw_LadderMode;
}

bool UMakw_CharacterMovement::Makw_MoveTo(const FVector& Target, const FQuat& Facing)
{
    FHitResult Hit;
    SafeMoveUpdatedComponent(Target - UpdatedComponent->GetComponentLocation(), Facing, true, Hit);
    const bool bReachedTarget = !Hit.bStartPenetrating && UpdatedComponent->GetComponentLocation().Equals(Target, 0.5);
    if (!bReachedTarget)
    {
        UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: movement blocked by %s / %s."),
            *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()));
    }
    return bReachedTarget;
}

bool UMakw_CharacterMovement::Makw_TryMount(AMakw_Ladder* Ladder)
{
    if (!IsValid(Ladder) || !HasValidData() || !IsMovingOnGround() || Makw_IsClimbing())
    {
        UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: mount rejected (invalid ladder, movement data, or character not grounded)."));
        return false;
    }
    // Use the authored ladder orientation, rather than requiring world Z alignment.
    if (!Ladder->Makw_HasValidClimbTransform())
    {
        UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: %s must point uphill with positive actor scale."), *GetNameSafe(Ladder));
        return false;
    }
    const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
    if (!IsValid(Capsule) || !Capsule->IsQueryCollisionEnabled())
    {
        UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: capsule query collision is disabled."));
        return false;
    }
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float CapsuleRadius = Capsule->GetScaledCapsuleRadius();
    const FVector Location = UpdatedComponent->GetComponentLocation();
    const FVector Bottom = Ladder->Makw_GetClimbPoint(false, HalfHeight, CapsuleRadius);
    const FVector Top = Ladder->Makw_GetClimbPoint(true, HalfHeight, CapsuleRadius);
    const bool bTop = FMath::Abs(Location.Z - Top.Z) < FMath::Abs(Location.Z - Bottom.Z);
    const FVector Entry = bTop ? Top : Bottom;
    const FVector Exit = Ladder->Makw_GetExitPoint(bTop, HalfHeight, CapsuleRadius);
    const float Range = FMath::Max(1.0f, Ladder->Makw_MountRange);
    if (FMath::Min(FVector::DistSquared(Location, Entry), FVector::DistSquared(Location, Exit)) > FMath::Square(Range))
    {
        UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: outside mount range for %s."), *GetNameSafe(Ladder));
        return false;
    }

    // Lift clear of the platform edge before moving horizontally to the rail.
    FScopedMovementUpdate ScopedMove(UpdatedComponent, EScopedUpdate::DeferredUpdates);
    const FQuat Facing = Ladder->Makw_GetFacing();
    double TransferZ = FMath::Max(Location.Z, Entry.Z);
    if (bTop)
    {
        TransferZ = FMath::Max(TransferZ, Ladder->Makw_GetTopTransferZ(HalfHeight));
    }
    const FVector Lift(Location.X, Location.Y, TransferZ);
    const FVector AboveEntry(Entry.X, Entry.Y, TransferZ);
    if (!Makw_MoveTo(Lift, Facing) || !Makw_MoveTo(AboveEntry, Facing) || !Makw_MoveTo(Entry, Facing))
    {
        ScopedMove.RevertMove();
        UE_LOG(LogTemp, Warning, TEXT("Makw Ladder: mount path blocked for %s. Check climb offset, rotation and surrounding collision."), *GetNameSafe(Ladder));
        return false;
    }
    CharacterOwner->StopJumping();
    StopMovementImmediately();
    Makw_ActiveLadder = Ladder;
    SetMovementMode(MOVE_Custom, Makw_LadderMode);
    UE_LOG(LogTemp, Display, TEXT("Makw Ladder: mount %s for %s."), Makw_IsClimbing() ? TEXT("succeeded") : TEXT("failed"), *GetNameSafe(Ladder));
    return Makw_IsClimbing();
}

void UMakw_CharacterMovement::Makw_Detach()
{
    if (Makw_IsClimbing())
    {
        Velocity = FVector::ZeroVector;
        SetMovementMode(MOVE_Falling);
    }
}

void UMakw_CharacterMovement::Makw_JumpOffLadder()
{
    if (!Makw_IsClimbing() || !HasValidData())
    {
        return;
    }

    const AMakw_Ladder* Ladder = Makw_ActiveLadder.Get();
    const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
    if (!IsValid(Ladder) || !IsValid(Capsule))
    {
        Makw_Detach();
        return;
    }

    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FVector Location = UpdatedComponent->GetComponentLocation();
    const FVector Top = Ladder->Makw_GetClimbPoint(true, HalfHeight, Radius);
    if (FVector::DistSquared(Location, Top) > FMath::Square(static_cast<double>(FMath::Max(0.0f, Makw_TopJumpRange))))
    {
        // Space away from the upper end keeps its original drop behavior.
        Makw_Detach();
        return;
    }

    const FVector Exit = Ladder->Makw_GetExitPoint(true, HalfHeight, Radius);
    const FVector TowardExit = (Exit - Location).GetSafeNormal2D();
    const double Distance = FVector::Dist2D(Location, Exit);
    const double HorizontalSpeed = FMath::Clamp(Distance / 0.8, 120.0, 450.0);
    const float UpSpeed = FMath::Max(1.0f, Makw_TopJumpZ);
    const FVector LaunchVelocity = TowardExit * HorizontalSpeed + FVector::UpVector * UpSpeed;

    // Exit custom movement first so falling physics owns the upright capsule.
    // Keep collision enabled; the actual jump may be blocked by rock or ceiling.
    Makw_Detach();
    CharacterOwner->LaunchCharacter(LaunchVelocity, true, true);
    UE_LOG(LogTemp, Display, TEXT("Makw Ladder: top jump launched toward %s."), *Exit.ToString());
}

bool UMakw_CharacterMovement::Makw_TryExit(bool bTop)
{
    const AMakw_Ladder* Ladder = Makw_ActiveLadder.Get();
    if (!IsValid(Ladder) || !HasValidData())
    {
        return false;
    }
    const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float CapsuleRadius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector Exit = Ladder->Makw_GetExitPoint(bTop, HalfHeight, CapsuleRadius);
    FScopedMovementUpdate ScopedMove(UpdatedComponent, EScopedUpdate::DeferredUpdates);
    const FQuat Facing = Ladder->Makw_GetFacing();
    if (bTop)
    {
        const FVector Location = UpdatedComponent->GetComponentLocation();
        const double TransferZ = FMath::Max(FMath::Max(Location.Z, Exit.Z), Ladder->Makw_GetTopTransferZ(HalfHeight));
        if (!Makw_MoveTo(FVector(Location.X, Location.Y, TransferZ), Facing) ||
            !Makw_MoveTo(FVector(Exit.X, Exit.Y, TransferZ), Facing))
        {
            ScopedMove.RevertMove();
            return false;
        }
    }
    if (!Makw_MoveTo(Exit, Facing))
    {
        ScopedMove.RevertMove();
        return false;
    }
    // Do not dismount into empty air or onto an unwalkable surface.
    FFindFloorResult Floor;
    FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
    if (!Floor.IsWalkableFloor())
    {
        ScopedMove.RevertMove();
        return false;
    }
    Makw_Detach(); // Falling transitions naturally to walking on the floor.
    return true;
}

void UMakw_CharacterMovement::PhysCustom(float DeltaTime, int32 Iterations)
{
    if (!Makw_IsClimbing())
    {
        Super::PhysCustom(DeltaTime, Iterations);
        return;
    }
    if (!HasValidData() || DeltaTime < MIN_TICK_TIME)
    {
        return;
    }
    const AMakw_Ladder* Ladder = Makw_ActiveLadder.Get();
    if (!IsValid(Ladder) || !CharacterOwner->GetCapsuleComponent()->IsQueryCollisionEnabled())
    {
        Makw_Detach();
        return;
    }

    const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float CapsuleRadius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector Bottom = Ladder->Makw_GetClimbPoint(false, HalfHeight, CapsuleRadius);
    const FVector Top = Ladder->Makw_GetClimbPoint(true, HalfHeight, CapsuleRadius);
    const float Axis = FMath::Clamp(static_cast<float>(Acceleration.Z) / FMath::Max(1.0f, GetMaxAcceleration()), -1.0f, 1.0f);
    const FVector OldLocation = UpdatedComponent->GetComponentLocation();
    if (FMath::IsNearlyZero(Axis))
    {
        Velocity = FVector::ZeroVector;
        return;
    }
    const FVector Rail = Top - Bottom;
    const double Length = Rail.Size();
    if (Length <= KINDA_SMALL_NUMBER)
    {
        Makw_Detach();
        return;
    }
    const FVector Direction = Rail / Length;
    const double Along = FVector::DotProduct(OldLocation - Bottom, Direction);
    const double Next = FMath::Clamp(Along + Axis * FMath::Max(1.0f, Makw_ClimbSpeed) * DeltaTime, 0.0, Length);
    const FVector Target = Bottom + Direction * Next;
    FHitResult Hit;
    SafeMoveUpdatedComponent(Target - OldLocation, Ladder->Makw_GetFacing(), true, Hit);
    if (!HasValidData() || !Makw_IsClimbing())
    {
        return;
    }
    const FVector NewLocation = UpdatedComponent->GetComponentLocation();
    Velocity = (NewLocation - OldLocation) / DeltaTime;
    if (!Hit.bBlockingHit && !Hit.bStartPenetrating)
    {
        if (Axis > 0.0f && NewLocation.Equals(Top, 0.5))
        {
            Makw_TryExit(true);
        }
        else if (Axis < 0.0f && NewLocation.Equals(Bottom, 0.5))
        {
            Makw_TryExit(false);
        }
    }
}

void UMakw_CharacterMovement::PhysicsRotation(float DeltaTime)
{
    if (!Makw_IsClimbing())
    {
        Super::PhysicsRotation(DeltaTime);
    }
}

void UMakw_CharacterMovement::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
    if (!Makw_IsClimbing())
    {
        Makw_ActiveLadder.Reset();
    }
    Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
}
