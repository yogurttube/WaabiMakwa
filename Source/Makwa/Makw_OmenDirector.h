#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Makw_OmenDirector.generated.h"

class UAudioComponent;
class UMakw_ReputationSubsystem;
class USoundAttenuation;
class USoundBase;

UCLASS()
class MAKWA_API AMakw_OmenDirector : public AActor
{
	GENERATED_BODY()

public:
	AMakw_OmenDirector();

	static constexpr int32 DefaultSubtleGreedThreshold = 1;
	static int32 Makw_GetOmenTier(int32 GreedScore, int32 SubtleThreshold, int32 SevereThreshold);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="1"))
	int32 Makw_SubtleGreedThreshold = DefaultSubtleGreedThreshold;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="1", DisplayName="Makw Severe Greed Threshold"))
	int32 Makw_GreedThreshold = 3;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TArray<TObjectPtr<USoundBase>> Makw_SubtleOmenSounds;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(DisplayName="Makw Severe Omen Sounds"))
	TArray<TObjectPtr<USoundBase>> Makw_OmenSounds;

	// Legacy sound is severe-only.
	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<USoundBase> Makw_OmenSound;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="0.0", ClampMax="1.0"))
	float Makw_OmenVolume = 0.65f;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="1.0"))
	float Makw_MinOmenInterval = 35.0f;

	UPROPERTY(EditAnywhere, Category="Makw|Omen", meta=(ClampMin="1.0"))
	float Makw_MaxOmenInterval = 75.0f;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<USoundAttenuation> Makw_OmenAttenuation;

private:
	TWeakObjectPtr<UMakw_ReputationSubsystem> Reputation;
	TWeakObjectPtr<USoundBase> LastOmen;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> DefaultAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveOmen;

	FTimerHandle OmenTimer;
	double NextOmenTime = 0.0;
	int32 CurrentTier = 0;
	bool bPreferSevere = false;

	UFUNCTION()
	void Makw_HandleChoice(FName ChoiceID, int32 GreedDelta, int32 GreedScore);

	void Makw_UpdateOmens();
	bool Makw_PlayOmen(int32 Tier, bool bSevereFirst);
	void Makw_StopOmen();
	void Makw_ScheduleNext(double Now);
};
