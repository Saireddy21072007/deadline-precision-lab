#include "DeadlineFlow.h"
#include "DeadlineAudio.h"
#include "DeadlineCharacter.h"
#include "DeadlineController.h"
#include "DeadlineEnvironment.h"
#include "DeadlineSave.h"
#include "DeadlineTarget.h"
#include "DeadlineTrajectory.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/App.h"
#include <cmath>
#include <string>

#define LOCTEXT_NAMESPACE "DeadlineStations"

namespace DeadlineCatalogue
{
    struct FPoint
    {
        const TCHAR* Id;
        dl::Vec3 Face;
        double Ground;
    };

    static const FPoint Layout[] = {
#include "StationLayout.inl"
    };

    static FPoint Point(const TCHAR* Id)
    {
        for (const FPoint& P : Layout)
        {
            if (FCString::Strcmp(P.Id, Id) == 0) return P;
        }
        checkf(false, TEXT("Unknown station point %s"), Id);
        return Layout[0];
    }

    // The face looks back at the deck: its normal is the horizontal direction away from the player.
    static dl::TargetFace FaceAt(dl::Vec3 Position, double HalfSize, dl::TargetShape Shape)
    {
        const dl::Vec3 Away = dl::Vec3{Position.X, Position.Y, 0}.Normalized();
        dl::TargetFace Face;
        Face.Anchor = Position;
        Face.Right = {-Away.Y, Away.X, 0};
        Face.Up = {0, 0, 1};
        Face.HalfSize = HalfSize;
        Face.Shape = Shape;
        return Face;
    }

    static FDeadlineTargetSpec Plate(const TCHAR* Id, double HalfSize, dl::TargetShape Shape = dl::TargetShape::Circle)
    {
        FDeadlineTargetSpec Spec;
        Spec.Model = Shape == dl::TargetShape::Square ? EDeadlineTarget::Geometric : EDeadlineTarget::Plate;
        Spec.Face = FaceAt(Point(Id).Face, HalfSize, Shape);
        return Spec;
    }

    // Robot layout heights are ground heights. The face is the torso sensor disc.
    static FDeadlineTargetSpec Robot(const TCHAR* Id)
    {
        constexpr double Scale = 1;
        const FPoint P = Point(Id);
        const dl::Vec3 Away = dl::Vec3{P.Face.X, P.Face.Y, 0}.Normalized();
        dl::Vec3 Centre = dl::Vec3{P.Face.X, P.Face.Y, P.Ground + Scale * (0.90 + 0.37)} - Away * (Scale * 0.167);
        FDeadlineTargetSpec Spec;
        Spec.Model = EDeadlineTarget::Robot;
        // Orientation comes from the robot's position so the disc and the body stay parallel.
        Spec.Face = FaceAt(P.Face, Scale * 0.15, dl::TargetShape::Circle);
        Spec.Face.Anchor = Centre;
        return Spec;
    }

    static FDeadlineTargetSpec Moving(FDeadlineTargetSpec Spec, dl::MotionKind Kind, double Amplitude, double Speed, double Pause = 1)
    {
        Spec.Face.Motion.Kind = Kind;
        Spec.Face.Motion.Axis = Spec.Face.Right;
        Spec.Face.Motion.Amplitude = Amplitude;
        Spec.Face.Motion.Speed = Speed;
        Spec.Face.Motion.Pause = Pause;
        return Spec;
    }

    static dl::WindZone Zone(const TCHAR* Id, double Along, double Radius, double SpeedScale, double Turn)
    {
        const dl::Vec3 P = Point(Id).Face;
        // Radius is a share of the range, so zones keep their effect wherever the layout puts a station.
        const double Range = std::sqrt(P.X * P.X + P.Y * P.Y);
        return {{P.X * Along, P.Y * Along, P.Z}, Range * Radius, SpeedScale, Turn};
    }

    static TArray<FDeadlineStation> Build()
    {
        TArray<FDeadlineStation> All;
        auto Add = [&All](const TCHAR* Id, const FText& Title, EDeadlineMode Mode, const FDeadlineTargetSpec& Target,
            double WindSpeed, double Heading, dl::WeatherKind Weather, double Hour) -> FDeadlineStation&
        {
            FDeadlineStation S;
            S.Id = FName(Id);
            S.Title = Title;
            S.Mode = Mode;
            S.Target = Target;
            S.Wind.Settings = {WindSpeed, Heading, 0.25, 0.1, static_cast<std::uint32_t>(All.Num() + 1)};
            S.Weather = Weather;
            S.Hour = Hour;
            return All[All.Add(S)];
        };
        auto Limit = [](FDeadlineStation& S, int32 Shots, int32 Pass) { S.ShotLimit = Shots; S.PassMean = Pass; };

        using dl::MotionKind;
        using dl::TargetShape;
        using dl::WeatherKind;
        const EDeadlineMode Free = EDeadlineMode::FreePractice;
        const EDeadlineMode Precision = EDeadlineMode::PrecisionChallenge;
        const EDeadlineMode Lab = EDeadlineMode::MovingTargetLab;
        const EDeadlineMode Field = EDeadlineMode::EnvironmentalChallenge;

        Add(TEXT("free_meadow"), LOCTEXT("free_meadow", "Meadow plate"), Free, Plate(TEXT("near_plate"), 0.15), 2, 90, WeatherKind::Clear, 10);
        Add(TEXT("free_square"), LOCTEXT("free_square", "Square field"), Free, Plate(TEXT("mid_square"), 0.25, TargetShape::Square), 3, 260, WeatherKind::Cloudy, 13);
        Add(TEXT("free_robot"), LOCTEXT("free_robot", "Robot trainer"), Free, Robot(TEXT("robot_a")), 2.5, 70, WeatherKind::Clear, 18.5);
        Add(TEXT("free_ridge"), LOCTEXT("free_ridge", "Ridge gap"), Free, Plate(TEXT("ridge_plate"), 0.4), 5, 90, WeatherKind::Clear, 8)
            .Wind.Zones.push_back(Zone(TEXT("ridge_plate"), 0.65, 0.3, 1.5, 25));

        {
            FDeadlineStation& S = Add(TEXT("precision_1"), LOCTEXT("precision_1", "Precision I: sheltered hollow"), Precision,
                Plate(TEXT("near_ring"), 0.12), 2, 90, WeatherKind::Clear, 10);
            S.Wind.Zones.push_back(Zone(TEXT("near_ring"), 0.8, 0.5, 0.35, -10));
            Limit(S, 5, 55);
        }
        Limit(Add(TEXT("precision_2"), LOCTEXT("precision_2", "Precision II: square plate"), Precision,
            Plate(TEXT("mid_square"), 0.16, TargetShape::Square), 2.5, 270, WeatherKind::Clear, 11), 5, 50);
        Limit(Add(TEXT("precision_3"), LOCTEXT("precision_3", "Precision III: far plate"), Precision,
            Plate(TEXT("far_plate"), 0.24), 3, 90, WeatherKind::Cloudy, 15), 5, 45);
        Limit(Add(TEXT("precision_4"), LOCTEXT("precision_4", "Precision IV: long plate"), Precision,
            Plate(TEXT("long_plate"), 0.35), 3, 250, WeatherKind::Clear, 16), 5, 40);

        Add(TEXT("move_shuttle"), LOCTEXT("move_shuttle", "Shuttle plate"), Lab,
            Moving(Plate(TEXT("mid_shuttle"), 0.3), MotionKind::Shuttle, 4, 2), 2, 90, WeatherKind::Clear, 10);
        Add(TEXT("move_sway"), LOCTEXT("move_sway", "Swaying ring"), Lab,
            Moving(Plate(TEXT("near_ring"), 0.2), MotionKind::Sway, 3, 3), 1.5, 270, WeatherKind::Clear, 12);
        Add(TEXT("move_stopgo"), LOCTEXT("move_stopgo", "Stop-and-go square"), Lab,
            Moving(Plate(TEXT("mid_square"), 0.25, TargetShape::Square), MotionKind::StopAndGo, 5, 4, 1.5), 2, 90, WeatherKind::Cloudy, 14);
        Add(TEXT("move_robot"), LOCTEXT("move_robot", "Rolling robot"), Lab,
            Moving(Robot(TEXT("robot_b")), MotionKind::Shuttle, 5, 1.5), 2, 100, WeatherKind::Clear, 17);

        {
            FDeadlineStation& S = Add(TEXT("env_gust"), LOCTEXT("env_gust", "Gusty ridge"), Field,
                Plate(TEXT("ridge_plate"), 0.4), 7, 95, WeatherKind::Cloudy, 14);
            S.Wind.Settings.GustFraction = 0.6;
            S.Wind.Settings.Turbulence = 0.25;
            S.Wind.Zones.push_back(Zone(TEXT("ridge_plate"), 0.65, 0.3, 1.3, 30));
            Limit(S, 5, 40);
        }
        // Fog and rain use the nearer stations so the plate stays visible.
        Limit(Add(TEXT("env_fog"), LOCTEXT("env_fog", "Morning fog"), Field,
            Plate(TEXT("near_ring"), 0.2), 3, 80, WeatherKind::Fog, 7), 5, 45);
        Limit(Add(TEXT("env_rain"), LOCTEXT("env_rain", "Heavy rain"), Field,
            Plate(TEXT("mid_shuttle"), 0.3), 4.5, 110, WeatherKind::HeavyRain, 16), 5, 40);

        {
            FDeadlineStation& S = Add(TEXT("course_circuit"), LOCTEXT("course_circuit", "Timed circuit"), Precision,
                Plate(TEXT("near_plate"), 0.15), 3, 90, WeatherKind::Clear, 11);
            S.Course.Add(Plate(TEXT("mid_square"), 0.22, TargetShape::Square));
            S.Course.Add(Robot(TEXT("robot_a")));
            S.Course.Add(Plate(TEXT("far_ring"), 0.38));
            S.TimeLimit = 120;
            Limit(S, 8, 45);
        }

        Add(TEXT("training_first"), LOCTEXT("training_first", "Gentle training"), EDeadlineMode::TrainingAcademy,
            Plate(TEXT("near_plate"), 0.25), 0, 90, WeatherKind::Clear, 10);
        return All;
    }
}

#undef LOCTEXT_NAMESPACE

ADeadlineFlow::ADeadlineFlow()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ADeadlineCharacter::StaticClass();
    PlayerControllerClass = ADeadlineController::StaticClass();
}

const TArray<FDeadlineStation>& ADeadlineFlow::Stations()
{
    static const TArray<FDeadlineStation> All = DeadlineCatalogue::Build();
    return All;
}

void ADeadlineFlow::BeginPlay()
{
    Super::BeginPlay();
    Station = Stations()[0];
    Weather = dl::WeatherPreset(Station.Weather);
    UpdateConditions();

    UWorld* World = GetWorld();
    Profile = UDeadlineSave::Load();
    Audio = World->SpawnActor<ADeadlineAudio>();
    Trajectory = World->SpawnActor<ADeadlineTrajectory>();
    for (TActorIterator<ADeadlineEnvironment> It(World); It; ++It)
    {
        Environment = *It;
        break;
    }
    if (!Environment) Environment = World->SpawnActor<ADeadlineEnvironment>();
}

void ADeadlineFlow::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // Unscaled frame time: the session clock ignores time dilation.
    const double Step = FMath::Clamp(FApp::GetDeltaTime(), 0.0, 0.1);

    if (!bPaused)
    {
        if (Phase != EDeadlinePhase::Results && Phase != EDeadlinePhase::Replay) Clock += Step;
        if (ImpactAge >= 0 && (Phase == EDeadlinePhase::Ready || Phase == EDeadlinePhase::Results)) ImpactAge += Step;
        if (Phase == EDeadlinePhase::Replay && LastShot.IsSet())
        {
            ReplaySeconds = FMath::Clamp(ReplaySeconds + Step * ReplayRate, 0.0, LastShot->Result.FlightTime);
            // Effects play at the replay rate once the cursor reaches the impact.
            if (ReplaySeconds < LastShot->Result.FlightTime) ImpactAge = -1;
            else ImpactAge = FMath::Max(ImpactAge, 0.0) + Step * FMath::Max(ReplayRate, 0.0);
        }
    }

    UpdateConditions();

    if (!bPaused && Phase == EDeadlinePhase::Flight && LastShot.IsSet()
        && Clock >= LastShot->Input.WorldTime + LastShot->Result.FlightTime)
    {
        FinishFlight();
    }
    else if (!bPaused && Phase == EDeadlinePhase::Ready && Station.TimeLimit > 0 && Clock >= Station.TimeLimit)
    {
        Clock = Station.TimeLimit;
        CompleteSession();
        if (Profile) Profile->Store();
        if (LastShot.IsSet()) Phase = EDeadlinePhase::Results;
        else ReturnToMenu();
    }

    UpdatePresentation();
}

void ADeadlineFlow::UpdateConditions()
{
    if (Phase == EDeadlinePhase::Replay && LastShot.IsSet())
    {
        Weather = LastShot->Weather;
        Wind = LastShot->Wind;
        return;
    }
    // Conditions are held from launch until the player is ready again.
    if (Phase != EDeadlinePhase::Ready && Phase != EDeadlinePhase::Menu) return;

    const dl::WeatherState Target = dl::WeatherPreset(Station.Weather);
    if (BlendDuration > 0 && Clock < BlendStart + BlendDuration)
    {
        Weather = dl::BlendWeather(BlendFrom, Target, (Clock - BlendStart) / BlendDuration);
    }
    else
    {
        Weather = Target;
    }
    Wind = Station.Wind;
    Wind.Settings.Speed = dl::Clamp(Wind.Settings.Speed * Weather.WindScale, 0, 10);
    Wind.Settings.GustFraction = dl::Clamp(Wind.Settings.GustFraction * Weather.GustScale, 0, 1);
}

void ADeadlineFlow::UpdatePresentation()
{
    const double Time = DisplayTime();
    const bool bReview = Phase == EDeadlinePhase::Results || Phase == EDeadlinePhase::Replay;
    const bool bShowShot = LastShot.IsSet() && (bReview || Phase == EDeadlinePhase::Flight);
    const int32 Shown = bShowShot ? ShotTarget : ActiveIndex();

    for (int32 Index = 0; Index < Targets.Num(); ++Index)
    {
        ADeadlineTarget* Target = Targets[Index];
        if (!Target) continue;
        // A course shows one target at a time, so there is never doubt about which one counts.
        Target->SetActorHiddenInGame(Index != Shown);
        const bool bLit = bReview && LastShot.IsSet() && LastShot->Result.Hit && Index == ShotTarget
            && (Phase == EDeadlinePhase::Results || ReplaySeconds >= LastShot->Result.FlightTime);
        Target->SwingAge = LastShot.IsSet() && LastShot->Result.Hit && Index == ShotTarget ? ImpactAge : -1;
        Target->Present(Time, bLit);
    }

    if (Trajectory)
    {
        if (bShowShot)
        {
            const double Seconds = FMath::Clamp(Time - LastShot->Input.WorldTime, 0.0, LastShot->Result.FlightTime);
            Trajectory->Present(*LastShot, Seconds, bReview);
        }
        else
        {
            Trajectory->Clear();
        }
        if (LastShot.IsSet() && ImpactAt.IsSet()) Trajectory->ShowImpact(*LastShot, ImpactAt.GetValue(), ImpactAge - ImpactDelay);
    }

    const double Hour = Phase == EDeadlinePhase::Replay && LastShot.IsSet() ? LastShot->Hour : Station.Hour;
    if (Environment) Environment->Present(Time, Hour, Weather, Wind);

    if (Audio)
    {
        FVector Eye = FVector::ZeroVector;
        FRotator Look;
        if (APlayerController* Player = GetWorld()->GetFirstPlayerController()) Player->GetPlayerViewPoint(Eye, Look);
        Audio->Mix(Weather, Wind.Sample(Deadline::Spans(Eye), Time).Length(), Phase == EDeadlinePhase::Menu);
    }
}

double ADeadlineFlow::DisplayTime() const
{
    if (Phase == EDeadlinePhase::Replay && LastShot.IsSet()) return LastShot->Input.WorldTime + ReplaySeconds;
    return Clock;
}

void ADeadlineFlow::ClearSession()
{
    for (ADeadlineTarget* Target : Targets)
    {
        if (IsValid(Target)) Target->Destroy();
    }
    Targets.Reset();
    if (Trajectory) Trajectory->Clear();
    if (Audio) Audio->ResetSession();
    Marker.Reset();
    LastShot.Reset();
    ImpactAt.Reset();
    ImpactAge = -1;
    bPaused = false;
    bCompleted = false;
    ShotsTaken = 0;
    ScoreTotal = 0;
    ShotTarget = 0;
    Clock = 0;
    ReplaySeconds = 0;
    ReplayRate = 0.25;
    BlendStart = 0;
    BlendDuration = 0;
}

void ADeadlineFlow::Start(const FDeadlineStation& Setup)
{
    // Setup may alias Station (retry), which ClearSession and assignment must not disturb.
    const FDeadlineStation Next = Setup;
    ClearSession();
    Station = Next;
    Phase = EDeadlinePhase::Ready;
    UpdateConditions();

    UWorld* World = GetWorld();
    for (int32 Index = 0; Index <= Station.Course.Num(); ++Index)
    {
        if (ADeadlineTarget* Target = World->SpawnActor<ADeadlineTarget>())
        {
            Target->Configure(Index == 0 ? Station.Target : Station.Course[Index - 1]);
            Targets.Add(Target);
        }
    }

    APlayerController* Player = World->GetFirstPlayerController();
    if (Player && Player->GetPawn())
    {
        AActor* Spot = FindPlayerStart(Player);
        if (Spot && Spot->IsA<APlayerStart>())
        {
            const FRotator Facing(0, Spot->GetActorRotation().Yaw, 0);
            Player->GetPawn()->TeleportTo(Spot->GetActorLocation(), Facing);
            Player->SetControlRotation(Facing);
        }
    }
    UpdatePresentation();
}

void ADeadlineFlow::ReturnToMenu()
{
    ClearSession();
    Phase = EDeadlinePhase::Menu;
    UpdateConditions();
}

void ADeadlineFlow::SetPaused(bool bValue)
{
    bPaused = bValue && Phase != EDeadlinePhase::Menu;
}

bool ADeadlineFlow::CanEditEnvironment() const
{
    return Phase == EDeadlinePhase::Ready && Station.ShotLimit == 0 && Station.TimeLimit <= 0;
}

void ADeadlineFlow::SetWeather(dl::WeatherKind Kind, double BlendSeconds)
{
    if (!CanEditEnvironment() || Kind >= dl::WeatherKind::Count || !std::isfinite(BlendSeconds)) return;
    BlendFrom = Weather;
    BlendStart = Clock;
    BlendDuration = FMath::Max(0.0, BlendSeconds);
    Station.Weather = Kind;
    UpdateConditions();
}

void ADeadlineFlow::SetHour(double Value)
{
    if (!CanEditEnvironment() || !std::isfinite(Value)) return;
    Station.Hour = FMath::Clamp(Value, 0.0, 24.0);
}

void ADeadlineFlow::SetWind(const dl::WindSettings& Value)
{
    if (!CanEditEnvironment() || !std::isfinite(Value.Speed) || !std::isfinite(Value.HeadingDegrees)
        || !std::isfinite(Value.GustFraction) || !std::isfinite(Value.Turbulence)) return;
    Station.Wind.Settings = Value;
    Station.Wind.Settings.Speed = dl::Clamp(Value.Speed, 0, 10);
    Station.Wind.Settings.GustFraction = dl::Clamp(Value.GustFraction, 0, 1);
    Station.Wind.Settings.Turbulence = dl::Clamp(Value.Turbulence, 0, 1);
    UpdateConditions();
}

bool ADeadlineFlow::SubmitLesson(int32 Index, double Value, double Prediction)
{
    const std::vector<dl::Lesson>& Lessons = dl::Lessons();
    if (Index < 0 || Index >= static_cast<int32>(Lessons.size()) || !std::isfinite(Value) || !std::isfinite(Prediction)) return false;
    const dl::Lesson& Lesson = Lessons[Index];
    if (Value < Lesson.Lab.Min || Value > Lesson.Lab.Max) return false;
    if (!dl::PredictionPasses(Lesson.Lab, Value, Prediction)) return false;
    if (Profile)
    {
        Profile->Progress.CompleteModule(Lesson.Id, Lessons.size());
        Profile->Store();
    }
    return true;
}

bool ADeadlineFlow::Launch(dl::Vec3 Origin, dl::Vec3 SightDirection, double FocusSp, bool bAssist)
{
    if (bPaused || Phase != EDeadlinePhase::Ready || IsFinished()) return false;
    const dl::Vec3 Sight = SightDirection.Normalized();
    if (Sight.Length() < 0.5 || !std::isfinite(FocusSp) || FocusSp <= 0) return false;

    FDeadlineShot Shot;
    Shot.Face = ActiveTarget().Face;
    Shot.Wind = Wind;
    Shot.Weather = Weather;
    Shot.Hour = Station.Hour;
    Shot.Marker = Marker;
    Shot.Capsule.AirDensity = Weather.AirDensity;
    Shot.Input.Origin = Origin;
    Shot.Input.Direction = Sight;
    Shot.Input.WorldTime = Clock;

    const dl::Vec3 Normal = Shot.Face.Normal();
    const double Approach = Sight.Dot(Normal);
    double Distance = FocusSp;
    if (FMath::Abs(Approach) > 1e-6)
    {
        const double ToPlane = (Shot.Face.CenterAt(Clock) - Origin).Dot(Normal) / Approach;
        if (ToPlane > 0) Distance = ToPlane;
    }
    Shot.AimPoint = Origin + Sight * Distance;

    if (bAssist && !dl::ArcAssist(Shot.Capsule, Origin, Origin + Sight * FocusSp, Shot.Input.Direction)) return false;

    Shot.Result = dl::Simulate(Shot.Capsule, Shot.Wind, Shot.Face, Shot.Input);
    const bool bPredicted = Shot.Marker.IsSet();
    const dl::FacePoint Predicted = bPredicted ? *Shot.Marker : dl::FacePoint{};
    Shot.Score = dl::ScoreShot(Shot.Face, Shot.Result, bPredicted, Predicted);
    Shot.Review = dl::ReviewShot(Shot.Capsule, Shot.Wind, Shot.Face, Shot.Input, Shot.Result, Shot.AimPoint, bPredicted, Predicted);

    ShotTarget = ActiveIndex();
    LastShot = MoveTemp(Shot);
    ImpactAt.Reset();
    ImpactAge = -1;
    Phase = EDeadlinePhase::Flight;
    if (Audio)
    {
        Audio->Play(TEXT("Launch"), EDeadlineBus::Gameplay, {}, 3);
        Audio->Play(TEXT("LaunchTail"), EDeadlineBus::Gameplay);
    }
    return true;
}

void ADeadlineFlow::FinishFlight()
{
    if (Phase != EDeadlinePhase::Flight || !LastShot.IsSet()) return;
    const FDeadlineShot& Shot = *LastShot;
    Clock = Shot.Input.WorldTime + Shot.Result.FlightTime;
    BlendStart += Shot.Result.FlightTime;
    Phase = EDeadlinePhase::Results;

    dl::ShotFacts Facts;
    Facts.Score = Shot.Score;
    Facts.Hit = Shot.Result.Hit;
    Facts.Predicted = Shot.Marker.IsSet();
    Facts.TargetMoving = Shot.Face.Motion.Kind != dl::MotionKind::Stationary;
    for (const dl::Contribution& Cause : Shot.Review.Causes)
    {
        if (Cause.What == dl::Cause::Wind) Facts.WindShift = Cause.Shift.Distance();
    }

    ++ShotsTaken;
    ScoreTotal += Shot.Score.Accuracy;
    if (Profile) Profile->Progress.RecordShot(Facts);
    if (IsFinished()) CompleteSession();
    if (Profile) Profile->Store();

    ImpactAge = 0;
    ImpactDelay = 0;
    ImpactAt.Reset();
    if (Shot.Result.Hit)
    {
        ImpactAt = Deadline::World(Shot.Result.ImpactPosition);
    }
    else if (Shot.Result.Path.size() > 1)
    {
        // The core ignores scenery, so follow a missed bullet on to whatever ground it meets.
        const dl::Vec3 Velocity = Shot.Result.Path.back().Velocity.Normalized();
        const FVector From = Deadline::World(Shot.Result.ImpactPosition);
        FHitResult Ground;
        if (GetWorld()->LineTraceSingleByChannel(Ground, From, From + FVector(Velocity.X, Velocity.Y, Velocity.Z) * 200000, ECC_Visibility))
        {
            ImpactAt = Ground.ImpactPoint;
            ImpactDelay = FVector::Dist(From, Ground.ImpactPoint) / 100 / FMath::Max(1.0, Shot.Result.Path.back().Velocity.Length());
        }
    }

    if (Audio && ImpactAt.IsSet())
    {
        if (Shot.Result.Hit)
        {
            const FName Cue = Shot.Face.HalfSize >= 0.25 ? FName(TEXT("Steel_Large")) : FName(TEXT("Steel_Small"));
            Audio->Play(Cue, EDeadlineBus::Gameplay, ImpactAt, 3);
            if (Shot.Score.Ring == 5) Audio->Play(TEXT("RingChime"), EDeadlineBus::Interface);
        }
        else
        {
            Audio->Play(TEXT("Dirt"), EDeadlineBus::Gameplay, ImpactAt, 3, static_cast<float>(ImpactDelay));
        }
    }
}

void ADeadlineFlow::CompleteSession()
{
    if (bCompleted || (Station.ShotLimit <= 0 && Station.TimeLimit <= 0)) return;
    bCompleted = true;
    if (!Profile) return;
    // Unused shots count as zero, so one good shot cannot pass a whole course.
    const int32 Mean = Station.ShotLimit > 0 ? ScoreTotal / Station.ShotLimit : MeanScore();
    const bool bPassed = ShotsTaken > 0 && Mean >= Station.PassMean;
    const std::string Id(TCHAR_TO_UTF8(*Station.Id.ToString()));
    Profile->Progress.CompleteChallenge(Id, Mean, bPassed);

    FDeadlineHistory Entry;
    Entry.Station = Station.Id;
    Entry.Score = Mean;
    Entry.bPassed = bPassed;
    Entry.Utc = FDateTime::UtcNow();
    Profile->History.Add(Entry);
    if (Profile->History.Num() > 100) Profile->History.RemoveAt(0, Profile->History.Num() - 100);
}

void ADeadlineFlow::ContinueSession()
{
    if (Phase != EDeadlinePhase::Results) return;
    if (IsFinished())
    {
        ReturnToMenu();
        return;
    }
    Phase = EDeadlinePhase::Ready;
    ImpactAge = 100;  // settled, so sparks do not hang in the air at the next target
    Marker.Reset();
    UpdateConditions();
    UpdatePresentation();
}

void ADeadlineFlow::BeginReplay()
{
    if (Phase != EDeadlinePhase::Results || !LastShot.IsSet()) return;
    Phase = EDeadlinePhase::Replay;
    ReplaySeconds = 0;
    ReplayRate = 0.25;
    ImpactAge = -1;
}

void ADeadlineFlow::Scrub(double Seconds)
{
    if (Phase != EDeadlinePhase::Replay || !LastShot.IsSet() || !std::isfinite(Seconds)) return;
    ReplaySeconds = FMath::Clamp(Seconds, 0.0, LastShot->Result.FlightTime);
}

void ADeadlineFlow::SetReplayRate(double Rate)
{
    if (std::isfinite(Rate)) ReplayRate = FMath::Clamp(Rate, -4.0, 4.0);
}

void ADeadlineFlow::EndReplay()
{
    if (Phase != EDeadlinePhase::Replay) return;
    Phase = EDeadlinePhase::Results;
    ImpactAge = 100;  // already settled
}
