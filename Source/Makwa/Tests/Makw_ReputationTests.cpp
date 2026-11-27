#include "Makw_ReputationSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMakw_ReputationTest,
	"Makwa.Reputation.ChoiceLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMakw_ReputationTest::RunTest(const FString& Parameters)
{
	UGameInstance* Instance = NewObject<UGameInstance>();
	UMakw_ReputationSubsystem* Reputation =
		NewObject<UMakw_ReputationSubsystem>(Instance);

	TestEqual(TEXT("Initial score"), Reputation->Makw_GetGreedScore(), 0);
	TestTrue(TEXT("Generosity first"), Reputation->Makw_RecordChoice(TEXT("Cave.Feed"), -1));
	TestEqual(TEXT("Negative score preserved"), Reputation->Makw_GetGreedScore(), -1);
	TestEqual(TEXT("No negative omen"), Reputation->Makw_GetOmenLevel(), 0);
	TestTrue(TEXT("Greedy choice"), Reputation->Makw_RecordChoice(TEXT("Cave.Loot"), 1));
	TestEqual(TEXT("Choices cancel"), Reputation->Makw_GetGreedScore(), 0);
	TestFalse(TEXT("Duplicate rejected"), Reputation->Makw_RecordChoice(TEXT("Cave.Loot"), 1));
	TestFalse(TEXT("Empty ID rejected"), Reputation->Makw_RecordChoice(NAME_None, 1));
	TestFalse(TEXT("Invalid delta rejected"), Reputation->Makw_RecordChoice(TEXT("Cave.Invalid"), 2));
	TestTrue(TEXT("Neutral choice"), Reputation->Makw_RecordChoice(TEXT("Cave.Leave"), 0));
	TestTrue(TEXT("Neutral choice resolved"), Reputation->Makw_HasResolvedChoice(TEXT("Cave.Leave")));
	TestEqual(TEXT("Neutral leaves score unchanged"), Reputation->Makw_GetGreedScore(), 0);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestTrue(TEXT("Unique greedy choice"), Reputation->Makw_RecordChoice(
			FName(*FString::Printf(TEXT("Cave.Supply.%d"), Index)), 1));
	}
	TestEqual(TEXT("Raw score not clamped"), Reputation->Makw_GetGreedScore(), 4);
	TestEqual(TEXT("Omen capped"), Reputation->Makw_GetOmenLevel(), 3);

	const TMap<FName, int32> Snapshot = Reputation->Makw_GetChoices();
	Reputation->Makw_ResetReputation();
	TestEqual(TEXT("Reset"), Reputation->Makw_GetGreedScore(), 0);
	TestFalse(TEXT("Reset clears decisions"), Reputation->Makw_HasResolvedChoice(TEXT("Cave.Loot")));
	TestTrue(TEXT("Restore snapshot"), Reputation->Makw_RestoreChoices(Snapshot));
	TestEqual(TEXT("Restore score"), Reputation->Makw_GetGreedScore(), 4);
	TestFalse(TEXT("Restored choice cannot repeat"), Reputation->Makw_RecordChoice(TEXT("Cave.Loot"), 1));

	TMap<FName, int32> Invalid = Snapshot;
	Invalid.Add(TEXT("Cave.Invalid"), 99);
	TestFalse(TEXT("Reject invalid snapshot"), Reputation->Makw_RestoreChoices(Invalid));
	TestEqual(TEXT("Reject without mutation"), Reputation->Makw_GetGreedScore(), 4);
	TestTrue(TEXT("Empty old save restores neutral"), Reputation->Makw_RestoreChoices(TMap<FName, int32>()));
	TestEqual(TEXT("Old save neutral"), Reputation->Makw_GetGreedScore(), 0);
	return true;
}
#endif
