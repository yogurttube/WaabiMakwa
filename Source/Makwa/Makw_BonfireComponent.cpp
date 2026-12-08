#include "Makw_BonfireComponent.h"
#include "MakwaCharacter.h"

UMakw_BonfireComponent::UMakw_BonfireComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

EMakw_BonfireAction UMakw_BonfireComponent::Makw_ResolveBonfireInteraction(bool bIsResting)
{
	// Resting takes priority so the seated transform is never saved here.
	if (bIsResting)
	{
		Makw_ResetBonfireInteraction();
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
	if (AMakwaCharacter* Character = Makw_RestingCharacter.Get())
	{
		Character->Makw_SetJournalResting(false);
	}
	Makw_RestingCharacter.Reset();
}

void UMakw_BonfireComponent::Makw_CompleteRest(AMakwaCharacter* Character)
{
	if (!bMakw_RestPending || !IsValid(Character) || !Character->IsLocallyControlled() || !Character->Makw_IsAlive())
	{
		return;
	}
	bMakw_RestPending = false; // A duplicated Blueprint call cannot repeat the rest.
	Makw_RestingCharacter = Character;
	Character->Makw_SetJournalResting(true);
	Character->Makw_HealHealth(100.0f);
	// Rest is for health and reflection; food and water remain manual resources.
	Character->Makw_PlayBonfireReflection(Makw_RestThought, FText::GetEmpty(), Makw_ReflectionLineDuration);
}
