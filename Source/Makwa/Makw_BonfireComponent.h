#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Makw_BonfireComponent.generated.h"

class AMakwaCharacter;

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

	// Call once from the successful Sit branch after switching to the resting camera.
	UFUNCTION(BlueprintCallable, Category="Makw|Bonfire")
	void Makw_CompleteRest(AMakwaCharacter* Character);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Makw|Narrative", meta=(MultiLine=true))
	FText Makw_RestThought;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Makw|Narrative", meta=(ClampMin="2.0", ClampMax="15.0"))
	float Makw_ReflectionLineDuration = 5.0f;

private:
	bool bMakw_ReadyToRest = false;
	bool bMakw_RestPending = false;
	TWeakObjectPtr<AMakwaCharacter> Makw_RestingCharacter;
};
