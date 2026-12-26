#include "DeadlineTrajectory.h"
#include "DeadlineAssets.h"
#include "DeadlineLoad.h"
#include "DeadlineStyle.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ADeadlineTrajectory::ADeadlineTrajectory()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Glint = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glint"));
    Trail = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Trail"));
    Prediction = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Prediction"));
    ActualPoint = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ActualPoint"));
    Sparks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
    Grains = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Grains"));
    UStaticMeshComponent* All[] = {Glint, Trail, Prediction, ActualPoint, Sparks, Grains};
    for (UStaticMeshComponent* Part : All)
    {
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetVisibility(false);
    }
}

void ADeadlineTrajectory::BeginPlay()
{
    Super::BeginPlay();
    UStaticMesh* Sphere = DeadlinePrivate::LoadOptional<UStaticMesh>(DeadlinePrivate::EngineSphere);
    UStaticMesh* Cube = DeadlinePrivate::LoadOptional<UStaticMesh>(DeadlinePrivate::EngineCube);
    Glint->SetStaticMesh(Sphere);
    Trail->SetStaticMesh(Cube);
    ActualPoint->SetStaticMesh(Sphere);
    Sparks->SetStaticMesh(Cube);
    Grains->SetStaticMesh(Sphere);
    // Prediction is a diamond so it differs in shape as well as colour.
    Prediction->SetStaticMesh(Cube);

    UMaterialInterface* Material = DeadlinePrivate::LoadOptional<UMaterialInterface>(DeadlineAssets::M_Glint);
    if (!Material) return;
    auto Tint = [this, Material](UStaticMeshComponent* Part, const FLinearColor& Colour, float Intensity)
    {
        UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Material, this);
        Instance->SetVectorParameterValue(TEXT("Tint"), Colour);
        Instance->SetScalarParameterValue(TEXT("Intensity"), Intensity);
        Part->SetMaterial(0, Instance);
    };
    Tint(Glint, FLinearColor(1.f, 0.45f, 0.15f), 20);
    Tint(Trail, FLinearColor(0.75f, 0.78f, 0.82f), 0.7f);
    Tint(Sparks, FLinearColor(1.f, 0.6f, 0.2f), 18);
    Tint(Grains, FLinearColor(0.35f, 0.28f, 0.2f), 0.5f);
    Tint(ActualPoint, DeadlineStyle::Actual, 4);
    Tint(Prediction, DeadlineStyle::Predicted, 4);
}

void ADeadlineTrajectory::Present(const FDeadlineShot& Shot, double Seconds, bool bCompare)
{
    const std::vector<dl::TrajectoryPoint>& Path = Shot.Result.Path;
    if (Path.empty())
    {
        Clear();
        return;
    }
    FVector Eye = Deadline::World(Shot.Input.Origin);
    FRotator Look;
    if (APlayerController* Player = GetWorld()->GetFirstPlayerController()) Player->GetPlayerViewPoint(Eye, Look);
    // Grow with distance so small markers stay visible down range. Engine shapes are 100 uu wide.
    auto Size = [&Eye](const FVector& At, double Minimum, double PerUnit)
    {
        return FMath::Max(Minimum, FVector::Dist(Eye, At) * PerUnit / 100.0);
    };

    Trail->ClearInstances();
    auto Segment = [&](const dl::Vec3& From, const dl::Vec3& To, double Age)
    {
        // Leave the first metres clear so the vapour does not cover the view.
        if ((From - Shot.Input.Origin).Length() < 6) return;
        const FVector A = Deadline::World(From), B = Deadline::World(To);
        const FVector Along = B - A;
        const double Length = Along.Size();
        // Vapour thins with age; a faint line remains for review.
        const double Fade = FMath::Max(1 - Age / 0.5, bCompare ? 0.3 : 0.0);
        if (Length < 1 || Fade <= 0) return;
        const double Width = Size(A, 0.008, 0.00018) * Fade;
        Trail->AddInstance(FTransform(Along.Rotation(), (A + B) * 0.5, FVector(Length / 100, Width, Width)));
    };

    dl::Vec3 Position = Path.front().Position;
    for (std::size_t Index = 1; Index < Path.size(); ++Index)
    {
        const dl::TrajectoryPoint& Previous = Path[Index - 1];
        const dl::TrajectoryPoint& Point = Path[Index];
        if (Point.Time <= Seconds)
        {
            Position = Point.Position;
            Segment(Previous.Position, Position, Seconds - Point.Time);
            continue;
        }
        const double Span = Point.Time - Previous.Time;
        const double Alpha = Span > 0 ? FMath::Clamp((Seconds - Previous.Time) / Span, 0.0, 1.0) : 0;
        Position = Previous.Position + (Point.Position - Previous.Position) * Alpha;
        Segment(Previous.Position, Position, 0);
        break;
    }
    Trail->SetVisibility(true);

    const FVector Head = Deadline::World(Position);
    Glint->SetWorldLocation(Head);
    Glint->SetWorldScale3D(FVector(Size(Head, 0.025, 0.0006)));
    Glint->SetVisibility(Seconds > 0.005 && Seconds < Shot.Result.FlightTime);

    const bool bCrossed = bCompare && Shot.Result.ReachedFace;
    ActualPoint->SetVisibility(bCrossed);
    Prediction->SetVisibility(bCrossed && Shot.Marker.IsSet());
    if (!bCrossed) return;

    const FVector Actual = Deadline::World(Shot.Result.ImpactPosition);
    ActualPoint->SetWorldLocation(Actual);
    ActualPoint->SetWorldScale3D(FVector(Size(Actual, 0.04, 0.0007)));
    if (Shot.Marker.IsSet())
    {
        // Both points are drawn where the target was at the moment of crossing.
        const dl::Vec3 Normal = Shot.Face.Normal();
        const dl::Vec3 Centre = Shot.Face.CenterAt(Shot.Input.WorldTime + Shot.Result.FlightTime);
        const FVector At = Deadline::World(Centre + Shot.Face.Right * Shot.Marker->Right + Shot.Face.Up * Shot.Marker->Up
            - Normal * 0.05);
        const FVector Facing(Normal.X, Normal.Y, Normal.Z);
        Prediction->SetWorldLocation(At);
        Prediction->SetWorldRotation(FQuat(Facing, UE_DOUBLE_PI / 4) * Facing.Rotation().Quaternion());
        Prediction->SetWorldScale3D(FVector(Size(At, 0.04, 0.0007)));
    }
}

void ADeadlineTrajectory::ShowImpact(const FDeadlineShot& Shot, const FVector& At, double Age)
{
    Sparks->ClearInstances();
    Grains->ClearInstances();
    const bool bSteel = Shot.Result.Hit;
    const double Life = bSteel ? 0.9 : 1.6;
    if (Age < 0 || Age > Life)
    {
        Sparks->SetVisibility(false);
        Grains->SetVisibility(false);
        return;
    }
    // Debris leaves a plate back toward the shooter, and rises from the ground.
    const dl::Vec3 Normal = Shot.Face.Normal();
    const FVector Out = bSteel ? -FVector(Normal.X, Normal.Y, Normal.Z) : FVector::UpVector;
    auto Burst = [&](UInstancedStaticMeshComponent* Pool, int32 Count, uint32 Seed, double Speed, double Fall,
        double Duration, const FVector& Scale)
    {
        Pool->SetVisibility(Age < Duration);
        if (Age >= Duration) return;
        const double Fade = 1 - Age / Duration;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FVector Scatter(dl::HashUnit(Index, Seed) * 2 - 1, dl::HashUnit(Index, Seed + 1) * 2 - 1,
                dl::HashUnit(Index, Seed + 2) * 2 - 1);
            const FVector Velocity = (Out * 0.7 + Scatter).GetSafeNormal() * Speed * (0.4 + dl::HashUnit(Index, Seed + 3));
            const FVector Gravity(0, 0, -981 * Fall);
            const FVector Position = At + Velocity * Age + Gravity * (0.5 * Age * Age);
            Pool->AddInstance(FTransform((Velocity + Gravity * Age).Rotation(), Position, Scale * Fade));
        }
    };
    if (bSteel)
    {
        Burst(Sparks, 28, 401, 900, 1, 0.35, FVector(0.09, 0.006, 0.006));
        Burst(Grains, 20, 501, 120, 0.15, Life, FVector(0.03));
    }
    else
    {
        Sparks->SetVisibility(false);
        Burst(Grains, 60, 601, 280, 0.35, Life, FVector(0.09));
    }
}

void ADeadlineTrajectory::Clear()
{
    Glint->SetVisibility(false);
    Trail->SetVisibility(false);
    Trail->ClearInstances();
    Prediction->SetVisibility(false);
    ActualPoint->SetVisibility(false);
    Sparks->SetVisibility(false);
    Grains->SetVisibility(false);
}
