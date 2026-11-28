#include "Makw_OmenDirector.h"
#include "Makw_ReputationSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

AMakw_OmenDirector::AMakw_OmenDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Makw_OmenRoot")));
}

int32 AMakw_OmenDirector::Makw_GetOmenTier(int32 GreedScore, int32 SubtleThreshold, int32 SevereThreshold)
{
	const int32 Low = FMath::Max(1, SubtleThreshold);
	const int32 High = FMath::Max(Low, SevereThreshold);
	if (GreedScore < Low)
	{
		return 0;
	}
	return GreedScore >= High ? 2 : 1;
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

		DefaultAttenuation = NewObject<USoundAttenuation>(this);
		DefaultAttenuation->Attenuation.bAttenuate = true;
		DefaultAttenuation->Attenuation.bSpatialize = true;
		DefaultAttenuation->Attenuation.AttenuationShapeExtents = FVector(200.0f, 0.0f, 0.0f);
		DefaultAttenuation->Attenuation.FalloffDistance = 2500.0f;

		// Also observe restored and reset reputation, which do not broadcast choices.
		GetWorldTimerManager().SetTimer(OmenTimer, this,
			&AMakw_OmenDirector::Makw_UpdateOmens, 1.0f, true);
		Makw_UpdateOmens();
	}
}

void AMakw_OmenDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(OmenTimer);
	}
	if (UMakw_ReputationSubsystem* System = Reputation.Get())
	{
		System->Makw_OnChoiceRecorded.RemoveDynamic(this, &AMakw_OmenDirector::Makw_HandleChoice);
	}
	Makw_StopOmen();
	Super::EndPlay(EndPlayReason);
}

void AMakw_OmenDirector::Makw_HandleChoice(FName ChoiceID, int32 GreedDelta, int32 GreedScore)
{
	Makw_UpdateOmens();
}

void AMakw_OmenDirector::Makw_UpdateOmens()
{
	const UMakw_ReputationSubsystem* System = Reputation.Get();
	const UWorld* World = GetWorld();
	const int32 Tier = World && System && IsValid(UGameplayStatics::GetPlayerPawn(this, 0))
		? Makw_GetOmenTier(System->Makw_GetGreedScore(), Makw_SubtleGreedThreshold, Makw_GreedThreshold)
		: 0;
	if (Tier == 0)
	{
		Makw_StopOmen();
		CurrentTier = 0;
		bPreferSevere = false;
		NextOmenTime = 0.0;
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Tier != CurrentTier)
	{
		// A tier change must not leave an ineligible sound playing.
		Makw_StopOmen();
		CurrentTier = Tier;
		bPreferSevere = Tier == 2;
		NextOmenTime = Now;
	}

	if (ActiveOmen)
	{
		if (IsValid(ActiveOmen.Get()) && ActiveOmen->IsPlaying())
		{
			return;
		}

		Makw_StopOmen();
		Makw_ScheduleNext(Now);
		return;
	}

	if (Now >= NextOmenTime)
	{
		if (Makw_PlayOmen(Tier, bPreferSevere))
		{
			bPreferSevere = false;
		}
		else
		{
			Makw_ScheduleNext(Now);
		}
	}
}

bool AMakw_OmenDirector::Makw_PlayOmen(int32 Tier, bool bSevereFirst)
{
	TArray<USoundBase*> Severe;
	for (const TObjectPtr<USoundBase>& Sound : Makw_OmenSounds)
	{
		if (IsValid(Sound.Get()))
		{
			Severe.AddUnique(Sound.Get());
		}
	}

	if (Severe.IsEmpty() && IsValid(Makw_OmenSound.Get()))
	{
		Severe.Add(Makw_OmenSound.Get());
	}

	TArray<USoundBase*> Candidates;
	if (Tier == 2)
	{
		Candidates = Severe;
	}

	if (Tier == 1 || (Tier == 2 && (!bSevereFirst || Candidates.IsEmpty())))
	{
		for (const TObjectPtr<USoundBase>& Sound : Makw_SubtleOmenSounds)
		{
			// Severe assignments take precedence if a sound is in both pools.
			if (IsValid(Sound.Get()) && !Severe.Contains(Sound.Get()) &&
				Sound.Get() != Makw_OmenSound.Get())
			{
				Candidates.AddUnique(Sound.Get());
			}
		}
	}

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Candidates.IsEmpty() || !IsValid(Camera))
	{
		return false;
	}

	if (Candidates.Num() > 1)
	{
		Candidates.Remove(LastOmen.Get());
	}

	USoundBase* Sound = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Distance = FMath::FRandRange(400.0f, 900.0f);
	const FVector Offset(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance,
		FMath::FRandRange(100.0f, 350.0f));
	const FVector Location = Camera->GetCameraLocation() + Offset;
	USoundAttenuation* Attenuation = Makw_OmenAttenuation
		? Makw_OmenAttenuation.Get() : DefaultAttenuation.Get();

	ActiveOmen = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Location,
		FRotator::ZeroRotator, FMath::Clamp(Makw_OmenVolume, 0.0f, 1.0f),
		1.0f, 0.0f, Attenuation, nullptr, false);
	if (IsValid(ActiveOmen.Get()))
	{
		LastOmen = Sound;
		return true;
	}

	ActiveOmen = nullptr;
	return false;
}

void AMakw_OmenDirector::Makw_StopOmen()
{
	if (IsValid(ActiveOmen.Get()))
	{
		ActiveOmen->Stop();
		ActiveOmen->DestroyComponent();
	}
	ActiveOmen = nullptr;
}

void AMakw_OmenDirector::Makw_ScheduleNext(double Now)
{
	const float Min = FMath::Max(1.0f, Makw_MinOmenInterval);
	const float Max = FMath::Max(Min, Makw_MaxOmenInterval);
	NextOmenTime = Now + FMath::FRandRange(Min, Max);
}
