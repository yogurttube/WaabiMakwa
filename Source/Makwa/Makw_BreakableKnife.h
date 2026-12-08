#pragma once

#include "Makw_MonologuePoint.h"
#include "Makw_BreakableKnife.generated.h"

class UParticleSystem;
class UParticleSystemComponent;
class UMaterialInterface;

UCLASS(meta=(DisplayName="Makw Breakable Knife"))
class MAKWA_API AMakw_BreakableKnife : public AMakw_MonologuePoint
{
	GENERATED_BODY()

public:
	AMakw_BreakableKnife();
	void Makw_InteractNative(AMakwaCharacter* Interactor) override;

protected:
	void BeginPlay() override;

private:
	void HideKnife();

	UPROPERTY(EditDefaultsOnly, Category="Makw|Knife")
	TObjectPtr<UParticleSystem> BreakEffect;

	UPROPERTY(EditDefaultsOnly, Category="Makw|Knife")
	TObjectPtr<UMaterialInterface> BreakDustMaterial;

	TWeakObjectPtr<UParticleSystemComponent> ActiveBreakEffect;
};
