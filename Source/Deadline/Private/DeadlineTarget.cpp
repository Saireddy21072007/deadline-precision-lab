#include "DeadlineTarget.h"
#include "DeadlineAssets.h"
#include "DeadlineLoad.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace DeadlineRobot
{
    // Offsets of the unscaled robot, in metres: disc radius, disc height above ground, disc depth, waist, neck above waist.
    constexpr double DiscRadius = 0.15;
    constexpr double DiscHeight = 1.27;
    constexpr double DiscDepth = 0.167;
    constexpr double Waist = 0.90;
    constexpr double Neck = 0.70;
}

ADeadlineTarget::ADeadlineTarget()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADeadlineTarget::Configure(const FDeadlineTargetSpec& Spec)
{
    Setup = Spec;
    for (UStaticMeshComponent* Part : Parts)
    {
        if (Part) Part->DestroyComponent();
    }
    for (UStaticMeshComponent* Rail : Rails)
    {
        if (Rail) Rail->DestroyComponent();
    }
    Parts.Reset();
    Rails.Reset();
    FaceMaterial = nullptr;
    Plate = nullptr;

    const dl::TargetFace& Face = Setup.Face;
    const dl::Vec3 Away = Face.Normal();
    // Local +X points away from the player, +Y is the face's Right.
    SetActorLocationAndRotation(Deadline::World(Face.Anchor), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Away.Y, Away.X)), 0));

    auto Add = [this](const TCHAR* Path, const FVector& Location, const FVector& Scale) -> UStaticMeshComponent*
    {
        UStaticMeshComponent* Part = DeadlinePrivate::AddMesh(this, RootComponent, Path);
        if (!Part) return nullptr;
        Part->SetRelativeLocation(Location);
        Part->SetRelativeScale3D(Scale);
        Parts.Add(Part);
        return Part;
    };

    const double Diameter = Face.HalfSize * 2;
    const bool bSquare = Face.Shape == dl::TargetShape::Square;
    const bool bRobot = Setup.Model == EDeadlineTarget::Robot;
    const double RobotScale = Face.HalfSize / DeadlineRobot::DiscRadius;
    UMaterialInterface* Material = DeadlinePrivate::LoadOptional<UMaterialInterface>(DeadlineAssets::M_Target);

    UStaticMeshComponent* Surface = nullptr;
    if (bRobot)
    {
        const double Depth = DeadlineRobot::DiscDepth * RobotScale * 100;
        const double Ground = -DeadlineRobot::DiscHeight * RobotScale * 100;
        const double WaistZ = Ground + DeadlineRobot::Waist * RobotScale * 100;
        const FVector Scale(RobotScale);
        Add(DeadlineAssets::SM_Robot_Base, FVector(Depth, 0, Ground), Scale);
        Add(DeadlineAssets::SM_Robot_Torso, FVector(Depth, 0, WaistZ), Scale);
        Add(DeadlineAssets::SM_Robot_Head, FVector(Depth, 0, WaistZ + DeadlineRobot::Neck * RobotScale * 100), Scale);
        // A thin disc over the torso sensor carries the rings and hit light. Without the
        // material it would only hide the modelled sensor.
        if (Material) Surface = Add(DeadlineAssets::SM_Plate_Round, FVector(-0.1, 0, 0), FVector(0.05, Diameter, Diameter));
    }
    else
    {
        Surface = Add(bSquare ? DeadlineAssets::SM_Plate_Square : DeadlineAssets::SM_Plate_Round,
            FVector::ZeroVector, FVector(1, Diameter, Diameter));
        Plate = Surface;
        const UStaticMeshComponent* Stand = Add(DeadlineAssets::SM_TargetStand, FVector::ZeroVector, FVector(Diameter));

        // The stand scales with the plate, so small plates need leg extensions down to the ground.
        const FVector Centre = GetActorLocation();
        const double Reach = 4 * Diameter * 100;
        FHitResult Ground;
        if (Stand && GetWorld()->LineTraceSingleByChannel(Ground, Centre, Centre - FVector(0, 0, 100000), ECC_Visibility))
        {
            const double Gap = Centre.Z - Ground.ImpactPoint.Z + 30 - Reach;
            for (double Side : {-1.0, 1.0})
            {
                if (Gap <= 0) break;
                Add(DeadlinePrivate::EngineCube, FVector(16 * Diameter, Side * 46 * Diameter, -Reach - Gap * 0.5),
                    FVector(0.05, 0.05, Gap / 100));
            }
        }
    }

    if (Surface && Material)
    {
        FaceMaterial = UMaterialInstanceDynamic::Create(Material, this);
        FaceMaterial->SetScalarParameterValue(TEXT("Square"), bSquare ? 1.f : 0.f);
        FaceMaterial->SetScalarParameterValue(TEXT("ShowRings"), Setup.bShowRings ? 1.f : 0.f);
        FaceMaterial->SetScalarParameterValue(TEXT("Sensor"), 0.f);
        Surface->SetMaterial(0, FaceMaterial);
    }

    const dl::TargetMotion& Motion = Face.Motion;
    if (Motion.Kind == dl::MotionKind::Stationary || Motion.Amplitude <= 0) return;

    const dl::Vec3 Axis = Motion.Axis.Normalized();
    const double RailYaw = FMath::RadiansToDegrees(FMath::Atan2(Axis.Y, Axis.X)) - 90;
    const double Behind = bRobot ? DeadlineRobot::DiscDepth * RobotScale : 0.13 * Diameter;
    const double Drop = bRobot ? DeadlineRobot::DiscHeight * RobotScale + 0.03 : Diameter;
    const double Length = 2 * Motion.Amplitude + 2;
    const int32 Pieces = FMath::CeilToInt(static_cast<float>(Length));
    for (int32 Index = 0; Index < Pieces; ++Index)
    {
        UStaticMeshComponent* Rail = DeadlinePrivate::AddMesh(this, RootComponent, DeadlineAssets::SM_Rail);
        if (!Rail) break;
        // Rails stay put while the actor moves.
        Rail->SetUsingAbsoluteLocation(true);
        Rail->SetUsingAbsoluteRotation(true);
        const dl::Vec3 At = Face.Anchor + Axis * (Index - (Pieces - 1) * 0.5) + Away * Behind - Face.Up * Drop;
        Rail->SetRelativeLocationAndRotation(Deadline::World(At), FRotator(0, RailYaw, 0));
        Rails.Add(Rail);
    }
}

void ADeadlineTarget::Present(double Time, bool bSensorLit)
{
    SetActorLocation(Deadline::World(Setup.Face.CenterAt(Time)));
    if (Plate)
    {
        // A struck plate swings back from its top edge and settles. Decorative: scoring uses the rest pose.
        const double Angle = SwingAge >= 0 && SwingAge < 4
            ? 16 * FMath::Exp(-1.6 * SwingAge) * FMath::Sin(SwingAge * 9) : 0;
        const FRotator Tilt(Angle, 0, 0);
        const FVector Hinge(0, 0, Setup.Face.HalfSize * 100);
        Plate->SetRelativeLocationAndRotation(Hinge - Tilt.RotateVector(Hinge), Tilt);
    }
    if (FaceMaterial) FaceMaterial->SetScalarParameterValue(TEXT("Sensor"), bSensorLit && Setup.bSensor ? 1.f : 0.f);
}
