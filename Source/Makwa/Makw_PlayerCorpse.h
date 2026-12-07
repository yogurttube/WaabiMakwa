#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Makw_PlayerCorpse.generated.h"

class AMakwaCharacter;
class USceneComponent;
class UPoseableMeshComponent;

UCLASS(NotBlueprintable)
class MAKWA_API AMakw_PlayerCorpse : public AActor
{
    GENERATED_BODY()
public:
    AMakw_PlayerCorpse();
    bool Makw_CopyBody(AMakwaCharacter* Character);
private:
    UPROPERTY()
    TObjectPtr<USceneComponent> BodyRoot;
    UPROPERTY()
    TObjectPtr<UPoseableMeshComponent> BodyMesh;
};
