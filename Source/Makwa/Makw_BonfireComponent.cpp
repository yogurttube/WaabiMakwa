#include "Makw_BonfireComponent.h"
#include "MakwaCharacter.h"
#include "Makw_SurvivalSubsystem.h"
#include "Engine/GameInstance.h"

UMakw_BonfireComponent::UMakw_BonfireComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

EMakw_BonfireAction UMakw_BonfireComponent::Makw_ResolveBonfireInteraction(bool bIsResting)
{
	// Resting takes priority so the seated transform is never saved here.
	if (bIsResting)
	{
		bMakw_ReadyToRest = false;
		bMakw_RestPending = false;
		return EMakw_BonfireAction::Stand;
	}

	if (bMakw_ReadyToRest)
	{
		bMakw_ReadyToRest = false;
		bMakw_RestPending = true;
		return EMakw_BonfireAction::Sit;
	}

	bMakw_ReadyToRest = true;
	return EMakw_BonfireAction::Save;
}

void UMakw_BonfireComponent::Makw_ResetBonfireInteraction()
{
	bMakw_ReadyToRest = false;
	bMakw_RestPending = false;
}

void UMakw_BonfireComponent::Makw_CompleteRest(AMakwaCharacter* Character)
{
	if (!bMakw_RestPending || !IsValid(Character) || !Character->IsLocallyControlled() || !Character->Makw_IsAlive())
	{
		return;
	}
	bMakw_RestPending = false; // A duplicated Blueprint call cannot consume twice.
	Character->Makw_HealHealth(100.0f);
	FText MealMessage;
	if (UGameInstance* Instance = Character->GetGameInstance())
	{
		if (UMakw_SurvivalSubsystem* Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>())
		{
			Survival->Makw_TryRestMeal(MealMessage);
		}
	}
	Character->Makw_PlayBonfireReflection(Makw_RestThought, MealMessage, Makw_ReflectionLineDuration);
}
