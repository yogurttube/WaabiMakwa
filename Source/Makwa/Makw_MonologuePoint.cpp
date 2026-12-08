#include "Makw_MonologuePoint.h"
#include "MakwaCharacter.h"
#include "Components/BoxComponent.h"

AMakw_MonologuePoint::AMakw_MonologuePoint()
{
    PrimaryActorTick.bCanEverTick = false;
    Makw_InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Makw_InteractionBox"));
    SetRootComponent(Makw_InteractionBox);
    Makw_InteractionBox->InitBoxExtent(FVector(100.0f));
    Makw_InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Makw_InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
    Makw_InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Makw_InteractionBox->SetGenerateOverlapEvents(true);
}

void AMakw_MonologuePoint::BeginPlay()
{
    Super::BeginPlay();
    // Linked mode uses the original prop's ray hit, without intercepting other traces.
    Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Visibility,
        IsValid(Makw_ExamineActor.Get()) ? ECR_Ignore : ECR_Block);
    Makw_InteractionBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_MonologuePoint::Makw_OnBeginOverlap);
    Makw_InteractionBox->OnComponentEndOverlap.AddUniqueDynamic(this, &AMakw_MonologuePoint::Makw_OnEndOverlap);
    TArray<AActor*> Actors;
    Makw_InteractionBox->GetOverlappingActors(Actors, AMakwaCharacter::StaticClass());
    for (AActor* Actor : Actors)
    {
        Makw_RegisterCharacter(Cast<AMakwaCharacter>(Actor));
    }
}

void AMakw_MonologuePoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Makw_InteractionBox->OnComponentBeginOverlap.RemoveDynamic(this, &AMakw_MonologuePoint::Makw_OnBeginOverlap);
    Makw_InteractionBox->OnComponentEndOverlap.RemoveDynamic(this, &AMakw_MonologuePoint::Makw_OnEndOverlap);
    for (const TWeakObjectPtr<AMakwaCharacter>& Entry : Makw_NearbyCharacters)
    {
        if (AMakwaCharacter* Character = Entry.Get())
        {
            Character->Makw_SetNearbyInteractable(this, false);
        }
    }
    Makw_NearbyCharacters.Reset();
    Super::EndPlay(EndPlayReason);
}

void AMakw_MonologuePoint::Makw_RegisterCharacter(AMakwaCharacter* Character)
{
    if (!IsValid(Character) || Makw_Thought.IsEmpty() || IsHidden() || !GetActorEnableCollision())
    {
        return;
    }
    Makw_NearbyCharacters.RemoveAll([](const TWeakObjectPtr<AMakwaCharacter>& Entry) { return !Entry.IsValid(); });
    Makw_NearbyCharacters.AddUnique(TWeakObjectPtr<AMakwaCharacter>(Character));
    Character->Makw_SetNearbyInteractable(this, true);
}

void AMakw_MonologuePoint::Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
    bool bFromSweep, const FHitResult& SweepResult)
{
    Makw_RegisterCharacter(Cast<AMakwaCharacter>(OtherActor));
}

void AMakw_MonologuePoint::Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor);
    if (IsValid(Character) && !Makw_InteractionBox->IsOverlappingActor(Character))
    {
        Character->Makw_SetNearbyInteractable(this, false);
        Makw_NearbyCharacters.Remove(TWeakObjectPtr<AMakwaCharacter>(Character));
    }
}

bool AMakw_MonologuePoint::Makw_CanExamineTarget(const AActor* Target, const AMakwaCharacter* Interactor) const
{
    return IsValid(Target) && IsValid(Interactor) && Target == Makw_ExamineActor.Get() &&
        !Makw_Thought.IsEmpty() && !IsHidden() && GetActorEnableCollision() &&
        Makw_InteractionBox->IsOverlappingActor(Interactor);
}

void AMakw_MonologuePoint::Makw_InteractNative(AMakwaCharacter* Interactor)
{
    if (!IsValid(Interactor) || IsHidden() || !GetActorEnableCollision() ||
        !Makw_InteractionBox->IsOverlappingActor(Interactor))
    {
        return;
    }
    if (bMakw_RecordBearJournal) { Interactor->Makw_RecordBearJournal(); }
    if (Makw_JournalBeamStage > 0) { Interactor->Makw_RecordBeamJournal(Makw_JournalBeamStage); }
    Interactor->Makw_ShowMonologue(Makw_Thought, Makw_Duration);
    Interactor->Makw_RecordReflection(Makw_DiscoveryID.IsNone() ? GetFName() : Makw_DiscoveryID, Makw_BonfireThought);
}
