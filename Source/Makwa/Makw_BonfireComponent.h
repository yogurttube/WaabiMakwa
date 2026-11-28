#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Makw_BonfireComponent.generated.h"

UENUM(BlueprintType)
enum class EMakw_BonfireAction : uint8
{
	Save,
	Sit,
	Stand
};

UCLASS(ClassGroup=(Makw), meta=(BlueprintSpawnableComponent))
class MAKWA_API UMakw_BonfireComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMakw_BonfireComponent();

	UFUNCTION(BlueprintCallable, Category="Makw|Bonfire")
	EMakw_BonfireAction Makw_ResolveBonfireInteraction(bool bIsResting);

	UFUNCTION(BlueprintCallable, Category="Makw|Bonfire")
	void Makw_ResetBonfireInteraction();

private:
	bool bMakw_ReadyToRest = false;
};
