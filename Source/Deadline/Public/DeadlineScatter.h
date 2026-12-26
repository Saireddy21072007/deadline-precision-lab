#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeadlineScatter.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

// One mesh drawn many times. The content script fills it because editor Python cannot
// add instanced components to a plain actor in a dependable way.
UCLASS()
class DEADLINE_API ADeadlineScatter : public AActor
{
    GENERATED_BODY()
public:
    ADeadlineScatter();
    UFUNCTION(BlueprintCallable, Category="Deadline")
    void Fill(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, float CullDistance, bool bCollide, bool bShadow);
private:
    UPROPERTY(VisibleAnywhere, Category="Deadline") TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;
};
