#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Makw_DeathOverlay.generated.h"

UCLASS()
class MAKWA_API UMakw_DeathOverlay : public UUserWidget
{
    GENERATED_BODY()
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};
