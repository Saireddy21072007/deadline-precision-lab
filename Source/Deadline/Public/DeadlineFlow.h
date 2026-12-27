#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DeadlineTypes.h"
#include "DeadlineFlow.generated.h"

class ADeadlineEnvironment;
class ADeadlineAudio;
class ADeadlineTarget;
class ADeadlineTrajectory;
class UDeadlineSave;

UCLASS()
class DEADLINE_API ADeadlineFlow : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADeadlineFlow();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    static const TArray<FDeadlineStation>& Stations();
    void Start(const FDeadlineStation& Setup);
    void ReturnToMenu();
    void SetPaused(bool bValue);
    void SetWeather(dl::WeatherKind Kind, double BlendSeconds);
    void SetHour(double Value);
    void SetWind(const dl::WindSettings& Value);
    bool SubmitLesson(int32 Index, double Value, double Prediction);
    bool Launch(dl::Vec3 Origin, dl::Vec3 SightDirection, double FocusSp, bool bAssist);
    void ContinueSession();
    void BeginReplay();
    void Scrub(double Seconds);
    void SetReplayRate(double Rate);
    void EndReplay();

    EDeadlinePhase Phase = EDeadlinePhase::Menu;
    bool bPaused = false;
    FDeadlineStation Station;
    double Clock = 0;
    double ReplaySeconds = 0;
    double ReplayRate = 0.25;
    double DisplayTime() const;
    double SinceImpact() const { return ImpactAge; }
    dl::WindField Wind;
    dl::WeatherState Weather;
    TOptional<dl::FacePoint> Marker;
    TOptional<FDeadlineShot> LastShot;
    int32 ShotsTaken = 0;
    int32 ScoreTotal = 0;
    int32 ActiveIndex() const { return ShotsTaken % (1 + Station.Course.Num()); }
    const FDeadlineTargetSpec& ActiveTarget() const
    {
        const int32 Index = ActiveIndex();
        return Index == 0 ? Station.Target : Station.Course[Index - 1];
    }
    double TimeLeft() const { return Station.TimeLimit > 0 ? FMath::Max(0., Station.TimeLimit - Clock) : 0; }
    bool IsFinished() const
    {
        return (Station.ShotLimit > 0 && ShotsTaken >= Station.ShotLimit)
            || (Station.TimeLimit > 0 && Clock >= Station.TimeLimit);
    }
    int32 MeanScore() const { return ShotsTaken ? ScoreTotal / ShotsTaken : 0; }
    UPROPERTY(Transient) TObjectPtr<UDeadlineSave> Profile;
    UPROPERTY(Transient) TObjectPtr<ADeadlineAudio> Audio;
private:
    void FinishFlight();
    void CompleteSession();
    void ClearSession();
    void UpdateConditions();
    void UpdatePresentation();
    bool CanEditEnvironment() const;
    int32 ShotTarget = 0;
    bool bCompleted = false;
    // Cosmetic time since the shot landed; the session clock is frozen by then. Negative means none.
    double ImpactAge = -1;
    // Seconds a missed bullet needs to reach the ground beyond the target.
    double ImpactDelay = 0;
    TOptional<FVector> ImpactAt;
    dl::WeatherState BlendFrom;
    double BlendStart = 0;
    double BlendDuration = 0;
    UPROPERTY(Transient) TArray<TObjectPtr<ADeadlineTarget>> Targets;
    UPROPERTY(Transient) TObjectPtr<ADeadlineEnvironment> Environment;
    UPROPERTY(Transient) TObjectPtr<ADeadlineTrajectory> Trajectory;
};
