#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineGraph.h"
#include "DeadlineController.h"
#include "DeadlineFlow.h"
#include "DeadlineInstrument.h"
#include "DeadlineSettings.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
bool FullHud()
{
    const UDeadlineSettings* S = UDeadlineSettings::Get();
    return !S || S->HudMode == EDeadlineHud::Full;
}

// Short names keep the prompt row on one line.
FString KeyName(const FKey& Key)
{
    static const TMap<FKey, FString> Short = {
        {EKeys::LeftMouseButton, TEXT("Left click")}, {EKeys::RightMouseButton, TEXT("Right click")},
        {EKeys::MouseScrollUp, TEXT("Wheel")}, {EKeys::MouseScrollDown, TEXT("Wheel")},
        {EKeys::Gamepad_LeftTrigger, TEXT("LT")}, {EKeys::Gamepad_RightTrigger, TEXT("RT")},
        {EKeys::Gamepad_LeftShoulder, TEXT("LB")}, {EKeys::Gamepad_RightShoulder, TEXT("RB")},
        {EKeys::Gamepad_DPad_Up, TEXT("D-pad up")}, {EKeys::Gamepad_DPad_Down, TEXT("down")},
        {EKeys::Gamepad_FaceButton_Bottom, TEXT("A")}, {EKeys::Gamepad_FaceButton_Right, TEXT("B")},
        {EKeys::Gamepad_FaceButton_Left, TEXT("X")}, {EKeys::Gamepad_FaceButton_Top, TEXT("Y")},
        {EKeys::Gamepad_Special_Left, TEXT("View")}, {EKeys::Gamepad_Special_Right, TEXT("Menu")}};
    const FString* Name = Short.Find(Key);
    return Name ? *Name : Key.GetDisplayName(false).ToString();
}

// Keys for every action whose name contains the needle, from the bindings and the device in use right now.
FString KeysFor(const TCHAR* Needle, bool bGamepad)
{
    const TMap<FName, FKey>& Defaults = ADeadlineController::DefaultBindings();
    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    TArray<FString> Names;
    for (const TPair<FName, FKey>& Entry : Defaults)
    {
        FString Action, Device;
        if (!Entry.Key.ToString().Split(TEXT("."), &Action, &Device)) continue;
        if (!Action.Contains(Needle) || (Device == TEXT("Gamepad")) != bGamepad) continue;
        FKey Key = Entry.Value;
        if (Settings)
            if (const FKey* Override = Settings->Bindings.Find(Entry.Key)) Key = *Override;
        if (Key.IsValid()) Names.AddUnique(KeyName(Key));
    }
    return FString::Join(Names, TEXT(" / "));
}

bool ReadWind(const K::FCtx& Ctx, double& Speed, double& Relative)
{
    const ADeadlineFlow* F = Ctx.Flow();
    const UDeadlineUI* U = Ctx.Ui.Get();
    const APawn* Pawn = U ? U->GetOwningPlayerPawn() : nullptr;
    const APlayerController* PC = U ? U->GetOwningPlayer() : nullptr;
    if (!F || !Pawn || !PC) return false;
    const dl::Vec3 V = F->Wind.Sample(Deadline::Spans(Pawn->GetActorLocation()), F->DisplayTime());
    Speed = std::sqrt(V.X * V.X + V.Y * V.Y);
    const double Heading = std::atan2(V.Y, V.X) * 180.0 / dl::Pi;
    Relative = FRotator::NormalizeAxis(static_cast<float>(Heading - PC->GetControlRotation().Yaw));
    return true;
}

const TCHAR* Strength(double Speed)
{
    if (Speed < 1.5) return TEXT("Calm");
    if (Speed < 4.0) return TEXT("Light");
    if (Speed < 7.0) return TEXT("Moderate");
    if (Speed < 11.0) return TEXT("Strong");
    return TEXT("Very strong");
}

TSharedRef<SWidget> KeyCap(const FString& Keys)
{
    return K::Card(K::Label(K::Plain(Keys), Caption + 1, Ink, true), FMargin(8.f, 3.f));
}
}

TSharedRef<SWidget> UDeadlineUI::BuildOptics()
{
    const K::FCtx Reader{TWeakObjectPtr<UDeadlineUI>(this), nullptr};
    return SNew(SDeadlineScope)
        .Mask(MaskTexture.Get())
        .Lens(TAttribute<float>::CreateLambda([Reader]()
        {
            const UDeadlineInstrument* I = Reader.Instrument();
            return I ? I->LensAlpha : 0.f;
        }))
        .Sway(TAttribute<FVector2f>::CreateLambda([Reader]()
        {
            const UDeadlineInstrument* I = Reader.Instrument();
            const UDeadlineSettings* S = UDeadlineSettings::Get();
            if (!I || (S && S->bReducedMotion)) return FVector2f::ZeroVector;
            return FVector2f(static_cast<float>(I->Sway.Yaw), static_cast<float>(I->Sway.Pitch));
        }))
        .Reticle(TAttribute<FLinearColor>::CreateLambda([]()
        {
            const UDeadlineSettings* S = UDeadlineSettings::Get();
            FLinearColor C = S ? S->ReticleColour : FLinearColor::White;
            C.A = 1.f;
            return C;
        }));
}

TSharedRef<SWidget> UDeadlineUI::BuildHud()
{
    const K::FCtx Reader{TWeakObjectPtr<UDeadlineUI>(this), nullptr};
    const TWeakObjectPtr<UDeadlineUI> Self(this);

    const auto Phase = [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F ? F->Phase : EDeadlinePhase::Menu; };
    const auto Raised = [Reader]() { const UDeadlineInstrument* I = Reader.Instrument(); return I && I->LensAlpha > 0.5f; };
    const auto Waiting = [Phase]() { return Phase() == EDeadlinePhase::Ready; };

    // Attempt, clock and score. Full HUD only.
    K::FColumn Status;
    Status.Add(K::Live([Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F ? F->Station.Title : FText::GetEmpty(); }, Lead, Ink, true), 0.f);
    Status.Add(K::Live([Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        if (!F) return FText::GetEmpty();
        const int32 Number = F->ShotsTaken + (F->Phase == EDeadlinePhase::Results ? 0 : 1);
        return F->Station.ShotLimit > 0 ? K::Plain(FString::Printf(TEXT("Attempt %d of %d"), FMath::Min(Number, F->Station.ShotLimit), F->Station.ShotLimit))
                                        : K::Plain(FString::Printf(TEXT("Attempt %d"), Number));
    }, Body, Muted), Tight);
    Status.Add(K::Hide(K::Live([Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        const int32 Seconds = F ? FMath::CeilToInt(static_cast<float>(F->TimeLeft())) : 0;
        return K::Plain(FString::Printf(TEXT("Time left %d:%02d"), Seconds / 60, Seconds % 60));
    }, Body, Ink, true), [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F && F->Station.TimeLimit > 0; }), Tight);
    Status.Add(K::Hide(K::Live([Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        return K::Plain(FString::Printf(TEXT("Mean score %d"), F ? F->MeanScore() : 0));
    }, Body, Muted), [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F && F->ShotsTaken > 0; }), Tight);

    // Wind from the local instruments: arrow relative to where the shooter faces, plus speed in words and numbers.
    const TSharedRef<SWidget> Wind = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(72.f).HeightOverride(72.f)
            [
                SNew(SDeadlineWind)
                .Angle(TAttribute<float>::CreateLambda([Reader]() { double S = 0, R = 0; return ReadWind(Reader, S, R) ? static_cast<float>(R) : 0.f; }))
                .Calm(TAttribute<bool>::CreateLambda([Reader]() { double S = 0, R = 0; return !ReadWind(Reader, S, R) || S < 0.3; }))
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Gap, 0.f, 0.f, 0.f)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[K::Label(K::Txt(TEXT("Wind")), Caption + 1, Muted)]
            + SVerticalBox::Slot().AutoHeight()
            [
                K::Live([Reader]() { double S = 0, R = 0; return ReadWind(Reader, S, R) ? K::Plain(FString::Printf(TEXT("%.1f m/s"), S)) : K::Txt(TEXT("--")); }, Lead, Ink, true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                K::Live([Reader]() { double S = 0, R = 0; return ReadWind(Reader, S, R) ? K::Txt(Strength(S)) : FText::GetEmpty(); }, Caption + 1, Muted)
            ]
        ];

    // Focus, magnification and marker status stay in both HUD modes.
    K::FRow Strip;
    Strip.Add(K::Hide(K::Live([Reader]()
    {
        const UDeadlineInstrument* I = Reader.Instrument();
        return K::Plain(FString::Printf(TEXT("Focus %.0f m"), I ? I->FocusSp : 0.f));
    }, Body, Ink, true), Raised), 0.f);
    Strip.Add(K::Hide(K::Live([Reader]()
    {
        const UDeadlineInstrument* I = Reader.Instrument();
        return K::Plain(FString::Printf(TEXT("Magnification %.1fx"), I ? I->Magnification : 0.f));
    }, Body, Ink, true), Raised), Section);
    Strip.Add(K::Hide(SNew(SDeadlineMark).bPredicted(true), [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F && F->Marker.IsSet(); }), Section);
    Strip.Add(K::Live([Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        return F && F->Marker.IsSet() ? K::Txt(TEXT("Marker placed")) : K::Txt(TEXT("No marker"));
    }, Body, Ink), Tight);

    // Contextual prompts from the bindings in force.
    const ADeadlineController* Owner = Cast<ADeadlineController>(GetOwningPlayer());
    const bool bPad = Owner && Owner->bUsingGamepad;
    struct FPrompt { const TCHAR* Action; const TCHAR* Label; int32 When; };
    const FPrompt Prompts[] = {
        {TEXT("Optic"), TEXT("Scope"), 0},
        {TEXT("Focus"), TEXT("Focus"), 2},
        {TEXT("Zoom"), TEXT("Zoom"), 2},
        {TEXT("Marker"), TEXT("Place marker"), 2},
        {TEXT("Launch"), TEXT("Fire"), 2},
        {TEXT("Weather"), TEXT("Weather"), 1},
        {TEXT("Pause"), TEXT("Pause"), 0}};
    K::FRow PromptRow;
    for (const FPrompt& P : Prompts)
    {
        const FString Keys = KeysFor(P.Action, bPad);
        if (Keys.IsEmpty()) continue;
        const int32 When = P.When;
        const TSharedRef<SWidget> One = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[KeyCap(Keys)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Tight, 0.f, 0.f, 0.f)[K::Label(K::Txt(P.Label), Caption + 1, Muted)];
        PromptRow.Add(K::Hide(One, [Waiting, Raised, When]()
        {
            if (When == 0) return true;
            if (!Waiting()) return false;
            return When == 2 ? Raised() : !Raised();
        }), Edge);
    }

    K::FColumn Bottom;
    Bottom.Add(K::Hide(PromptRow.Done(), []() { return FullHud(); }), 0.f);
    Bottom.Add(K::Panel(Strip.Done(), FMargin(Edge, Gap)), Gap);

    // Guided steps for the field training station.
    const FString OpticKeys = KeysFor(TEXT("Optic"), bPad);
    const FString FocusKeys = KeysFor(TEXT("Focus"), bPad);
    const FString MarkerKeys = KeysFor(TEXT("Marker"), bPad);
    const FString LaunchKeys = KeysFor(TEXT("Launch"), bPad);
    const auto Hint = [](const TCHAR* Lead_, const FString& Keys) { return Keys.IsEmpty() ? FString(Lead_) : FString::Printf(TEXT("%s Press %s."), Lead_, *Keys); };
    const TArray<TPair<FString, FString>> Steps = {
        {TEXT("Look around"), TEXT("Move the mouse or the right stick.")},
        {TEXT("Walk a few steps"), TEXT("Use the movement keys or the left stick.")},
        {TEXT("Read the wind"), TEXT("Watch the arrow and speed at the lower left. Moving air pushes the bullet sideways.")},
        {TEXT("Raise the scope"), Hint(TEXT("Bring the scope to your eye."), OpticKeys)},
        {TEXT("Set the focus"), Hint(TEXT("Match the focus distance to the target."), FocusKeys)},
        {TEXT("Place your marker"), Hint(TEXT("Mark where you expect the bullet to arrive. It shows as a diamond."), MarkerKeys)},
        {TEXT("Take the shot"), Hint(TEXT("Fire when you are ready."), LaunchKeys)},
        {TEXT("Review the shot"), TEXT("Open the replay from the results screen and watch it again slowly.")}};
    const auto StepIs = [Self]() { const UDeadlineUI* U = Self.Get(); return U ? U->TutorialStep : 8; };

    K::FColumn Guide;
    Guide.Add(K::Live([StepIs]() { return K::Plain(FString::Printf(TEXT("Step %d of 8"), FMath::Min(StepIs() + 1, 8))); }, Caption + 1, Muted), 0.f);
    Guide.Add(K::Live([StepIs, Steps]() { const int32 I = StepIs(); return Steps.IsValidIndex(I) ? K::Plain(Steps[I].Key) : FText::GetEmpty(); }, Lead, Ink, true), Tight);
    Guide.Add(K::Live([StepIs, Steps]() { const int32 I = StepIs(); return Steps.IsValidIndex(I) ? K::Plain(Steps[I].Value) : FText::GetEmpty(); }, Body, Ink, false, true), Tight);
    const TSharedRef<SWidget> Tutorial = K::Hide(
        SNew(SBox).MaxDesiredWidth(560.f)[K::Panel(Guide.Done())],
        [Reader, StepIs]()
        {
            const ADeadlineFlow* F = Reader.Flow();
            return F && F->Station.Mode == EDeadlineMode::TrainingAcademy && StepIs() < 8;
        });

    return SNew(SOverlay)
        .Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot()[BuildOptics()]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(Edge)
            [K::Hide(K::Panel(Status.Done()), []() { return FullHud(); })]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(Edge)
            [K::Hide(K::Panel(Wind), []() { return FullHud(); })]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(Edge)[Bottom.Done()]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(Edge)[Tutorial];
}
