#pragma once

#include "UObject/Interface.h"
#include "Makw_Interactable.generated.h"

class AMakwaCharacter;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UMakw_Interactable : public UInterface
{
	GENERATED_BODY()
};

class MAKWA_API IMakw_Interactable
{
	GENERATED_BODY()

public:
	virtual void Makw_InteractNative(AMakwaCharacter* Interactor) = 0;
};
