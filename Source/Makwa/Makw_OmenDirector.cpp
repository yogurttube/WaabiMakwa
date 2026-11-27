#include "Makw_OmenDirector.h"
#include "Makw_ReputationSubsystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

AMakw_OmenDirector::AMakw_OmenDirector()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AMakw_OmenDirector::BeginPlay()
{
	Super::BeginPlay();

	if (UGameInstance* Instance = GetGameInstance())
	{
		Reputation = Instance->GetSubsystem<UMakw_ReputationSubsystem>();
	}

	if (UMakw_ReputationSubsystem* System = Reputation.Get())
	{
		System->Makw_OnChoiceRecorded.AddDynamic(this, &AMakw_OmenDirector::Makw_HandleChoice);
	}
}

void AMakw_OmenDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMakw_ReputationSubsystem* System = Reputation.Get())
	{
		System->Makw_OnChoiceRecorded.RemoveDynamic(this, &AMakw_OmenDirector::Makw_HandleChoice);
	}
	Super::EndPlay(EndPlayReason);
}

void AMakw_OmenDirector::Makw_HandleChoice(FName ChoiceID, int32 GreedDelta, int32 GreedScore)
{
	if (!Makw_OmenSound || GreedDelta <= 0 || GreedScore <= 0)
	{
		return;
	}

	const int32 Level = FMath::Clamp(GreedScore, 0, 3);
	const float Volume = 0.25f + 0.25f * Level;
	UGameplayStatics::PlaySound2D(this, Makw_OmenSound, Volume);
}
