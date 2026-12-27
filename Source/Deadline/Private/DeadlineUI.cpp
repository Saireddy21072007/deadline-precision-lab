#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineGraph.h"
#include "DeadlineAudio.h"
#include "DeadlineCharacter.h"
#include "DeadlineController.h"
#include "DeadlineFlow.h"
#include "DeadlineInstrument.h"
#include "DeadlineSave.h"
#include "DeadlineSettings.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"

using namespace DeadlineStyle;

namespace
{
bool IsPlayScreen(EDeadlineScreen S)
{
    return S == EDeadlineScreen::Hud || S == EDeadlineScreen::Weather || S == EDeadlineScreen::Replay
        || S == EDeadlineScreen::Results || S == EDeadlineScreen::Pause;
}

bool ReducedMotion()
{
    const UDeadlineSettings* S = UDeadlineSettings::Get();
    return S && S->bReducedMotion;
}
}

ADeadlineFlow* UDeadlineUI::Flow() const
{
    UWorld* World = GetWorld();
    return World ? World->GetAuthGameMode<ADeadlineFlow>() : nullptr;
}

TSharedRef<SWidget> UDeadlineUI::RebuildWidget()
{
    if (!MaskTexture) MaskTexture = DeadlineGraph::MakeScopeMask();
    static const FSlateColorBrush Clear(FLinearColor::Transparent);
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    SAssignNew(RootBox, SBox)
    [
        SNew(SBorder)
        .BorderImage(&Clear)
        .Padding(0.f)  // the default leaves a thin gap around the screen
        .ColorAndOpacity(TAttribute<FLinearColor>::CreateLambda([Self]()
        {
            const UDeadlineUI* U = Self.Get();
            return FLinearColor(1.f, 1.f, 1.f, U ? U->Fade : 1.f);
        }))
        [
            SAssignNew(Stage, SBox)
        ]
    ];
    Fade = 1.f;
    FadeState = EDeadlineFade::Idle;
    Stage->SetContent(BuildScreen());
    bBuilt = true;
    bFocusPending = Current != EDeadlineScreen::Hud;
    return RootBox.ToSharedRef();
}

void UDeadlineUI::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    RootBox.Reset();
    Stage.Reset();
    FirstFocus.Reset();
    bBuilt = false;
}

TSharedRef<SWidget> UDeadlineUI::BuildScreen()
{
    FirstFocus.Reset();
    switch (Current)
    {
    case EDeadlineScreen::MainMenu: return BuildMainMenu();
    case EDeadlineScreen::EnvironmentSelect: return BuildStations();
    case EDeadlineScreen::Academy: return BuildLesson();
    case EDeadlineScreen::PracticeSetup: return BuildSetup();
    case EDeadlineScreen::Settings: return BuildSettings();
    case EDeadlineScreen::Pause: return BuildPause();
    case EDeadlineScreen::Hud: return BuildHud();
    case EDeadlineScreen::Weather: return BuildWeather();
    case EDeadlineScreen::Replay: return BuildReplay();
    case EDeadlineScreen::Results: return BuildReview();
    case EDeadlineScreen::Progression: return BuildProgression();
    }
    return SNullWidget::NullWidget;
}

void UDeadlineUI::Show(EDeadlineScreen Next)
{
    ADeadlineFlow* F = Flow();
    const EDeadlineScreen Old = Current;
    if (Next == EDeadlineScreen::Pause && Old != EDeadlineScreen::Pause && Old != EDeadlineScreen::Settings) ResumeScreen = Old;
    if ((Next == EDeadlineScreen::Settings || Next == EDeadlineScreen::Weather)
        && Old != EDeadlineScreen::Settings && Old != EDeadlineScreen::Weather) Previous = Old;

    if (Next == EDeadlineScreen::Pause && F && !F->bPaused) F->SetPaused(true);
    // Settings opened from Pause keeps the session frozen.
    if (Old == EDeadlineScreen::Pause && Next != EDeadlineScreen::Pause && Next != EDeadlineScreen::Settings && F && F->bPaused)
        F->SetPaused(false);

    if (Old == EDeadlineScreen::Settings && Next != EDeadlineScreen::Settings)
    {
        PendingBinding = NAME_None;
        if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->SaveSettings();
    }
    if (Next == EDeadlineScreen::Weather && F)
    {
        WeatherChoice = F->Station.Weather;
        HourChoice = F->Station.Hour;
        WindChoice = F->Station.Wind.Settings;
    }
    if (Next != Old) Notice.Reset();

    Current = Next;
    ApplyInputMode();
    if (bBuilt && Next != Old) BeginSwap();
}

void UDeadlineUI::Back()
{
    ADeadlineFlow* F = Flow();
    switch (Current)
    {
    case EDeadlineScreen::MainMenu:
        break;
    case EDeadlineScreen::Academy:
        if (F && F->Phase != EDeadlinePhase::Menu) F->ReturnToMenu();
        else Show(EDeadlineScreen::MainMenu);
        break;
    case EDeadlineScreen::EnvironmentSelect:
    case EDeadlineScreen::Progression:
        Show(EDeadlineScreen::MainMenu);
        break;
    case EDeadlineScreen::PracticeSetup:
        Show(EDeadlineScreen::EnvironmentSelect);
        break;
    case EDeadlineScreen::Settings:
    case EDeadlineScreen::Weather:
        Show(Previous);
        break;
    case EDeadlineScreen::Pause:
        Show(ResumeScreen);
        break;
    case EDeadlineScreen::Hud:
    case EDeadlineScreen::Replay:
    case EDeadlineScreen::Results:
        Show(EDeadlineScreen::Pause);
        break;
    }
}

void UDeadlineUI::LeaveSettings() { Show(Previous); }

void UDeadlineUI::ToggleWeather()
{
    if (Current == EDeadlineScreen::Weather) Back();
    else if (Current == EDeadlineScreen::Hud) Show(EDeadlineScreen::Weather);
}

void UDeadlineUI::ApplyInputMode()
{
    APlayerController* PC = GetOwningPlayer();
    if (!PC) return;
    if (Current == EDeadlineScreen::Hud)
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
        return;
    }
    // Same mode the controller applies, so the two never fight; game input stays live for Continue/Replay keys.
    FInputModeGameAndUI Mode;
    Mode.SetWidgetToFocus(TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetHideCursorDuringCapture(false);
    PC->SetInputMode(Mode);
    PC->bShowMouseCursor = true;
}

void UDeadlineUI::BeginSwap()
{
    if (!Stage.IsValid()) return;
    if (ReducedMotion())
    {
        FadeState = EDeadlineFade::Idle;
        Fade = 1.f;
        FinishSwap();
        return;
    }
    FadeState = EDeadlineFade::Out;
}

void UDeadlineUI::FinishSwap()
{
    if (!Stage.IsValid()) return;
    Stage->SetContent(BuildScreen());
    bFocusPending = Current != EDeadlineScreen::Hud;
}

void UDeadlineUI::RefreshPrompts()
{
    if (bBuilt && Current == EDeadlineScreen::Hud && FadeState == EDeadlineFade::Idle) FinishSwap();
}

void UDeadlineUI::FocusFirst()
{
    if (Current == EDeadlineScreen::Hud || !FSlateApplication::IsInitialized()) return;
    const TSharedPtr<SWidget> Target = FirstFocus.Pin();
    if (Target.IsValid()) FSlateApplication::Get().SetKeyboardFocus(Target, EFocusCause::SetDirectly);
}

void UDeadlineUI::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    DeadlineKit::SetView(Geometry.GetLocalSize());
    const float Step = FMath::Clamp(DeltaTime, 0.f, 0.1f);

    Observe(Step);
    FollowTutorial(Step);

    if (FadeState == EDeadlineFade::Out)
    {
        Fade = FMath::Max(0.f, Fade - Step / FadeOut);
        if (Fade <= 0.f)
        {
            FinishSwap();
            FadeState = EDeadlineFade::In;
        }
    }
    else if (FadeState == EDeadlineFade::In)
    {
        Fade = FMath::Min(1.f, Fade + Step / FadeIn);
        if (Fade >= 1.f) FadeState = EDeadlineFade::Idle;
    }

    if (Current == EDeadlineScreen::Hud) return;
    if (bFocusPending && FadeState != EDeadlineFade::Out)
    {
        bFocusPending = false;
        FocusFirst();
        return;
    }
    // A click on empty space drops focus, which would strand keyboard and gamepad users.
    FocusCheck += Step;
    if (FocusCheck >= 0.25f && RootBox.IsValid() && PendingBinding.IsNone())
    {
        FocusCheck = 0.f;
        if (!RootBox->HasFocusedDescendants()) FocusFirst();
    }
}

void UDeadlineUI::Observe(float)
{
    ADeadlineFlow* F = Flow();
    if (!F) return;

    const EDeadlinePhase Phase = F->Phase;
    // Stay behind the scope long enough to see the plate react.
    const bool bWatching = Phase == EDeadlinePhase::Results && SeenPhase == EDeadlinePhase::Flight
        && Current == EDeadlineScreen::Hud && F->SinceImpact() < 1.4;
    if (Phase != SeenPhase && !bWatching)
    {
        const EDeadlinePhase Old = SeenPhase;
        SeenPhase = Phase;
        EDeadlineScreen Target = Current;
        bool bMove = true;
        switch (Phase)
        {
        case EDeadlinePhase::Menu:
            Target = EDeadlineScreen::MainMenu;
            bMove = IsPlayScreen(Current);
            break;
        case EDeadlinePhase::Lesson:
            Target = EDeadlineScreen::Academy;
            bMove = Current != EDeadlineScreen::Academy;
            break;
        case EDeadlinePhase::Ready:
        case EDeadlinePhase::Flight:
            Target = EDeadlineScreen::Hud;
            if (Old == EDeadlinePhase::Menu || Old == EDeadlinePhase::Lesson)
            {
                TutorialStep = 0;
                TutorialDwell = TutorialTravel = TutorialLook = 0;
                bTutorialSeeded = false;
            }
            break;
        case EDeadlinePhase::Results:
            Target = EDeadlineScreen::Results;
            break;
        case EDeadlinePhase::Replay:
            Target = EDeadlineScreen::Replay;
            break;
        }
        if (bMove)
        {
            // While paused the overlay stays and the destination waits behind it.
            if (Current == EDeadlineScreen::Pause || (Current == EDeadlineScreen::Settings && Previous == EDeadlineScreen::Pause))
                ResumeScreen = Target;
            else
                Show(Target);
        }
    }

    if (F->bPaused != bSeenPaused)
    {
        bSeenPaused = F->bPaused;
        if (bSeenPaused && IsPlayScreen(Current) && Current != EDeadlineScreen::Pause) Show(EDeadlineScreen::Pause);
        else if (!bSeenPaused && Current == EDeadlineScreen::Pause) Show(ResumeScreen);
    }
}

void UDeadlineUI::FollowTutorial(float DeltaTime)
{
    ADeadlineFlow* F = Flow();
    if (!F || F->Station.Mode != EDeadlineMode::TrainingAcademy || TutorialStep >= 8 || F->bPaused) return;
    const EDeadlinePhase Phase = F->Phase;
    if (Phase != EDeadlinePhase::Ready && Phase != EDeadlinePhase::Flight && Phase != EDeadlinePhase::Results && Phase != EDeadlinePhase::Replay) return;

    const auto Advance = [this]()
    {
        ++TutorialStep;
        TutorialDwell = TutorialTravel = TutorialLook = 0;
        bTutorialSeeded = false;
    };
    if (Phase == EDeadlinePhase::Replay) { TutorialStep = 8; return; }
    if (Phase == EDeadlinePhase::Results && TutorialStep < 7) { TutorialStep = 7; return; }
    if (Phase == EDeadlinePhase::Flight && TutorialStep < 6) { TutorialStep = 6; return; }

    const APlayerController* PC = GetOwningPlayer();
    const APawn* Pawn = GetOwningPlayerPawn();
    const ADeadlineCharacter* Character = Cast<ADeadlineCharacter>(Pawn);
    const UDeadlineInstrument* Optic = Character ? Character->Instrument.Get() : nullptr;
    if (!PC || !Pawn) return;

    const FRotator Look = PC->GetControlRotation();
    const FVector Here = Pawn->GetActorLocation();
    if (!bTutorialSeeded)
    {
        LastLook = Look;
        LastPawn = Here;
        TutorialFocus = Optic ? Optic->FocusSp : 0.f;
        bTutorialSeeded = true;
    }
    switch (TutorialStep)
    {
    case 0:
        TutorialLook += FMath::Abs(FRotator::NormalizeAxis(Look.Yaw - LastLook.Yaw)) + FMath::Abs(FRotator::NormalizeAxis(Look.Pitch - LastLook.Pitch));
        if (TutorialLook > 25.0) Advance();
        break;
    case 1:
        TutorialTravel += FVector::Dist2D(Here, LastPawn) / 100.0;
        if (TutorialTravel > 2.0) Advance();
        break;
    case 2:
        TutorialDwell += DeltaTime;
        if (TutorialDwell > 5.0) Advance();
        break;
    case 3:
        if (Optic && Optic->LensAlpha > 0.85f) Advance();
        break;
    case 4:
        if (Optic && FMath::Abs(Optic->FocusSp - TutorialFocus) > 1.f) Advance();
        break;
    case 5:
        if (F->Marker.IsSet()) Advance();
        break;
    default:
        break;
    }
    LastLook = Look;
    LastPawn = Here;
}

FReply UDeadlineUI::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    const bool bBack = Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right;
    if (bBack && !Event.IsRepeat() && Current != EDeadlineScreen::MainMenu && Current != EDeadlineScreen::Hud)
    {
        const DeadlineKit::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), nullptr};
        Ctx.Sound("UI_Back");
        Back();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

FReply UDeadlineUI::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (PendingBinding.IsNone()) return Super::NativeOnPreviewKeyDown(Geometry, Event);

    const FKey Key = Event.GetKey();
    if (Key == EKeys::Escape)
    {
        PendingBinding = NAME_None;
        Notice.Reset();
        return FReply::Handled();
    }
    const bool bWantsPad = PendingBinding.ToString().EndsWith(TEXT(".Gamepad"));
    if (Key.IsGamepadKey() != bWantsPad)
    {
        Notice = bWantsPad ? TEXT("Press a gamepad button, or Escape to cancel.") : TEXT("Press a keyboard key, or Escape to cancel.");
        return FReply::Handled();
    }
    ADeadlineController* Controller = Cast<ADeadlineController>(GetOwningPlayer());
    if (Controller && Controller->Remap(PendingBinding, Key))
    {
        Notice = FString::Printf(TEXT("Bound to %s."), *Key.GetDisplayName().ToString());
        PendingBinding = NAME_None;
        const DeadlineKit::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), nullptr};
        Ctx.Sound("UI_Confirm");
    }
    else
    {
        Notice = TEXT("That key is already used by another action.");
    }
    return FReply::Handled();
}

void UDeadlineUI::StartStation(const FDeadlineStation& Setup)
{
    ADeadlineFlow* F = Flow();
    if (!F) return;
    TutorialStep = 0;
    TutorialDwell = TutorialTravel = TutorialLook = 0;
    bTutorialSeeded = false;
    F->Start(Setup);
}

void UDeadlineUI::ContinueGame()
{
    ADeadlineFlow* F = Flow();
    if (!F) return;
    const UDeadlineSave* Save = F->Profile;
    const TArray<FDeadlineStation>& All = ADeadlineFlow::Stations();

    if (!Save || Save->History.Num() == 0)
    {
        if (Save)
        {
            for (int32 I = 0; I < static_cast<int32>(dl::Lessons().size()); ++I)
            {
                if (Save->Progress.Modules.count(dl::Lessons()[I].Id) == 0)
                {
                    OpenLesson(I);
                    Show(EDeadlineScreen::Academy);
                    return;
                }
            }
        }
    }
    const auto IsChallenge = [](const FDeadlineStation& S)
    {
        return S.Mode == EDeadlineMode::PrecisionChallenge || S.Mode == EDeadlineMode::EnvironmentalChallenge;
    };
    int32 Pick = INDEX_NONE;
    if (Save && Save->History.Num() > 0)
    {
        const FDeadlineHistory& Last = Save->History.Last();
        const int32 At = All.IndexOfByPredicate([&Last](const FDeadlineStation& S) { return S.Id == Last.Station; });
        if (At != INDEX_NONE && !Last.bPassed) Pick = At;
        else if (At != INDEX_NONE)
        {
            for (int32 Step = 1; Step <= All.Num() && Pick == INDEX_NONE; ++Step)
            {
                const int32 I = (At + Step) % All.Num();
                if (IsChallenge(All[I])) Pick = I;
            }
        }
    }
    if (Pick == INDEX_NONE) Pick = All.IndexOfByPredicate(IsChallenge);
    if (Pick == INDEX_NONE) Pick = 0;
    if (All.IsValidIndex(Pick)) StartStation(All[Pick]);
    else Show(EDeadlineScreen::EnvironmentSelect);
}
