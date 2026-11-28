#include "Makw_BonfireComponent.h"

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
		return EMakw_BonfireAction::Stand;
	}

	if (bMakw_ReadyToRest)
	{
		bMakw_ReadyToRest = false;
		return EMakw_BonfireAction::Sit;
	}

	bMakw_ReadyToRest = true;
	return EMakw_BonfireAction::Save;
}

void UMakw_BonfireComponent::Makw_ResetBonfireInteraction()
{
	bMakw_ReadyToRest = false;
}
