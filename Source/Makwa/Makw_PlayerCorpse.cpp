#include "Makw_PlayerCorpse.h"
#include "MakwaCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

AMakw_PlayerCorpse::AMakw_PlayerCorpse()
{
    PrimaryActorTick.bCanEverTick = false;
    BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
    SetRootComponent(BodyRoot);
    BodyMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("BodyMesh"));
    BodyMesh->SetupAttachment(BodyRoot);
    BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BodyMesh->SetGenerateOverlapEvents(false);
    BodyMesh->SetCanEverAffectNavigation(false);
    SetActorEnableCollision(false);
}

bool AMakw_PlayerCorpse::Makw_CopyBody(AMakwaCharacter* Character)
{
    if (!IsValid(Character)) { return false; }
    USkeletalMeshComponent* Source = Character->GetMesh();
    if (!IsValid(Source) || !IsValid(Source->GetSkeletalMeshAsset())) { return false; }
    BodyMesh->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset(), true);
    for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
    {
        BodyMesh->SetMaterial(Index, Source->GetMaterial(Index));
    }
    BodyMesh->SetRelativeTransform(Source->GetComponentTransform().GetRelativeTransform(Character->GetActorTransform()));
    BodyMesh->CopyPoseFromSkeletalComponent(Source);
    // Temporary fallen pose, not a ragdoll. Keep retrieval anchor close to the floor.
    const FVector Location = Character->GetActorLocation() - FVector(0, 0,
        Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 35.0f);
    SetActorLocationAndRotation(Location, FRotator(90.0f, Character->GetActorRotation().Yaw, 0.0f));
    return true;
}
