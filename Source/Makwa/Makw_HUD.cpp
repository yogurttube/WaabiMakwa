#include "Makw_HUD.h"
#include "Makw_SurvivalSubsystem.h"
#include "MakwaCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"

void UMakw_HUD::NativeConstruct()
{
	Super::NativeConstruct();

	// Use the existing Blueprint widget without redeclaring its variable.
	Makw_StaminaWidget = Cast<UProgressBar>(GetWidgetFromName(FName(TEXT("Makw_StaminaBar"))));
	Makw_Controller = GetOwningPlayer();
	if (APlayerController* PC = Makw_Controller.Get())
	{
		PC->OnPossessedPawnChanged.AddUniqueDynamic(this, &UMakw_HUD::Makw_OnPawnChanged);
		Makw_OnPawnChanged(nullptr, PC->GetPawn());
	}

	if (UGameInstance* Instance = GetGameInstance())
	{
		Makw_Survival = Instance->GetSubsystem<UMakw_SurvivalSubsystem>();
	}

	if (UMakw_SurvivalSubsystem* Survival = Makw_Survival.Get())
	{
		Survival->Makw_OnSurvivalChanged.AddUniqueDynamic(this, &UMakw_HUD::Makw_UpdateSurvivalWidgets);
		Makw_UpdateSurvivalWidgets();
	}
}

void UMakw_HUD::NativeDestruct()
{
	if (APlayerController* PC = Makw_Controller.Get())
	{
		PC->OnPossessedPawnChanged.RemoveDynamic(this, &UMakw_HUD::Makw_OnPawnChanged);
	}
	Makw_OnPawnChanged(nullptr, nullptr);
	Makw_Controller.Reset();
	Makw_StaminaWidget.Reset();

	if (UMakw_SurvivalSubsystem* Survival = Makw_Survival.Get())
	{
		Survival->Makw_OnSurvivalChanged.RemoveDynamic(this, &UMakw_HUD::Makw_UpdateSurvivalWidgets);
	}
	Makw_Survival.Reset();

	Super::NativeDestruct();
}

void UMakw_HUD::Makw_UpdateSurvivalWidgets()
{
	const UMakw_SurvivalSubsystem* Survival = Makw_Survival.Get();
	if (!Survival)
	{
		return;
	}

	if (IsValid(Makw_FoodCount))
	{
		Makw_FoodCount->SetText(FText::AsNumber(Survival->Makw_GetCount(EMakw_Resource::Food)));
	}
	if (IsValid(Makw_WaterCount))
	{
		Makw_WaterCount->SetText(FText::AsNumber(Survival->Makw_GetCount(EMakw_Resource::Water)));
	}
	if (IsValid(Makw_SatietyBar))
	{
		Makw_SatietyBar->SetPercent(FMath::Clamp(Survival->Makw_GetSatiety() / 100.0f, 0.0f, 1.0f));
	}
	if (IsValid(Makw_HydrationBar))
	{
		Makw_HydrationBar->SetPercent(FMath::Clamp(Survival->Makw_GetHydration() / 100.0f, 0.0f, 1.0f));
	}
}

void UMakw_HUD::Makw_OnPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (AMakwaCharacter* Character = Makw_Character.Get())
	{
		Character->Makw_OnStaminaChanged.RemoveAll(this);
	}

	Makw_Character = Cast<AMakwaCharacter>(NewPawn);
	if (AMakwaCharacter* Character = Makw_Character.Get())
	{
		Character->Makw_OnStaminaChanged.AddUObject(this, &UMakw_HUD::Makw_UpdateStaminaWidget);
		Makw_UpdateStaminaWidget(Character->Makw_GetStamina());
	}
}

void UMakw_HUD::Makw_UpdateStaminaWidget(float Stamina)
{
	if (UProgressBar* Bar = Makw_StaminaWidget.Get())
	{
		Bar->SetPercent(FMath::Clamp(Stamina / 100.0f, 0.0f, 1.0f));
	}
}
