#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeadlineTypes.h"
#include "DeadlineTrajectory.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class DEADLINE_API ADeadlineTrajectory : public AActor
{
    GENERATED_BODY()
public:
    ADeadlineTrajectory();
    void Present(const FDeadlineShot& Shot, double Seconds, bool bCompare);
    void Clear();
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Glint;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Trail;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Prediction;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ActualPoint;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Sparks;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Grains;
    void BeginPlay() override;
    void ShowImpact(const FDeadlineShot& Shot, const FVector& At, double Age);
    friend class ADeadlineFlow;
};

