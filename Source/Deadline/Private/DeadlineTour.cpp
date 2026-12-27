// Development aid: the console command Deadline.Tour plays through the game by itself,
// saving a screenshot and the frame time of each step in Saved/Tour. Not in Shipping builds.
#include "CoreMinimal.h"
#if !UE_BUILD_SHIPPING
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "DeadlineCharacter.h"
#include "DeadlineController.h"
#include "DeadlineFlow.h"
#include "DeadlineInstrument.h"
#include "DeadlineUI.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace DeadlineTour
{
    struct FStep
    {
        const TCHAR* Name;
        float Seconds;
        TFunction<void()> Run;
    };

    struct FTour
    {
        TWeakObjectPtr<UWorld> World;
        TArray<FStep> Steps;
        FString Report;
        TArray<float> Frames;
        int32 Index = -1;
        float Age = 0;
        bool bShot = false;

        ADeadlineFlow* Flow() const { return World.IsValid() ? World->GetAuthGameMode<ADeadlineFlow>() : nullptr; }
        ADeadlineController* Player() const { return World.IsValid() ? Cast<ADeadlineController>(World->GetFirstPlayerController()) : nullptr; }
        ADeadlineCharacter* Pawn() const { return Player() ? Cast<ADeadlineCharacter>(Player()->GetPawn()) : nullptr; }

        void Show(EDeadlineScreen Screen) const { if (Player() && Player()->UI) Player()->UI->Show(Screen); }

        void Start(const TCHAR* Id) const
        {
            for (const FDeadlineStation& S : ADeadlineFlow::Stations())
            {
                if (S.Id == FName(Id)) { Flow()->Start(S); Show(EDeadlineScreen::Hud); }
            }
        }

        // Look at the active target and set the focus distance to it.
        void Aim() const
        {
            if (!Pawn()) return;
            const FVector Eye = Pawn()->Camera->GetComponentLocation();
            const FVector To = Deadline::World(Flow()->ActiveTarget().Face.CenterAt(Flow()->Clock)) - Eye;
            Player()->SetControlRotation(To.Rotation());
            Pawn()->Instrument->FocusSp = static_cast<float>(To.Size() / 100.);
        }

        void Scope(float Zoom) const
        {
            Aim();
            Pawn()->Instrument->SetOptical(Zoom > 0);
            if (Zoom > 0) Pawn()->Instrument->Magnification = Zoom;
        }

        void Fire() const
        {
            Aim();
            Pawn()->Instrument->PlaceMarker();
            const bool bFired = Pawn()->Instrument->Launch();
            const TOptional<FDeadlineShot>& Shot = Flow()->LastShot;
            if (!bFired || !Shot.IsSet()) { UE_LOG(LogTemp, Warning, TEXT("Tour: did not fire")); return; }
            const dl::Vec3 Centre = Shot->Face.CenterAt(Shot->Input.WorldTime);
            UE_LOG(LogTemp, Display, TEXT("Tour: fired at %.2f s, aim %.3f m and bullet %.3f m from the centre, hit %d"), Flow()->Clock,
                (Shot->AimPoint - Centre).Length(), (Shot->Result.ImpactPosition - Centre).Length(), Shot->Result.Hit);
        }

        bool Tick(float Delta)
        {
            if (!Flow() || !Pawn()) return World.IsValid();
            Age += Delta;
            const FStep* Step = Steps.IsValidIndex(Index) ? &Steps[Index] : nullptr;
            // The first half of a step lets textures, fades and shaders settle.
            if (Step && Age > Step->Seconds * 0.5f && !bShot) Frames.Add(Delta);
            if (Step && Age > Step->Seconds && !bShot)
            {
                Frames.Sort();
                float Sum = 0;
                for (float F : Frames) Sum += F;
                if (Frames.Num())
                {
                    Report += FString::Printf(TEXT("%s,%.2f,%.2f,%d,%d,%.1f\n"), Step->Name, 1000 * Sum / Frames.Num(),
                        1000 * Frames[FMath::Min(Frames.Num() - 1, Frames.Num() * 95 / 100)], static_cast<int32>(Flow()->Phase),
                        Flow()->LastShot.IsSet() ? Flow()->LastShot->Score.Accuracy : -1, Flow()->Clock);
                }
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / FString::Printf(TEXT("%02d_%s.png"), Index, Step->Name), true, false);
                bShot = true;
                return true;
            }
            if (Step && (!bShot || FScreenshotRequest::IsScreenshotRequested() || Age < Step->Seconds + 0.3f)) return true;

            ++Index;
            Age = 0;
            bShot = false;
            Frames.Reset();
            if (Steps.IsValidIndex(Index))
            {
                UE_LOG(LogTemp, Display, TEXT("Tour: %s"), Steps[Index].Name);
                Steps[Index].Run();
                return true;
            }
            FFileHelper::SaveStringToFile(TEXT("step,mean_ms,p95_ms,phase,score,clock\n") + Report, *(FPaths::ProjectSavedDir() / TEXT("Tour/report.csv")));
            UE_LOG(LogTemp, Display, TEXT("Tour: finished"));
            FPlatformMisc::RequestExit(false);
            return false;
        }
    };

    static void Begin(const TArray<FString>&, UWorld* World)
    {
        TSharedRef<FTour> T = MakeShared<FTour>();
        T->World = World;
        // Without a real window the game would think it lost focus and pause.
        FApp::SetHasFocusFunction([]() { return true; });
        FTour* P = &T.Get();
        auto Add = [P](const TCHAR* Name, float Seconds, TFunction<void()> Run) { P->Steps.Add({Name, Seconds, MoveTemp(Run)}); };
        using S = EDeadlineScreen;
        Add(TEXT("menu"), 8, [] {});
        Add(TEXT("stations"), 1.5f, [P] { P->Show(S::EnvironmentSelect); });
        Add(TEXT("setup"), 1.5f, [P] { P->Show(S::PracticeSetup); });
        Add(TEXT("academy"), 1.5f, [P] { P->Show(S::Academy); });
        Add(TEXT("settings"), 1.5f, [P] { P->Show(S::Settings); });
        Add(TEXT("progress"), 1.5f, [P] { P->Show(S::Progression); });
        Add(TEXT("deck"), 5, [P] { P->Start(TEXT("free_meadow")); P->Aim(); });
        Add(TEXT("weather_panel"), 1.5f, [P] { P->Show(S::Weather); });
        Add(TEXT("pause"), 1.5f, [P] { P->Show(S::Hud); P->Flow()->SetPaused(true); });
        Add(TEXT("scope"), 2.5f, [P] { P->Flow()->SetPaused(false); P->Show(S::Hud); P->Scope(8); });
        Add(TEXT("fired"), 0.1f, [P] { P->Fire(); });
        Add(TEXT("results"), 3, [] {});
        Add(TEXT("replay"), 2, [P] { P->Flow()->BeginReplay(); P->Show(S::Replay); });
        Add(TEXT("rifle_shot"), 1.5f, [P] { P->Start(TEXT("free_robot")); P->Scope(0); });
        Add(TEXT("muzzle"), 0.02f, [P] { P->Fire(); });
        Add(TEXT("robot_scope"), 3, [P] { P->Start(TEXT("free_robot")); P->Scope(12); });
        Add(TEXT("square_scope"), 2.5f, [P] { P->Start(TEXT("free_square")); P->Scope(12); });
        Add(TEXT("fog"), 3, [P] { P->Start(TEXT("env_fog")); P->Scope(0); });
        Add(TEXT("rain"), 3, [P] { P->Start(TEXT("env_rain")); P->Scope(0); });
        Add(TEXT("sunset"), 3, [P] { P->Start(TEXT("free_meadow")); P->Flow()->SetHour(18.3); P->Scope(0); });
        Add(TEXT("night"), 3, [P] { P->Flow()->SetHour(22); P->Aim(); });
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([T](float Delta) { return T->Tick(Delta); }));
    }

    static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Deadline.Tour"),
        TEXT("Plays through the game, saves screenshots and frame times to Saved/Tour, then quits."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Begin));
}
#endif
