#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DeadlineTypes.h"
#include "DeadlineUI.generated.h"
UENUM()
enum class EDeadlineScreen : uint8
{
    MainMenu, EnvironmentSelect, Academy, PracticeSetup, Settings, Pause, Hud, Weather, Replay, Results, Progression
};

class ADeadlineFlow;
class UTexture2D;
struct FDeadlineGraphData;

enum class EDeadlineFade : uint8 { Idle, Out, In };

UCLASS()
class DEADLINE_API UDeadlineUI : public UUserWidget
{
    GENERATED_BODY()
public:
    void Show(EDeadlineScreen Next);
    void Back();
    void ToggleWeather();
    // Rebuilds the HUD after the player switches between keyboard and gamepad.
    void RefreshPrompts();
    EDeadlineScreen Screen() const { return Current; }
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void ReleaseSlateResources(bool bReleaseChildren) override;
    void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    // Rebinding must see every key, including those a focused button would consume.
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
    ADeadlineFlow* Flow() const;
    void Observe(float DeltaTime);
    void FollowTutorial(float DeltaTime);
    void ApplyInputMode();
    void BeginSwap();
    void FinishSwap();
    void FocusFirst();
    void ContinueGame();
    void StartStation(const FDeadlineStation& Setup);
    void OpenLesson(int32 Index);
    void RunLesson();
    void LeaveSettings();

    TSharedRef<SWidget> BuildScreen();
    TSharedRef<SWidget> BuildMainMenu();
    TSharedRef<SWidget> BuildStations();
    TSharedRef<SWidget> BuildSetup();
    TSharedRef<SWidget> BuildHud();
    TSharedRef<SWidget> BuildOptics();
    TSharedRef<SWidget> BuildLesson();
    TSharedRef<SWidget> BuildSettings();
    TSharedRef<SWidget> BuildReview();
    TSharedRef<SWidget> BuildReplay();
    TSharedRef<SWidget> BuildPause();
    TSharedRef<SWidget> BuildWeather();
    TSharedRef<SWidget> BuildProgression();

    TSharedPtr<class SBox> RootBox;
    TSharedPtr<class SBox> Stage;
    EDeadlineScreen Current = EDeadlineScreen::MainMenu;
    // Where Settings and Weather return to, and what Pause resumes.
    EDeadlineScreen Previous = EDeadlineScreen::MainMenu;
    EDeadlineScreen ResumeScreen = EDeadlineScreen::Hud;
    FDeadlineStation Draft;
    int32 LessonIndex = 0;
    int32 TutorialStep = 0;
    double Variable = 0;
    double Prediction = 0;
    double PredictionLo = 0;
    double PredictionHi = 1;
    bool bEvaluated = false;
    FName PendingBinding;

    bool bBuilt = false;
    bool bFocusPending = false;
    float FocusCheck = 0.f;
    EDeadlineFade FadeState = EDeadlineFade::Idle;
    float Fade = 1.f;
    EDeadlinePhase SeenPhase = EDeadlinePhase::Menu;
    bool bSeenPaused = false;
    TWeakPtr<SWidget> FirstFocus;
    TSharedPtr<FDeadlineGraphData> LessonGraph;
    bool bLessonPassed = false;
    FString Notice;

    // Live copies for the weather panel; Flow does not echo them back.
    dl::WeatherKind WeatherChoice = dl::WeatherKind::Clear;
    double HourChoice = 10;
    dl::WindSettings WindChoice;

    double TutorialDwell = 0;
    double TutorialTravel = 0;
    double TutorialLook = 0;
    float TutorialFocus = 0;
    FRotator LastLook = FRotator::ZeroRotator;
    FVector LastPawn = FVector::ZeroVector;
    bool bTutorialSeeded = false;

    UPROPERTY(Transient) TObjectPtr<UTexture2D> MaskTexture;
};
