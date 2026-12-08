#include "Makw_SurvivalSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMakw_SurvivalTest,
	"Makwa.Survival.Inventory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMakw_SurvivalTest::RunTest(const FString& Parameters)
{
	UGameInstance* Instance = NewObject<UGameInstance>();
	UMakw_SurvivalSubsystem* Survival = NewObject<UMakw_SurvivalSubsystem>(Instance);
	FText Message;
	const EMakw_Resource Food = EMakw_Resource::Food;
	const EMakw_Resource Water = EMakw_Resource::Water;

	TestEqual(TEXT("Food starts empty"), Survival->Makw_GetCount(Food), 0);
	TestEqual(TEXT("Satiety starts at 60"), Survival->Makw_GetSatiety(), 60.0f);
	TestEqual(TEXT("Hydration starts at 60"), Survival->Makw_GetHydration(), 60.0f);
	TestFalse(TEXT("Empty inventory"), Survival->Makw_Consume(Food, false, Message));
	TestFalse(TEXT("Missing ID"), Survival->Makw_TryPickUp(NAME_None, Food, Message));
	TestTrue(TEXT("First food"), Survival->Makw_TryPickUp(TEXT("Cave.Food.01"), Food, Message));
	TestFalse(TEXT("Duplicate food"), Survival->Makw_TryPickUp(TEXT("Cave.Food.01"), Food, Message));
	TestTrue(TEXT("Second food"), Survival->Makw_TryPickUp(TEXT("Cave.Food.02"), Food, Message));
	TestTrue(TEXT("Third food"), Survival->Makw_TryPickUp(TEXT("Cave.Food.03"), Food, Message));
	TestFalse(TEXT("Full food"), Survival->Makw_TryPickUp(TEXT("Cave.Food.04"), Food, Message));
	TestFalse(TEXT("Rejected item stays available"), Survival->Makw_WasCollected(TEXT("Cave.Food.04")));
	TestTrue(TEXT("Independent water capacity"), Survival->Makw_TryPickUp(TEXT("Cave.Water.01"), Water, Message));
	TestFalse(TEXT("Same ID across types"), Survival->Makw_TryPickUp(TEXT("Cave.Food.01"), Water, Message));
	TestTrue(TEXT("Second water"), Survival->Makw_TryPickUp(TEXT("Cave.Water.02"), Water, Message));
	TestTrue(TEXT("Third water"), Survival->Makw_TryPickUp(TEXT("Cave.Water.03"), Water, Message));
	TestFalse(TEXT("Full water"), Survival->Makw_TryPickUp(TEXT("Cave.Water.04"), Water, Message));

	TestTrue(TEXT("Eat"), Survival->Makw_Consume(Food, false, Message));
	TestEqual(TEXT("Satiety restored"), Survival->Makw_GetSurvivalState().Satiety, 85.0f);
	TestTrue(TEXT("Freed food slot"), Survival->Makw_TryPickUp(TEXT("Cave.Food.04"), Food, Message));
	TestFalse(TEXT("Consumed item cannot respawn"), Survival->Makw_TryPickUp(TEXT("Cave.Food.01"), Food, Message));
	TestTrue(TEXT("Drink"), Survival->Makw_Consume(Water, false, Message));
	TestEqual(TEXT("Hydration restored"), Survival->Makw_GetSurvivalState().Hydration, 95.0f);
	TestTrue(TEXT("Water requires confirmation at 95"), Survival->Makw_RequiresExcessConfirmation(Water));
	TestFalse(TEXT("Food does not require confirmation at 85"), Survival->Makw_RequiresExcessConfirmation(Food));
	TestFalse(TEXT("Excess requires confirmation"), Survival->Makw_Consume(Water, false, Message));
	TestEqual(TEXT("Rejected consumption preserves inventory"), Survival->Makw_GetCount(Water), 2);

	Survival->Makw_Advance(60.0f);
	TestTrue(TEXT("Satiety drains"), FMath::IsNearlyEqual(Survival->Makw_GetSurvivalState().Satiety, 83.0f));
	TestTrue(TEXT("Hydration drains"), FMath::IsNearlyEqual(Survival->Makw_GetSurvivalState().Hydration, 92.0f));
	const FMakw_SurvivalState Snapshot = Survival->Makw_GetSurvivalState();
	FMakw_SurvivalState Invalid = Snapshot;
	Invalid.Water.Add(TEXT("NeverCollected"));
	TestFalse(TEXT("Invalid snapshot rejected"), Survival->Makw_RestoreSurvival(Invalid));
	TestEqual(TEXT("Invalid restore leaves water unchanged"), Survival->Makw_GetCount(Water), 2);
	Survival->Makw_Advance(10000.0f);
	TestEqual(TEXT("Meter cannot go negative"), Survival->Makw_GetSurvivalState().Satiety, 0.0f);
	TestTrue(TEXT("Restore valid snapshot"), Survival->Makw_RestoreSurvival(Snapshot));
	TestEqual(TEXT("Restore food"), Survival->Makw_GetCount(Food), 3);
	TestTrue(TEXT("Restore collected history"), Survival->Makw_WasCollected(TEXT("Cave.Food.01")));
	// This test has no initialized reputation subsystem.
	TestFalse(TEXT("Excess without reputation fails safely"), Survival->Makw_Consume(Water, true, Message));
	TestEqual(TEXT("Failed excess keeps water"), Survival->Makw_GetCount(Water), 2);
	TestFalse(TEXT("Feed without reputation fails safely"), Survival->Makw_FeedAnimal(TEXT("Cave.Animal"), Message));
	TestEqual(TEXT("Failed feeding keeps food"), Survival->Makw_GetCount(Food), 3);
	FMakw_SurvivalState Boundary = Snapshot;
	Boundary.Satiety = 75.0f;
	Boundary.Hydration = 75.0f;
	TestTrue(TEXT("Restore quarter-empty meters"), Survival->Makw_RestoreSurvival(Boundary));
	TestFalse(TEXT("Food at 75 needs a reputation entry"), Survival->Makw_Consume(Food, true, Message));
	TestFalse(TEXT("Water at 75 needs a reputation entry"), Survival->Makw_Consume(Water, true, Message));
	Boundary.Satiety = 74.99f;
	Boundary.Hydration = 74.99f;
	TestTrue(TEXT("Restore meters below the greed threshold"), Survival->Makw_RestoreSurvival(Boundary));
	TestTrue(TEXT("Food below 75 consumes without greed"), Survival->Makw_Consume(Food, false, Message));
	TestTrue(TEXT("Water below 75 consumes without greed"), Survival->Makw_Consume(Water, false, Message));
	Survival->Makw_ResetSurvival();
	TestEqual(TEXT("Reset food"), Survival->Makw_GetCount(Food), 0);
	TestEqual(TEXT("Reset satiety"), Survival->Makw_GetSatiety(), 60.0f);
	TestFalse(TEXT("Reset clears collected history"), Survival->Makw_WasCollected(TEXT("Cave.Food.01")));
	return true;
}
#endif
