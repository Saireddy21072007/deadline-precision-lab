#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeadlineTypes.h"
#include "DeadlineTarget.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class DEADLINE_API ADeadlineTarget : public AActor
{
    GENERATED_BODY()
public:
    ADeadlineTarget();
    void Configure(const FDeadlineTargetSpec& Spec);
    void Present(double Time, bool bSensorLit);
private:
    FDeadlineTargetSpec Setup;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rails;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Plate;
    double SwingAge = -1;
    friend class ADeadlineFlow;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FaceMaterial;
};

