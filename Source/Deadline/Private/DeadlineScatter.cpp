#include "DeadlineScatter.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ADeadlineScatter::ADeadlineScatter()
{
    Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Instances"));
    Instances->SetMobility(EComponentMobility::Static);
    Instances->bEnableDensityScaling = true;
    SetRootComponent(Instances);
}

void ADeadlineScatter::Fill(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, float CullDistance, bool bCollide, bool bShadow)
{
    Modify();
    Instances->Modify();
    Instances->ClearInstances();
    Instances->SetStaticMesh(Mesh);
    // Thinning trees that block movement would leave invisible walls behind.
    Instances->bEnableDensityScaling = !bCollide;
    Instances->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
    Instances->SetCastShadow(bShadow);
    Instances->SetCullDistances(static_cast<int32>(CullDistance * 0.8f), static_cast<int32>(CullDistance));
    Instances->AddInstances(Transforms, false);
}
