// Shared by the presentation .cpp files. Inline rather than per-file helpers so unity builds do not collide.
#pragma once
#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectGlobals.h"

namespace DeadlinePrivate
{
    // Returns null before content has been imported. Each missing path is reported once.
    template <class T>
    T* LoadOptional(const TCHAR* Path)
    {
        static TSet<FString> Missing;
        if (Missing.Contains(Path)) return nullptr;
        T* Asset = LoadObject<T>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Asset)
        {
            Missing.Add(Path);
            UE_LOG(LogTemp, Warning, TEXT("Deadline: missing asset %s"), Path);
        }
        return Asset;
    }

    inline UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, const TCHAR* Path)
    {
        UStaticMesh* Mesh = LoadOptional<UStaticMesh>(Path);
        if (!Owner || !Parent || !Mesh) return nullptr;
        UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner);
        Component->SetStaticMesh(Mesh);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetupAttachment(Parent);
        Component->RegisterComponent();
        return Component;
    }

    inline constexpr TCHAR EngineSphere[] = TEXT("/Engine/BasicShapes/Sphere.Sphere");
    inline constexpr TCHAR EngineCube[] = TEXT("/Engine/BasicShapes/Cube.Cube");
    inline constexpr double SoundSpeed = 340;  // m/s
}
