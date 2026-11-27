#include "Makw_ResourcePickup.h"
#include "MakwaCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "MakwResourcePickup"

AMakw_ResourcePickup::AMakw_ResourcePickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Makw_Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Makw_Mesh"));
	SetRootComponent(Makw_Mesh);
	Makw_Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Makw_InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Makw_InteractionBox"));
	Makw_InteractionBox->SetupAttachment(Makw_Mesh);
	Makw_InteractionBox->InitBoxExtent(FVector(100.0f));
	Makw_InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Makw_InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	Makw_InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Makw_InteractionBox->SetGenerateOverlapEvents(true);
}

void AMakw_ResourcePickup::BeginPlay()
{
	Super::BeginPlay();

	Makw_InteractionBox->OnComponentBeginOverlap.AddUniqueDynamic(this, &AMakw_ResourcePickup::Makw_OnBeginOverlap);
	Makw_InteractionBox->OnComponentEndOverlap.AddUniqueDynamic(this, &AMakw_ResourcePickup::Makw_OnEndOverlap);

	if (UGameInstance* Instance = GetGameInstance())
	{
		Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>();
	}

	if (UMakw_SurvivalSubsystem* System = Survival.Get())
	{
		System->Makw_OnPickupStateChanged.AddDynamic(this, &AMakw_ResourcePickup::Makw_RefreshPickup);
		Makw_RefreshPickup();
	}

	if (!IsHidden() && GetActorEnableCollision())
	{
		Makw_UpdateNearbyCharacters(true);
	}
}

void AMakw_ResourcePickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Makw_UpdateNearbyCharacters(false);
	Makw_InteractionBox->OnComponentBeginOverlap.RemoveDynamic(this, &AMakw_ResourcePickup::Makw_OnBeginOverlap);
	Makw_InteractionBox->OnComponentEndOverlap.RemoveDynamic(this, &AMakw_ResourcePickup::Makw_OnEndOverlap);
	if (UMakw_SurvivalSubsystem* System = Survival.Get())
	{
		System->Makw_OnPickupStateChanged.RemoveDynamic(this, &AMakw_ResourcePickup::Makw_RefreshPickup);
	}
	Super::EndPlay(EndPlayReason);
}

void AMakw_ResourcePickup::Makw_InteractNative(AMakwaCharacter* Interactor)
{
	if (!IsValid(Interactor))
	{
		return;
	}

	FText Message;
	Makw_Collect(Interactor, Message);
	Interactor->Makw_ForwardHUDMessage(Message, 2.0f);
}

bool AMakw_ResourcePickup::Makw_Collect(AActor* Interactor, FText& Message)
{
	if (!IsValid(Interactor) || !Makw_InteractionBox->IsOverlappingActor(Interactor))
	{
		Message = LOCTEXT("TooFar", "Move closer.");
		return false;
	}

	if (UMakw_SurvivalSubsystem* System = Survival.Get())
	{
		return System->Makw_TryPickUp(Makw_PortionID, Makw_Resource, Message);
	}

	Message = LOCTEXT("Unavailable", "Resource unavailable.");
	return false;
}

void AMakw_ResourcePickup::Makw_RefreshPickup()
{
	if (const UMakw_SurvivalSubsystem* System = Survival.Get())
	{
		const bool bCollected = System->Makw_WasCollected(Makw_PortionID);
		if (IsHidden() != bCollected)
		{
			SetActorHiddenInGame(bCollected);
		}
		if (GetActorEnableCollision() == bCollected)
		{
			if (bCollected)
			{
				Makw_UpdateNearbyCharacters(false);
			}
			SetActorEnableCollision(!bCollected);
			if (!bCollected)
			{
				Makw_UpdateNearbyCharacters(true);
			}
		}
	}
}

void AMakw_ResourcePickup::Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor);
	if (IsValid(Character) && OtherComp == Character->GetCapsuleComponent() &&
		!IsHidden() && GetActorEnableCollision())
	{
		Character->Makw_SetNearbyInteractable(this, true);
	}
}

void AMakw_ResourcePickup::Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	AMakwaCharacter* Character = Cast<AMakwaCharacter>(OtherActor);
	if (IsValid(Character) && OtherComp == Character->GetCapsuleComponent())
	{
		Character->Makw_SetNearbyInteractable(this, false);
	}
}

void AMakw_ResourcePickup::Makw_UpdateNearbyCharacters(bool bNearby)
{
	TArray<AActor*> Actors;
	Makw_InteractionBox->GetOverlappingActors(Actors, AMakwaCharacter::StaticClass());
	for (AActor* Actor : Actors)
	{
		AMakwaCharacter* Character = Cast<AMakwaCharacter>(Actor);
		if (IsValid(Character) && (!bNearby || Makw_InteractionBox->IsOverlappingComponent(Character->GetCapsuleComponent())))
		{
			Character->Makw_SetNearbyInteractable(this, bNearby);
		}
	}
}

#undef LOCTEXT_NAMESPACE
