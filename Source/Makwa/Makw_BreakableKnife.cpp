#include "Makw_BreakableKnife.h"
#include "Makw_ReputationSubsystem.h"
#include "MakwaCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMakw_BreakableKnife::AMakw_BreakableKnife()
{
	Makw_DiscoveryID = TEXT("Cave.SkeletonKnife");
	Makw_Thought = NSLOCTEXT("MakwKnife", "Break", "It snapped in my hand.");
	static ConstructorHelpers::FObjectFinder<UParticleSystem> Dust(
		TEXT("/Game/VFX/P_Makw_ImpactDust"));
	BreakEffect = Dust.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DustMaterial(TEXT("/Game/VFX/M_Makw_KnifeDust"));
	BreakDustMaterial = DustMaterial.Object;
}

void AMakw_BreakableKnife::BeginPlay()
{
	Super::BeginPlay();
	const UGameInstance* Instance = GetGameInstance();
	const UMakw_ReputationSubsystem* Reputation = Instance ? Instance->GetSubsystem<UMakw_ReputationSubsystem>() : nullptr;
	if (!IsValid(Makw_ExamineActor.Get()) || (Reputation && Reputation->Makw_HasResolvedChoice(Makw_DiscoveryID)))
	{
		HideKnife();
		return;
	}
	Makw_InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AMakw_BreakableKnife::Makw_InteractNative(AMakwaCharacter* Interactor)
{
	if (!IsValid(Interactor) || !Interactor->IsLocallyControlled() || !Interactor->Makw_IsAlive() ||
		!IsValid(Makw_ExamineActor.Get()) || IsHidden() || !Makw_InteractionBox->IsOverlappingActor(Interactor))
	{
		return;
	}
	const UGameInstance* Instance = GetGameInstance();
	UMakw_ReputationSubsystem* Reputation = Instance ? Instance->GetSubsystem<UMakw_ReputationSubsystem>() : nullptr;
	if (!Reputation || !Reputation->Makw_RecordChoice(Makw_DiscoveryID, 1))
	{
		return;
	}
	const FVector KnifeLocation = Makw_ExamineActor->GetActorLocation();
	HideKnife();
	Interactor->Makw_SetNearbyInteractable(this, false);
	Interactor->Makw_ForwardHUDMessage(Makw_Thought, 2.5f);
	Interactor->Makw_RecordReflection(Makw_DiscoveryID,
		NSLOCTEXT("MakwKnife", "BonfireReflection", "Disrespecting the dead comes with consequences."));
	if (BreakEffect)
	{
		ActiveBreakEffect = UGameplayStatics::SpawnEmitterAtLocation(this, BreakEffect, KnifeLocation,
			FRotator::ZeroRotator, FVector(0.8f));
		if (UParticleSystemComponent* Effect = ActiveBreakEffect.Get())
		{
			if (BreakDustMaterial)
			{
				Effect->SetMaterial(0, BreakDustMaterial);
			}
			FTimerHandle EffectTimer;
			GetWorldTimerManager().SetTimer(EffectTimer, FTimerDelegate::CreateWeakLambda(Effect, [Effect]
			{
				Effect->DestroyComponent();
			}), 2.0f, false);
		}
	}
}

void AMakw_BreakableKnife::HideKnife()
{
	if (IsValid(Makw_ExamineActor.Get()))
	{
		Makw_ExamineActor->SetActorHiddenInGame(true);
		Makw_ExamineActor->SetActorEnableCollision(false);
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}
