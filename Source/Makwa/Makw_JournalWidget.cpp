#include "Makw_JournalWidget.h"
#include "MakwaCharacter.h"
#include "Makw_HUD.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateNoResource.h"
#include "Styling/SlateColor.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"

TSharedRef<SWidget> UMakw_JournalWidget::RebuildWidget()
{
    FSlateFontInfo BodyFont = FCoreStyle::GetDefaultFontStyle("Regular", 20);
    UFont* OblivionFont = LoadObject<UFont>(nullptr, TEXT("/Game/UI/oblivion-font_Font.oblivion-font_Font"));
    if (OblivionFont)
    {
        BodyFont.FontObject = OblivionFont;
        BodyFont.TypefaceFontName = NAME_None;
    }
    if (APlayerController* PC = GetOwningPlayer(); PC && (!bMakw_RestButtonOnly || !OblivionFont))
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC, Widgets, UMakw_HUD::StaticClass(), true);
        for (UUserWidget* Widget : Widgets)
        {
            if (!IsValid(Widget) || Widget->GetOwningPlayer() != PC) { continue; }
            const UTextBlock* HudText = Cast<UTextBlock>(Widget->GetWidgetFromName(FName(TEXT("Makw_FoodCount"))));
            if (!IsValid(HudText)) { continue; }
            BodyFont = HudText->GetFont();
            break;
        }
    }
    BodyFont.Size = 16;
    BodyFont.OutlineSettings.OutlineSize = 0;
    FSlateFontInfo ReflectionFont = BodyFont;
    ReflectionFont.Size = 13;
    FSlateFontInfo HeadingFont = BodyFont;
    HeadingFont.Size = 20;
    FSlateFontInfo PromptFont = BodyFont;
    if (OblivionFont)
    {
        PromptFont.FontObject = OblivionFont;
        PromptFont.TypefaceFontName = NAME_None;
    }
    PromptFont.Size = 17;
    PromptFont.OutlineSettings.OutlineSize = 1;
    PromptFont.OutlineSettings.OutlineColor = FLinearColor::Black;
    static const FButtonStyle PromptButtonStyle = FButtonStyle()
        .SetNormal(FSlateNoResource())
        .SetHovered(FSlateNoResource())
        .SetPressed(FSlateNoResource())
        .SetDisabled(FSlateNoResource())
        .SetNormalPadding(FMargin(0))
        .SetPressedPadding(FMargin(0));
    AMakwaCharacter* Character = Cast<AMakwaCharacter>(GetOwningPlayerPawn());
    const TWeakObjectPtr<AMakwaCharacter> WeakCharacter(Character);
    const FSlateColor ButtonInk(FLinearColor::FromSRGBColor(FColor(168, 164, 152)));
    if (bMakw_RestButtonOnly)
    {
        return SNew(SOverlay)
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 80))
            [ SNew(SButton).IsFocusable(false).ContentPadding(FMargin(20, 8))
                .ButtonStyle(&PromptButtonStyle)
                .OnClicked_Lambda([WeakCharacter]() -> FReply
                {
                    if (AMakwaCharacter* Player = WeakCharacter.Get()) { Player->Makw_ToggleJournal(); }
                    return FReply::Handled();
                })
                [ SNew(STextBlock).Font(PromptFont).ColorAndOpacity(ButtonInk)
                    .Text(NSLOCTEXT("MakwJournal", "OpenButton", "[J] Open journal")) ] ];
    }
    UTexture2D* Background = Character ? Character->Makw_GetJournalBackground() : nullptr;
    const FSlateColor Ink(Background ? FLinearColor::FromSRGBColor(FColor(55, 42, 32))
        : FLinearColor::FromSRGBColor(FColor(168, 164, 152)));
    const float Width = 1200.0f;
    const float Height = Background && Background->GetSizeX() > 0
        ? Width * static_cast<float>(Background->GetSizeY()) / Background->GetSizeX() : 800.0f;

    TSharedRef<SConstraintCanvas> Page = SNew(SConstraintCanvas);
    if (Background)
    {
        BackgroundBrush.SetResourceObject(Background);
        BackgroundBrush.DrawAs = ESlateBrushDrawType::Image;
        Page->AddSlot().Anchors(FAnchors(0, 0, 1, 1)).Offset(FMargin(0))
        [ SNew(SImage).Image(&BackgroundBrush) ];
    }
    else
    {
        Page->AddSlot().Anchors(FAnchors(0, 0, 1, 1)).Offset(FMargin(0))
        [ SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(0.04f, 0.035f, 0.03f, 0.98f)) ];
    }

    // Fixed normalized positions: beam, crow, bear. Hidden entries occupy no drawing space.
    // Coordinates are relative to the entire imported book PNG, including transparent margins.
    const FAnchors ImageRects[] = {
        FAnchors(0.12f, 0.10f, 0.45f, 0.29f),
        FAnchors(0.12f, 0.48f, 0.45f, 0.67f),
        FAnchors(0.55f, 0.10f, 0.88f, 0.34f)
    };
    const FAnchors TextRects[] = {
        FAnchors(0.13f, 0.31f, 0.43f, 0.46f),
        FAnchors(0.16f, 0.69f, 0.45f, 0.88f),
        FAnchors(0.57f, 0.36f, 0.87f, 0.55f)
    };
    for (int32 EntryIndex = 0; EntryIndex < 3; ++EntryIndex)
    {
        if (!Character || !Character->Makw_HasJournalDiscovery(EntryIndex)) { continue; }
        if (UTexture2D* Texture = Character->Makw_GetJournalSketch(EntryIndex))
        {
            SketchBrushes[EntryIndex].SetResourceObject(Texture);
            SketchBrushes[EntryIndex].DrawAs = ESlateBrushDrawType::Image;
            SketchBrushes[EntryIndex].ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
            Page->AddSlot().Anchors(ImageRects[EntryIndex]).Offset(FMargin(0))
            [ SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                [ SNew(SImage).Image(&SketchBrushes[EntryIndex]) ] ];
        }
        Page->AddSlot().Anchors(TextRects[EntryIndex]).Offset(FMargin(0))
        [ SNew(STextBlock).Font(ReflectionFont).ColorAndOpacity(Ink).Justification(ETextJustify::Left)
            .WrapTextAt(Width * (TextRects[EntryIndex].Maximum.X - TextRects[EntryIndex].Minimum.X))
            .Text(Character->Makw_GetJournalReflection(EntryIndex)) ];
    }

    Page->AddSlot().Anchors(FAnchors(0.55f, 0.75f, 0.88f, 0.88f)).Offset(FMargin(0))
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 0, 0, 6)
        [ SNew(STextBlock).Font(HeadingFont).ColorAndOpacity(Ink)
            .Text(NSLOCTEXT("MakwJournal", "ObjectiveLabel", "Current objective")) ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
        [ SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Ink).Justification(ETextJustify::Right)
            .WrapTextAt(Width * 0.33f)
            .Text(NSLOCTEXT("MakwJournal", "Objective", "Figure out where you are.")) ]
    ];

    return SNew(SOverlay)
        + SOverlay::Slot().Padding(FMargin(24, 24, 24, 54))
        [ SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            [ SNew(SBox).WidthOverride(Width).HeightOverride(Height) [ Page ] ] ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 14))
        [ SNew(SButton).IsFocusable(false).ContentPadding(FMargin(20, 6))
            .ButtonStyle(&PromptButtonStyle)
            .OnClicked_Lambda([WeakCharacter]() -> FReply
            {
                if (AMakwaCharacter* Player = WeakCharacter.Get()) { Player->Makw_CloseJournal(); }
                return FReply::Handled();
            })
            [ SNew(STextBlock).Font(PromptFont).ColorAndOpacity(ButtonInk)
                .Text(NSLOCTEXT("MakwJournal", "ExitButton", "[J] Exit journal")) ] ];
}
