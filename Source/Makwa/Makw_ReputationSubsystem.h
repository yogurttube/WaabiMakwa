#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Makw_ReputationSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FMakw_ChoiceRecorded, FName, ChoiceID, int32, GreedDelta,
	int32, GreedScore);

UCLASS(BlueprintType)
class MAKWA_API UMakw_ReputationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// Fired only for newly accepted choices, never during save restoration.
	UPROPERTY(BlueprintAssignable, Category="Makw|Reputation")
	FMakw_ChoiceRecorded Makw_OnChoiceRecorded;

	UFUNCTION(BlueprintCallable, Category="Makw|Reputation")
	bool Makw_RecordChoice(FName ChoiceID, int32 GreedDelta);

	UFUNCTION(BlueprintPure, Category="Makw|Reputation")
	int32 Makw_GetGreedScore() const;

	UFUNCTION(BlueprintPure, Category="Makw|Reputation")
	int32 Makw_GetOmenLevel() const;

	UFUNCTION(BlueprintPure, Category="Makw|Reputation")
	bool Makw_HasResolvedChoice(FName ChoiceID) const;

	UFUNCTION(BlueprintPure, Category="Makw|Reputation")
	TMap<FName, int32> Makw_GetChoices() const;

	// Reject malformed snapshots without changing the current state.
	UFUNCTION(BlueprintCallable, Category="Makw|Reputation")
	bool Makw_RestoreChoices(const TMap<FName, int32>& SavedChoices);

	UFUNCTION(BlueprintCallable, Category="Makw|Reputation")
	void Makw_ResetReputation();

private:
	UPROPERTY(Transient)
	TMap<FName, int32> Makw_ResolvedChoices;

	static bool Makw_IsValidChoice(FName ChoiceID, int32 GreedDelta);
};
