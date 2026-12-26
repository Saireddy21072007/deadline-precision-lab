#pragma once
#include "CoreMinimal.h"
#include "DLAcademy.h"
#include "DLProgress.h"
#include "DeadlineTypes.generated.h"

UENUM()
enum class EDeadlineMode : uint8 { TrainingAcademy, FreePractice, PrecisionChallenge, MovingTargetLab, EnvironmentalChallenge };

UENUM()
enum class EDeadlinePhase : uint8 { Menu, Lesson, Ready, Flight, Results, Replay };

UENUM()
enum class EDeadlineTarget : uint8 { Plate, Geometric, Robot };

UENUM()
enum class EDeadlineBus : uint8 { Master, Environment, Gameplay, Music, Interface };

UENUM()
enum class EDeadlineHud : uint8 { Full, Minimal };

namespace Deadline
{
    inline FVector World(dl::Vec3 P) { return FVector(P.X, P.Y, P.Z) * 100.; }
    inline dl::Vec3 Spans(FVector P) { return {P.X / 100., P.Y / 100., P.Z / 100.}; }
}

struct FDeadlineTargetSpec
{
    EDeadlineTarget Model = EDeadlineTarget::Plate;
    dl::TargetFace Face;
    bool bShowRings = true;
    bool bSensor = true;
};

struct FDeadlineStation
{
    FName Id;
    FText Title;
    EDeadlineMode Mode = EDeadlineMode::FreePractice;
    FDeadlineTargetSpec Target;
    dl::WindField Wind;
    dl::WeatherKind Weather = dl::WeatherKind::Clear;
    double Hour = 10;
    int32 ShotLimit = 0;
    int32 PassMean = 0;
    // Further targets for multi-target runs. Attempt N aims at entry N modulo (1 + Course.Num()).
    TArray<FDeadlineTargetSpec> Course;
    // Session seconds allowed before the run ends; 0 means untimed.
    double TimeLimit = 0;
};

struct FDeadlineShot
{
    dl::ShotInput Input;
    dl::ProjectileSettings Capsule;
    dl::WindField Wind;
    dl::WeatherState Weather;
    double Hour = 0;
    dl::TargetFace Face;
    dl::Vec3 AimPoint;
    TOptional<dl::FacePoint> Marker;
    dl::ShotResult Result;
    dl::ShotScore Score;
    dl::ShotReview Review;
};

USTRUCT()
struct DEADLINE_API FDeadlineHistory
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FName Station;
    UPROPERTY(SaveGame) int32 Score = 0;
    UPROPERTY(SaveGame) bool bPassed = false;
    UPROPERTY(SaveGame) FDateTime Utc;
};
