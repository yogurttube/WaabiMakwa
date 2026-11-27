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
	const int32 GreedScore = Makw_GetGreedScore();
	Makw_OnChoiceRecorded.Broadcast(ChoiceID, GreedDelta, GreedScore);
	return true;
}

int32 UMakw_ReputationSubsystem::Makw_GetGreedScore() const
{
	int32 Score = 0;
	for (const TPair<FName, int32>& Choice : Makw_ResolvedChoices)
	{
		Score += Choice.Value;
	}
	return Score;
}

int32 UMakw_ReputationSubsystem::Makw_GetOmenLevel() const
{
	// Bound the intensity, not the underlying reputation history.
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
	for (const TPair<FName, int32>& Choice : SavedChoices)
	{
		if (!Makw_IsValidChoice(Choice.Key, Choice.Value))
		{
			return false;
		}
	}

	Makw_ResolvedChoices = SavedChoices;
	return true;
}

void UMakw_ReputationSubsystem::Makw_ResetReputation()
{
	Makw_ResolvedChoices.Reset();
}
