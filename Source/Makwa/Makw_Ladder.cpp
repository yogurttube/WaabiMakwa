#include "Makw_Ladder.h"
#include "MakwaCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Math/RotationMatrix.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectGlobals.h"

AMakw_Ladder::AMakw_Ladder()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Makw_Root")));

    Makw_Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Makw_Mesh"));
    Makw_Mesh->SetupAttachment(GetRootComponent());
    // The mesh is visual; the dedicated solid box supplies reliable capsule collision.
    Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LadderAsset(
        TEXT("/Game/Fab/Megascans/3D/Wooden_Ladder_xb4ifcldw/Low/xb4ifcldw_tier_3/StaticMeshes/xb4ifcldw_tier_3.xb4ifcldw_tier_3"));
    if (LadderAsset.Succeeded())
    {
        Makw_Mesh->SetStaticMesh(LadderAsset.Object.Get());
    }

    Makw_SolidCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("Makw_SolidCollision"));
    Makw_SolidCollision->SetupAttachment(GetRootComponent());
    Makw_SolidCollision->InitBoxExtent(FVector(10.0, 35.0, 150.0));
    Makw_SolidCollision->SetRelativeLocation(FVector(0.0, 0.0, 150.0));
    Makw_SolidCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Makw_SolidCollision->SetCollisionObjectType(ECC_WorldStatic);
    Makw_SolidCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    Makw_SolidCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Makw_SolidCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Makw_SolidCollision->SetGenerateOverlapEvents(false);

    Makw_InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Makw_InteractionBox"));
    Makw_InteractionBox->SetupAttachment(GetRootComponent());
    Makw_InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Makw_InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
    Makw_InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Makw_InteractionBox->SetGenerateOverlapEvents(true);
}

void AMakw_Ladder::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    const float Height = FMath::Max(100.0f, Makw_Height);
    // Repair existing Blueprint instances that have a serialized empty mesh.
    if (!Makw_Mesh->GetStaticMesh())
    {
        const AMakw_Ladder* Defaults = GetDefault<AMakw_Ladder>();
        if (Defaults && Defaults->Makw_Mesh)
        {
            Makw_Mesh->SetStaticMesh(Defaults->Makw_Mesh->GetStaticMesh());
        }
    }
    Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (bMakw_AutoFitMesh)
    {
        if (const UStaticMesh* Mesh = Makw_Mesh->GetStaticMesh())
        {
            const FBox Bounds = Mesh->GetBoundingBox();
            const FVector Size = Bounds.GetSize();
            if (Bounds.IsValid && Size.GetMax() > KINDA_SMALL_NUMBER)
            {
                // The wooden ladder's long axis becomes local Z; its thin axis becomes local X.
                const FVector Axes[] = { FVector::ForwardVector, FVector::RightVector, FVector::UpVector };
                int32 LongAxis = 2;
                for (int32 Index = 0; Index < 3; ++Index)
                {
                    if (Size[Index] > Size[LongAxis])
                    {
                        LongAxis = Index;
                    }
                }
                int32 ThinAxis = LongAxis == 0 ? 1 : 0;
                for (int32 Index = 0; Index < 3; ++Index)
                {
                    if (Index != LongAxis && Size[Index] < Size[ThinAxis])
                    {
                        ThinAxis = Index;
                    }
                }
                const FQuat Rotation = FRotationMatrix::MakeFromXZ(Axes[ThinAxis], Axes[LongAxis]).ToQuat().Inverse();
                const double UniformScale = Height / Size[LongAxis];
                const FVector Offset = FVector(0.0, 0.0, Height * 0.5) - Rotation.RotateVector(Bounds.GetCenter() * UniformScale);
                Makw_Mesh->SetRelativeTransform(FTransform(Rotation, Offset, FVector(UniformScale)));
            }
        }
    }
    Makw_UpdateSolidCollision();
    Makw_UpdateInteractionVolume();
}

void AMakw_Ladder::BeginPlay()
{
    Super::BeginPlay();
    // Reassert collision in case an older Blueprint serialized different defaults.
    Makw_UpdateSolidCollision();
    Makw_InteractionBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_Ladder::Makw_OnBeginOverlap);
    Makw_InteractionBox->OnComponentEndOverlap.AddUniqueDynamic(this, &AMakw_Ladder::Makw_OnEndOverlap);
    Makw_UpdateInteractionVolume();

    // Register characters already inside the trigger when play starts.
    TArray<AActor*> Actors;
    Makw_InteractionBox->GetOverlappingActors(Actors, AMakwaCharacter::StaticClass());
    for (AActor* Actor : Actors)
    {
        if (AMakwaCharacter* Character = Cast<AMakwaCharacter>(Actor))
        {
            Makw_PromptCharacters.AddUnique(TWeakObjectPtr<AMakwaCharacter>(Character));
            Character->Makw_SetNearbyInteractable(this, true);
        }
    }
}

void AMakw_Ladder::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Makw_InteractionBox->OnComponentBeginOverlap.RemoveDynamic(this, &AMakw_Ladder::Makw_OnBeginOverlap);
    Makw_InteractionBox->OnComponentEndOverlap.RemoveDynamic(this, &AMakw_Ladder::Makw_OnEndOverlap);
    for (const TWeakObjectPtr<AMakwaCharacter>& Entry : Makw_PromptCharacters)
    {
        if (AMakwaCharacter* Character = Entry.Get())
        {
            Character->Makw_SetNearbyInteractable(this, false);
        }
    }
    Makw_PromptCharacters.Reset();
    Super::EndPlay(EndPlayReason);
}

void AMakw_Ladder::Makw_UpdateInteractionVolume()
{
    const FVector Scale = GetActorScale3D().GetAbs();
    const double Range = FMath::Max(1.0, static_cast<double>(Makw_MountRange));
    const double Offset = FMath::Max(FMath::Max(static_cast<double>(Makw_ClimbOffset),
        static_cast<double>(Makw_BottomExitOffset)), FMath::Max(static_cast<double>(Makw_TopExitOffset), Makw_GetMinimumClearance(42.0f)));
    const double Height = FMath::Max(100.0, static_cast<double>(Makw_Height));
    // Trigger is broad enough for both ends; actual prompt eligibility is distance-checked.
    Makw_InteractionBox->SetRelativeLocation(FVector(0.0, 0.0, Height * 0.5));
    Makw_InteractionBox->SetBoxExtent(FVector((Offset + Range + 110.0) / FMath::Max(0.01, Scale.X),
        (Range + 110.0) / FMath::Max(0.01, Scale.Y), Height * 0.5 + (Range + Offset + 110.0) / FMath::Max(0.01, Scale.Z)));
    Makw_InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
    Makw_InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    // Only the solid ladder blocks camera/interaction traces.
    Makw_InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Makw_InteractionBox->SetGenerateOverlapEvents(true);
    Makw_InteractionBox->UpdateOverlaps();
}

void AMakw_Ladder::Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor))
    {
        Makw_PromptCharacters.RemoveAll([](const TWeakObjectPtr<AMakwaCharacter>& Entry) { return !Entry.IsValid(); });
        Makw_PromptCharacters.AddUnique(TWeakObjectPtr<AMakwaCharacter>(Character));
        Character->Makw_SetNearbyInteractable(this, true);
        UE_LOG(LogTemp, Display, TEXT("Makw Ladder: registered prompt for %s on %s."), *GetNameSafe(Character), *GetName());
    }
}

void AMakw_Ladder::Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor);
    if (IsValid(Character) && !Makw_InteractionBox->IsOverlappingActor(Character))
    {
        Character->Makw_SetNearbyInteractable(this, false);
        Makw_PromptCharacters.Remove(TWeakObjectPtr<AMakwaCharacter>(Character));
    }
}

bool AMakw_Ladder::Makw_CanShowPrompt(const AMakwaCharacter* Character) const
{
    if (!IsValid(Character) || IsHidden() || !GetActorEnableCollision() || Character->Makw_IsClimbing() ||
        !Character->GetCharacterMovement() || !Character->GetCharacterMovement()->IsMovingOnGround() ||
        !Makw_HasValidClimbTransform())
    {
        return false;
    }
    const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    if (!IsValid(Capsule))
    {
        return false;
    }
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FVector Location = Character->GetActorLocation();
    const FVector Bottom = Makw_GetClimbPoint(false, HalfHeight, Radius);
    const FVector Top = Makw_GetClimbPoint(true, HalfHeight, Radius);
    const bool bTop = FMath::Abs(Location.Z - Top.Z) < FMath::Abs(Location.Z - Bottom.Z);
    const FVector Entry = bTop ? Top : Bottom;
    const FVector Exit = Makw_GetExitPoint(bTop, HalfHeight, Radius);
    const double Range = FMath::Max(1.0, static_cast<double>(Makw_MountRange));
    return FMath::Min(FVector::DistSquared(Location, Entry), FVector::DistSquared(Location, Exit)) <= FMath::Square(Range);
}

void AMakw_Ladder::Makw_UpdateSolidCollision()
{
    const double HalfHeight = FMath::Max(100.0f, Makw_Height) * 0.5;
    double HalfDepth = 10.0;
    double HalfWidth = 35.0;
    if (const UStaticMesh* Mesh = Makw_Mesh->GetStaticMesh())
    {
        const FBoxSphereBounds Bounds = Mesh->GetBounds().TransformBy(Makw_Mesh->GetRelativeTransform());
        HalfDepth = FMath::Max(5.0, FMath::Abs(Bounds.Origin.X) + Bounds.BoxExtent.X);
        HalfWidth = FMath::Max(5.0, FMath::Abs(Bounds.Origin.Y) + Bounds.BoxExtent.Y);
    }
    Makw_SolidCollision->SetRelativeTransform(FTransform(FQuat::Identity, FVector(0.0, 0.0, HalfHeight)));
    Makw_SolidCollision->SetBoxExtent(FVector(HalfDepth, HalfWidth, HalfHeight));
    Makw_SolidCollision->SetCollisionObjectType(ECC_WorldStatic);
    Makw_SolidCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    Makw_SolidCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Makw_SolidCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Makw_SolidCollision->SetGenerateOverlapEvents(false);
    Makw_SolidCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool AMakw_Ladder::Makw_HasValidClimbTransform() const
{
    // Static ladders may lean or roll, but their local Z must still point uphill.
    return !GetActorTransform().ContainsNaN() && GetActorScale3D().GetMin() > KINDA_SMALL_NUMBER &&
        GetActorUpVector().Z > 0.1 && GetActorForwardVector().SizeSquared2D() > 0.01;
}

double AMakw_Ladder::Makw_GetMinimumClearance(float CapsuleRadius, float HalfHeight, bool bBack) const
{
    // Support distance of an upright capsule against the tilted ladder's face.
    const FVector Normal = GetActorForwardVector() * (bBack ? -1.0 : 1.0);
    const double HorizontalProjection = FMath::Max(0.1, Normal.Size2D());
    const double Radius = FMath::Max(0.0, static_cast<double>(CapsuleRadius));
    const double Segment = FMath::Max(0.0, static_cast<double>(HalfHeight) - Radius);
    const double Support = Radius + Segment * FMath::Abs(Normal.Z);
    const double VerticalOffset = (HalfHeight + 6.0) * Normal.Z;
    return FMath::Max(0.0, (Makw_SolidCollision->GetScaledBoxExtent().X + Support + 4.0 - VerticalOffset) / HorizontalProjection);
}

FVector AMakw_Ladder::Makw_GetClimbPoint(bool bTop, float HalfHeight, float CapsuleRadius) const
{
    const FVector Rail = GetActorTransform().TransformPosition(FVector(0.0, 0.0,
        bTop ? FMath::Max(100.0f, Makw_Height) : 0.0f));
    const double Offset = FMath::Max(static_cast<double>(Makw_ClimbOffset), Makw_GetMinimumClearance(CapsuleRadius, HalfHeight));
    return Rail + GetActorForwardVector().GetSafeNormal2D() * Offset + FVector::UpVector * (HalfHeight + 6.0);
}

FVector AMakw_Ladder::Makw_GetExitPoint(bool bTop, float HalfHeight, float CapsuleRadius) const
{
    const FVector Rail = GetActorTransform().TransformPosition(FVector(0.0, 0.0,
        bTop ? FMath::Max(100.0f, Makw_Height) : 0.0f));
    const double Clearance = Makw_GetMinimumClearance(CapsuleRadius, HalfHeight, bTop);
    const double Offset = bTop
        ? -FMath::Max(static_cast<double>(Makw_TopExitOffset), Clearance)
        : FMath::Max(static_cast<double>(Makw_BottomExitOffset), Clearance);
    return Rail + GetActorForwardVector().GetSafeNormal2D() * Offset + FVector::UpVector * (HalfHeight + 6.0);
}

double AMakw_Ladder::Makw_GetTopTransferZ(float HalfHeight) const
{
    // Cross above the entire tilted solid box with the capsule still upright.
    const FVector Extent = Makw_SolidCollision->GetScaledBoxExtent();
    const double BoxTop = Makw_SolidCollision->GetComponentLocation().Z +
        FMath::Abs(Makw_SolidCollision->GetForwardVector().Z) * Extent.X +
        FMath::Abs(Makw_SolidCollision->GetRightVector().Z) * Extent.Y +
        FMath::Abs(Makw_SolidCollision->GetUpVector().Z) * Extent.Z;
    return BoxTop + HalfHeight + 6.0;
}

FQuat AMakw_Ladder::Makw_GetFacing() const
{
    return (-GetActorForwardVector().GetSafeNormal2D()).Rotation().Quaternion();
}

void AMakw_Ladder::Makw_InteractNative(AMakwaCharacter* Interactor)
{
    if (IsValid(Interactor))
    {
        Interactor->Makw_TryMountLadder(this);
    }
}
