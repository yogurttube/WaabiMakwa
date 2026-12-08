#include "Makw_SurvivalSubsystem.h"
#include "Makw_ReputationSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "MakwSurvival"

bool UMakw_SurvivalSubsystem::Makw_TryPickUp(
	FName PortionID, EMakw_Resource Resource, FText& Message)
{
	if (PortionID.IsNone() || Makw_WasCollected(PortionID) ||
		(Resource != EMakw_Resource::Food && Resource != EMakw_Resource::Water))
	{
		Message = LOCTEXT("Unavailable", "Resource unavailable.");
		return false;
	}

	const bool bFood = Resource == EMakw_Resource::Food;
	TArray<FName>& Inventory = bFood ? State.Food : State.Water;

	if (Inventory.Num() >= Makw_GetCapacity())
	{
		Message = bFood ? LOCTEXT("FoodFull", "Cannot carry any more food.")
						: LOCTEXT("WaterFull", "Cannot carry any more water.");
		return false;
	}

	Inventory.Add(PortionID);
	State.Collected.Add(PortionID);
	Message = bFood ? LOCTEXT("FoodPickup", "Food collected.")
					: LOCTEXT("WaterPickup", "Water collected.");
	Makw_OnPickupStateChanged.Broadcast();
	Makw_OnSurvivalChanged.Broadcast();
	return true;
}

bool UMakw_SurvivalSubsystem::Makw_Consume(
	EMakw_Resource Resource, bool bConfirmExcess, FText& Message)
{
	if (Resource != EMakw_Resource::Food && Resource != EMakw_Resource::Water)
	{
		Message = LOCTEXT("InvalidResource", "Invalid resource.");
		return false;
	}

	const bool bFood = Resource == EMakw_Resource::Food;
	TArray<FName>& Inventory = bFood ? State.Food : State.Water;
	float& Meter = bFood ? State.Satiety : State.Hydration;

	if (Inventory.IsEmpty())
	{
		Message = bFood ? LOCTEXT("NoFood", "No food remaining.")
						: LOCTEXT("NoWater", "No water remaining.");
		return false;
	}

	// Excess is based on the meter before consumption.
	const bool bExcess = Makw_RequiresExcessConfirmation(Resource);
	constexpr float GreedyConsumptionThreshold = 75.0f;
	const bool bGreedyConsumption = Meter >= GreedyConsumptionThreshold;
	if (bExcess && !bConfirmExcess)
	{
		Message = LOCTEXT("ExcessWarning", "You have already had enough.");
		return false;
	}

	UMakw_ReputationSubsystem* Reputation = nullptr;
	FName ChoiceID;
	if (bGreedyConsumption)
	{
		UGameInstance* Instance = GetGameInstance();
		Reputation = Instance ? Instance->GetSubsystem<UMakw_ReputationSubsystem>() : nullptr;
		if (!Reputation)
		{
			Message = LOCTEXT("ConsumptionUnavailable", "Cannot consume this portion.");
			return false;
		}
		const FString PortionName = Inventory[0].ToString();
		ChoiceID = FName(*(FString(TEXT("Consume.")) + PortionName));
		// Respawned portions can be consumed again. Keep each excess choice distinct
		// so death never erases prior greed or makes a respawned item unusable.
		for (int32 Repeat = 1; Reputation->Makw_HasResolvedChoice(ChoiceID); ++Repeat)
		{
			ChoiceID = FName(*FString::Printf(TEXT("ConsumeRepeat.%d.%s"), Repeat, *PortionName));
		}
	}

	const FName PortionID = Inventory[0];
	const float PreviousMeter = Meter;
	Inventory.RemoveAt(0);
	Meter = FMath::Min(100.0f, Meter + (bFood ? 25.0f : 35.0f));

	if (bGreedyConsumption && !Reputation->Makw_RecordChoice(ChoiceID, 1))
	{
		Inventory.Insert(PortionID, 0);
		Meter = PreviousMeter;
		Message = LOCTEXT("ConsumptionFailed", "Cannot consume this portion.");
		return false;
	}

	if (bExcess)
	{
		Message = LOCTEXT("ConsumedExcess", "You consumed more than you needed.");
	}
	else
	{
		Message = bFood ? LOCTEXT("Ate", "Food consumed.")
						: LOCTEXT("Drank", "Water consumed.");
	}
	Makw_OnSurvivalChanged.Broadcast();
	return true;
}

bool UMakw_SurvivalSubsystem::Makw_TryRestMeal(FText& Message)
{
	Message = FText::GetEmpty();
	if (State.Satiety >= 100.0f && State.Hydration >= 100.0f)
	{
		return false;
	}
	// Validate the entire cost before changing either inventory or meter.
	if (State.Food.IsEmpty() || State.Water.IsEmpty())
	{
		return false;
	}
	State.Food.RemoveAt(0);
	State.Water.RemoveAt(0);
	State.Satiety = 100.0f;
	State.Hydration = 100.0f;
	// Collected IDs remain collected; this is not a pickup reset.
	Makw_OnSurvivalChanged.Broadcast();
	return true;
}

bool UMakw_SurvivalSubsystem::Makw_RequiresExcessConfirmation(EMakw_Resource Resource) const
{
	if (Resource == EMakw_Resource::Food)
	{
		return State.Satiety >= 90.0f;
	}
	return Resource == EMakw_Resource::Water && State.Hydration >= 90.0f;
}

bool UMakw_SurvivalSubsystem::Makw_FeedAnimal(FName AnimalID, FText& Message)
{
	UGameInstance* Instance = GetGameInstance();
	UMakw_ReputationSubsystem* Reputation = Instance
		? Instance->GetSubsystem<UMakw_ReputationSubsystem>() : nullptr;

	if (!Reputation || AnimalID.IsNone() || Reputation->Makw_HasResolvedChoice(AnimalID))
	{
		Message = LOCTEXT("FeedUnavailable", "Nothing more to offer here.");
		return false;
	}

	if (State.Food.IsEmpty())
	{
		Message = LOCTEXT("NoFoodToOffer", "No food to offer.");
		return false;
	}

	const FName PortionID = State.Food[0];
	State.Food.RemoveAt(0);
	if (!Reputation->Makw_RecordChoice(AnimalID, -1))
	{
		State.Food.Insert(PortionID, 0);
		Message = LOCTEXT("FeedFailed", "Cannot offer food.");
		return false;
	}

	Message = LOCTEXT("FedAnimal", "You offered some of your food.");
	Makw_OnSurvivalChanged.Broadcast();
	return true;
}

int32 UMakw_SurvivalSubsystem::Makw_GetCount(EMakw_Resource Resource) const
{
	if (Resource == EMakw_Resource::Food)
	{
		return State.Food.Num();
	}
	return Resource == EMakw_Resource::Water ? State.Water.Num() : 0;
}

bool UMakw_SurvivalSubsystem::Makw_WasCollected(FName PortionID) const
{
	return State.Collected.Contains(PortionID);
}

bool UMakw_SurvivalSubsystem::Makw_RestoreSurvival(const FMakw_SurvivalState& SavedState)
{
	if (!FMath::IsFinite(SavedState.Satiety) || !FMath::IsFinite(SavedState.Hydration) ||
		SavedState.Satiety < 0.0f || SavedState.Satiety > 100.0f ||
		SavedState.Hydration < 0.0f || SavedState.Hydration > 100.0f ||
		SavedState.Food.Num() > Makw_GetCapacity() || SavedState.Water.Num() > Makw_GetCapacity())
	{
		return false;
	}

	TSet<FName> Collected;
	for (FName ID : SavedState.Collected)
	{
		if (ID.IsNone() || Collected.Contains(ID))
		{
			return false;
		}
		Collected.Add(ID);
	}

	TSet<FName> Carried;
	const TArray<FName>* Inventories[] = { &SavedState.Food, &SavedState.Water };
	for (const TArray<FName>* Inventory : Inventories)
	{
		for (FName ID : *Inventory)
		{
			if (!Collected.Contains(ID) || Carried.Contains(ID))
			{
				return false;
			}
			Carried.Add(ID);
		}
	}

	State = SavedState;
	Makw_OnPickupStateChanged.Broadcast();
	Makw_OnSurvivalChanged.Broadcast();
	return true;
}

void UMakw_SurvivalSubsystem::Makw_ResetSurvival()
{
	Makw_StopDepletion();
	State = FMakw_SurvivalState();
	Makw_OnPickupStateChanged.Broadcast();
	Makw_OnSurvivalChanged.Broadcast();
}

void UMakw_SurvivalSubsystem::Makw_Advance(float Seconds)
{
	if (!FMath::IsFinite(Seconds) || Seconds <= 0.0f)
	{
		return;
	}

	const float Satiety = FMath::Max(0.0f, State.Satiety - Seconds * (2.0f / 60.0f));
	const float Hydration = FMath::Max(0.0f, State.Hydration - Seconds * (3.0f / 60.0f));
	if (Satiety != State.Satiety || Hydration != State.Hydration)
	{
		State.Satiety = Satiety;
		State.Hydration = Hydration;
		Makw_OnSurvivalChanged.Broadcast();
	}
}

void UMakw_SurvivalSubsystem::Makw_StartDepletion()
{
	Makw_StopDepletion();
	UGameInstance* Instance = GetGameInstance();
	UWorld* World = Instance ? Instance->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	ActiveWorld = World;
	LastUpdateTime = World->GetTimeSeconds();
	Instance->GetTimerManager().SetTimer(DepletionTimer, this,
		&UMakw_SurvivalSubsystem::Makw_UpdateDepletion, 5.0f, true);
}

void UMakw_SurvivalSubsystem::Makw_UpdateDepletion()
{
	UGameInstance* Instance = GetGameInstance();
	UWorld* World = Instance ? Instance->GetWorld() : nullptr;
	if (!World || World != ActiveWorld.Get())
	{
		Makw_StopDepletion();
		return;
	}

	const double Now = World->GetTimeSeconds();
	const float Seconds = static_cast<float>(Now - LastUpdateTime);
	LastUpdateTime = Now;
	Makw_Advance(Seconds);
}

void UMakw_SurvivalSubsystem::Makw_StopDepletion()
{
	if (DepletionTimer.IsValid())
	{
		if (UGameInstance* Instance = GetGameInstance())
		{
			Instance->GetTimerManager().ClearTimer(DepletionTimer);
		}
		DepletionTimer.Invalidate();
	}
	ActiveWorld.Reset();
}

void UMakw_SurvivalSubsystem::Deinitialize()
{
	Makw_StopDepletion();
	Super::Deinitialize();
}

#undef LOCTEXT_NAMESPACE
