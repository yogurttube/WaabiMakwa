#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Makw_JournalWidget.generated.h"

UCLASS()
class MAKWA_API UMakw_JournalWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Makw_SetRestButtonOnly() { bMakw_RestButtonOnly = true; }

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    bool bMakw_RestButtonOnly = false;
    // Slate image brushes must outlive the Slate widgets referencing them.
    FSlateBrush BackgroundBrush;
    FSlateBrush SketchBrushes[3];
};
