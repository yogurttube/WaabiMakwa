#include "Makw_ReputationSubsystem.h"

bool UMakw_ReputationSubsystem::Makw_IsValidChoice(
	FName ChoiceID, int32 GreedDelta)
{
	return !ChoiceID.IsNone() && GreedDelta >= -1 && GreedDelta <= 1;
}

bool UMakw_ReputationSubsystem::Makw_RecordChoice(
	FName ChoiceID, int32 GreedDelta)
{
	if (!Makw_IsValidChoice(ChoiceID, GreedDelta) ||
		Makw_ResolvedChoices.Contains(ChoiceID))
	{
		return false;
	}

	Makw_ResolvedChoices.Add(ChoiceID, GreedDelta);
	Makw_GreedScore += GreedDelta;
	Makw_OnChoiceRecorded.Broadcast(ChoiceID, GreedDelta, Makw_GreedScore);
	return true;
}

int32 UMakw_ReputationSubsystem::Makw_GetGreedScore() const
{
	return Makw_GreedScore;
}

int32 UMakw_ReputationSubsystem::Makw_GetOmenLevel() const
{
	// Clamp omen intensity, not greed.
	return FMath::Clamp(Makw_GetGreedScore(), 0, 3);
}

bool UMakw_ReputationSubsystem::Makw_HasResolvedChoice(FName ChoiceID) const
{
	return Makw_ResolvedChoices.Contains(ChoiceID);
}

TMap<FName, int32> UMakw_ReputationSubsystem::Makw_GetChoices() const
{
	return Makw_ResolvedChoices;
}

bool UMakw_ReputationSubsystem::Makw_RestoreChoices(
	const TMap<FName, int32>& SavedChoices)
{
	int32 RestoredGreedScore = 0;
	for (const TPair<FName, int32>& Choice : SavedChoices)
	{
		if (!Makw_IsValidChoice(Choice.Key, Choice.Value))
		{
			return false;
		}
		RestoredGreedScore += Choice.Value;
	}

	Makw_ResolvedChoices = SavedChoices;
	Makw_GreedScore = RestoredGreedScore;
	return true;
}

void UMakw_ReputationSubsystem::Makw_ResetReputation()
{
	Makw_ResolvedChoices.Reset();
	Makw_GreedScore = 0;
}
