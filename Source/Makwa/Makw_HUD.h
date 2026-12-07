#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Makw_HUD.generated.h"

class UTextBlock;
class UProgressBar;
class UMakw_SurvivalSubsystem;
class AMakwaCharacter;
class APlayerController;
class APawn;

UCLASS(Abstract, Blueprintable)
class MAKWA_API UMakw_HUD : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Makw_FoodCount;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Makw_WaterCount;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UProgressBar> Makw_SatietyBar;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UProgressBar> Makw_HydrationBar;

	TWeakObjectPtr<UMakw_SurvivalSubsystem> Makw_Survival;
	TWeakObjectPtr<AMakwaCharacter> Makw_Character;
	TWeakObjectPtr<APlayerController> Makw_Controller;
	TWeakObjectPtr<UProgressBar> Makw_StaminaWidget;
	TWeakObjectPtr<UProgressBar> Makw_HealthWidget;

	UFUNCTION()
	void Makw_OnPawnChanged(APawn* OldPawn, APawn* NewPawn);

	void Makw_UpdateStaminaWidget(float Stamina);
	void Makw_UpdateHealthWidget(float Health);

	UFUNCTION()
	void Makw_UpdateSurvivalWidgets();
};
