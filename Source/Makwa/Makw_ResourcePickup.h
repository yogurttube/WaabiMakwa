#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Makw_SurvivalSubsystem.h"
#include "Makw_Interactable.h"
#include "Makw_ResourcePickup.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class USoundBase;

UCLASS(Blueprintable)
class MAKWA_API AMakw_ResourcePickup : public AActor, public IMakw_Interactable
{
	GENERATED_BODY()

public:
	AMakw_ResourcePickup();
	virtual void Makw_InteractNative(AMakwaCharacter* Interactor) override;

	UFUNCTION(BlueprintCallable, Category="Makw|Survival")
	bool Makw_Collect(AActor* Interactor, FText& Message);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Survival")
	TObjectPtr<UStaticMeshComponent> Makw_Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Makw|Survival")
	TObjectPtr<UBoxComponent> Makw_InteractionBox;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Makw|Survival")
	FName Makw_PortionID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Makw|Survival")
	EMakw_Resource Makw_Resource = EMakw_Resource::Food;

private:
	UPROPERTY(EditDefaultsOnly, Category="Makw|Audio")
	TObjectPtr<USoundBase> Makw_FoodPickupSound;

	TWeakObjectPtr<UMakw_SurvivalSubsystem> Survival;

	UFUNCTION()
	void Makw_RefreshPickup();

	UFUNCTION()
	void Makw_OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void Makw_OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void Makw_UpdateNearbyCharacters(bool bNearby);
};
