#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Makw_OmenDirector.generated.h"

class UMakw_ReputationSubsystem;
class USoundBase;

UCLASS()
class MAKWA_API AMakw_OmenDirector : public AActor
{
	GENERATED_BODY()

public:
	AMakw_OmenDirector();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, Category="Makw|Omen")
	TObjectPtr<USoundBase> Makw_OmenSound;

private:
	TWeakObjectPtr<UMakw_ReputationSubsystem> Reputation;

	UFUNCTION()
	void Makw_HandleChoice(FName ChoiceID, int32 GreedDelta, int32 GreedScore);
};
