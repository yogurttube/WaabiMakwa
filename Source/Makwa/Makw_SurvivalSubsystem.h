#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "Makw_SurvivalSubsystem.generated.h"

class UWorld;

UENUM(BlueprintType)
enum class EMakw_Resource : uint8
{
	Food,
	Water
};

USTRUCT(BlueprintType)
struct MAKWA_API FMakw_SurvivalState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, SaveGame)
	float Satiety = 60.0f;

	UPROPERTY(BlueprintReadOnly, SaveGame)
	float Hydration = 60.0f;

	UPROPERTY(BlueprintReadOnly, SaveGame)
	TArray<FName> Food;

	UPROPERTY(BlueprintReadOnly, SaveGame)
	TArray<FName> Water;

	UPROPERTY(BlueprintReadOnly, SaveGame)
	TArray<FName> Collected;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMakw_SurvivalChanged);

UCLASS(BlueprintType)
class MAKWA_API UMakw_SurvivalSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category="Makw|Survival")
	FMakw_SurvivalChanged Makw_OnSurvivalChanged;

	UPROPERTY(BlueprintAssignable, Category="Makw|Survival")
	FMakw_SurvivalChanged Makw_OnPickupStateChanged;

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	bool Makw_TryPickUp(FName PortionID, EMakw_Resource Resource, FText& Message);

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	bool Makw_Consume(EMakw_Resource Resource, bool bConfirmExcess, FText& Message);

	// A deliberate paired meal at a checkpoint, not ordinary excess consumption.
	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	bool Makw_TryRestMeal(FText& Message);

	bool Makw_RequiresExcessConfirmation(EMakw_Resource Resource) const;

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	bool Makw_FeedAnimal(FName AnimalID, FText& Message);

	UFUNCTION(BlueprintPure, Category="Makw|Survival")
	float Makw_GetSatiety() const { return State.Satiety; }

	UFUNCTION(BlueprintPure, Category="Makw|Survival")
	float Makw_GetHydration() const { return State.Hydration; }

	UFUNCTION(BlueprintPure, Category="Makw|Survival")
	int32 Makw_GetCount(EMakw_Resource Resource) const;

	UFUNCTION(BlueprintPure, Category="Makw|Survival")
	int32 Makw_GetCapacity() const { return 3; }

	UFUNCTION(BlueprintPure, Category="Makw|Survival")
	bool Makw_WasCollected(FName PortionID) const;

	UFUNCTION(BlueprintPure, Category="Makw|Survival")
	FMakw_SurvivalState Makw_GetSurvivalState() const { return State; }

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	bool Makw_RestoreSurvival(const FMakw_SurvivalState& SavedState);

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	void Makw_ResetSurvival();

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	void Makw_StartDepletion();

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	void Makw_StopDepletion();

	void Makw_Advance(float Seconds);

private:
	UPROPERTY(Transient)
	FMakw_SurvivalState State;

	FTimerHandle DepletionTimer;
	TWeakObjectPtr<UWorld> ActiveWorld;
	double LastUpdateTime = 0.0;

	void Makw_UpdateDepletion();
};
