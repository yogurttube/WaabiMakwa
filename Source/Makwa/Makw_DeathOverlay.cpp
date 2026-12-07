#include "Makw_DeathOverlay.h"
#include "Makw_DeathComponent.h"
#include "MakwaCharacter.h"
#include "Makw_HUD.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/SlateColor.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UMakw_DeathOverlay::RebuildWidget()
{
    // Use the same live HUD typeface as the crow interaction, with an asset fallback.
    FSlateFontInfo PromptFont = FCoreStyle::GetDefaultFontStyle("Regular", 20);
    bool bMatchedHudFont = false;
    if (APlayerController* PC = GetOwningPlayer())
    {
        TArray<UUserWidget*> HudWidgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC, HudWidgets, UMakw_HUD::StaticClass(), true);
        for (UUserWidget* HudWidget : HudWidgets)
        {
            if (!IsValid(HudWidget) || HudWidget->GetOwningPlayer() != PC) { continue; }
            const UTextBlock* HudText = Cast<UTextBlock>(HudWidget->GetWidgetFromName(FName(TEXT("Makw_FoodCount"))));
            if (!IsValid(HudText)) { continue; }
            PromptFont = HudText->GetFont();
            bMatchedHudFont = true;
            break;
        }
    }
    if (!bMatchedHudFont)
    {
        if (UFont* OblivionFont = LoadObject<UFont>(nullptr, TEXT("/Game/UI/oblivion-font_Font.oblivion-font_Font")))
        {
            PromptFont.FontObject = OblivionFont;
            PromptFont.TypefaceFontName = NAME_None;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("Makw Death: HUD and Oblivion font unavailable; using fallback."));
        }
    }
    PromptFont.Size = 20;
    PromptFont.OutlineSettings.OutlineSize = 1;
    PromptFont.OutlineSettings.OutlineColor = FLinearColor::Black;
    const TWeakObjectPtr<UMakw_DeathOverlay> Self(this);
    return SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(20, 0, 20, 110))
        [
            SNew(STextBlock)
            .Font(PromptFont)
            .ColorAndOpacity(FSlateColor(FLinearColor::FromSRGBColor(FColor(168, 164, 152))))
            .ShadowOffset(FVector2D::ZeroVector)
            .ShadowColorAndOpacity(FLinearColor::Transparent)
            .Justification(ETextJustify::Center)
            .Text_Lambda([Self]() -> FText
            {
                const UMakw_DeathOverlay* Widget = Self.Get();
                const AMakwaCharacter* Character = Widget ? Cast<AMakwaCharacter>(Widget->GetOwningPlayerPawn()) : nullptr;
                if (!Character) { return FText::GetEmpty(); }
                if (Character->Makw_IsAlive()) { return FText::GetEmpty(); }
                if (Character->Makw_IsSpirit())
                {
                    const UMakw_DeathComponent* Death = Character->FindComponentByClass<UMakw_DeathComponent>();
                    if (Death && Death->Makw_CanReclaim())
                    {
                        return NSLOCTEXT("MakwDeath", "ReclaimPrompt", "[E] Reclaim body     [K] Emergency return");
                    }
                    return NSLOCTEXT("MakwDeath", "SpiritTravelPrompt", "Return to your body.\n[K] Emergency return");
                }
                return NSLOCTEXT("MakwDeath", "DeadPrompt", "You have died.\n[E] Release spirit     [K] Emergency return");
            })
        ];
}
