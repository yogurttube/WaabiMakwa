#include "Makw_WeaponPickup.h"
#include "MakwaCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName Makw_EquippedWeaponTag(TEXT("Makw_EquippedWeapon"));
}

AMakw_WeaponPickup::AMakw_WeaponPickup()
{
    static ConstructorHelpers::FObjectFinder<USoundBase> SpearSound(TEXT("/Game/SFX/Gameplay/SW_Makw_SpearPickup"));
    Makw_PickupSound = SpearSound.Object;

    PrimaryActorTick.bCanEverTick = false;
    Makw_Root = CreateDefaultSubobject<USceneComponent>(TEXT("Makw_Root"));
    SetRootComponent(Makw_Root);

    Makw_Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Makw_Mesh"));
    Makw_Mesh->SetupAttachment(Makw_Root);
    Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Makw_Mesh->SetGenerateOverlapEvents(false);

    Makw_InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Makw_InteractionBox"));
    Makw_InteractionBox->SetupAttachment(Makw_Root);
    Makw_InteractionBox->InitBoxExtent(FVector(100.0f));
    Makw_InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Makw_InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
    Makw_InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Makw_InteractionBox->SetGenerateOverlapEvents(true);
}

void AMakw_WeaponPickup::BeginPlay()
{
    Super::BeginPlay();
    Makw_InteractionBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_WeaponPickup::Makw_OnBeginOverlap);
    Makw_InteractionBox->OnComponentEndOverlap.AddUniqueDynamic(this, &AMakw_WeaponPickup::Makw_OnEndOverlap);
    if (GetActorEnableCollision() && !IsHidden())
    {
        Makw_UpdateNearbyCharacters(true);
    }
}

void AMakw_WeaponPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Makw_UpdateNearbyCharacters(false);
    Makw_InteractionBox->OnComponentBeginOverlap.RemoveDynamic(this, &AMakw_WeaponPickup::Makw_OnBeginOverlap);
    Makw_InteractionBox->OnComponentEndOverlap.RemoveDynamic(this, &AMakw_WeaponPickup::Makw_OnEndOverlap);
    Super::EndPlay(EndPlayReason);
}

void AMakw_WeaponPickup::Makw_InteractNative(AMakwaCharacter* Interactor)
{
    if (bMakw_Collected || !IsValid(Interactor) || !Interactor->IsLocallyControlled() ||
        IsHidden() || !GetActorEnableCollision() || !Makw_InteractionBox->IsOverlappingActor(Interactor))
    {
        return;
    }
    const APlayerController* PC = Cast<APlayerController>(Interactor->GetController());
    if (!IsValid(PC) || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored())
    {
        return;
    }

    USkeletalMeshComponent* HandMesh = Interactor->GetMesh();
    UStaticMesh* WeaponMesh = Makw_Mesh->GetStaticMesh();
    if (!IsValid(HandMesh) || !IsValid(WeaponMesh) || Makw_HandSocket.IsNone() ||
        !HandMesh->DoesSocketExist(Makw_HandSocket))
    {
        UE_LOG(LogTemp, Warning, TEXT("Makw weapon pickup %s needs a mesh and valid character socket '%s'."),
            *GetName(), *Makw_HandSocket.ToString());
        return;
    }

    // A second pickup must not create another weapon on the same hand.
    TArray<UStaticMeshComponent*> ExistingMeshes;
    Interactor->GetComponents<UStaticMeshComponent>(ExistingMeshes);
    for (const UStaticMeshComponent* Component : ExistingMeshes)
    {
        if (IsValid(Component) && Component->ComponentHasTag(Makw_EquippedWeaponTag))
        {
            return;
        }
    }

    UStaticMeshComponent* Equipped = NewObject<UStaticMeshComponent>(Interactor);
    if (!IsValid(Equipped))
    {
        return;
    }
    Equipped->SetMobility(EComponentMobility::Movable);
    Equipped->SetStaticMesh(WeaponMesh);
    for (int32 Index = 0; Index < Makw_Mesh->GetNumMaterials(); ++Index)
    {
        Equipped->SetMaterial(Index, Makw_Mesh->GetMaterial(Index));
    }
    Equipped->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Equipped->SetGenerateOverlapEvents(false);
    Equipped->SetCanEverAffectNavigation(false);
    Equipped->ComponentTags.AddUnique(Makw_EquippedWeaponTag);
    Interactor->AddInstanceComponent(Equipped);
    Equipped->RegisterComponent();
    if (!Equipped->IsRegistered() || !Equipped->AttachToComponent(HandMesh,
        FAttachmentTransformRules::SnapToTargetNotIncludingScale, Makw_HandSocket))
    {
        Interactor->RemoveInstanceComponent(Equipped);
        Equipped->DestroyComponent();
        UE_LOG(LogTemp, Warning, TEXT("Makw weapon pickup %s failed to attach."), *GetName());
        return;
    }
    Equipped->SetRelativeTransform(Makw_EquippedTransform);

    // Retire the world pickup only after the equipped component exists and is attached.
    bMakw_Collected = true;
    Interactor->Makw_RecordSpearDiscovery();
    UGameplayStatics::PlaySound2D(this, Makw_PickupSound);
    Makw_UpdateNearbyCharacters(false);
    Interactor->Makw_SetNearbyInteractable(this, false);
    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
}

void AMakw_WeaponPickup::Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
    bool bFromSweep, const FHitResult& SweepResult)
{
    if (AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor))
    {
        if (!bMakw_Collected && !IsHidden() && GetActorEnableCollision())
        {
            Character->Makw_SetNearbyInteractable(this, true);
        }
    }
}

void AMakw_WeaponPickup::Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    if (AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor))
    {
        if (!Makw_InteractionBox->IsOverlappingActor(Character))
        {
            Character->Makw_SetNearbyInteractable(this, false);
        }
    }
}

void AMakw_WeaponPickup::Makw_UpdateNearbyCharacters(bool bNearby)
{
    TArray<AActor*> Actors;
    Makw_InteractionBox->GetOverlappingActors(Actors, AMakwaCharacter::StaticClass());
    for (AActor* Actor : Actors)
    {
        if (AMakwaCharacter* Character = Cast<AMakwaCharacter>(Actor))
        {
            Character->Makw_SetNearbyInteractable(this, bNearby);
        }
    }
}
