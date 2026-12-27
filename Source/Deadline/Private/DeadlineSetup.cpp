#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineFlow.h"
#include "DeadlineSettings.h"
#include "Widgets/Layout/SBox.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
// Wind and weather controls are the same on the practice setup and the in-game weather panel;
// only where the values live differs.
struct FEnvAccess
{
    TFunction<float()> Speed, Heading, Gust, Hour;
    TFunction<int32()> Weather;
    TFunction<void(float)> SetSpeed, SetHeading, SetGust, SetHour;
    TFunction<void(int32)> SetWeather;
    TFunction<bool()> Enabled;
};

TSharedRef<SWidget> EnvironmentControls(const K::FCtx& Ctx, const FEnvAccess& A)
{
    TArray<FText> Weathers;
    for (int32 I = 0; I < static_cast<int32>(dl::WeatherKind::Count); ++I)
        Weathers.Add(K::WeatherName(static_cast<dl::WeatherKind>(I)));

    K::FColumn Col;
    Col.Add(K::Field(K::Txt(TEXT("Wind speed")),
        K::Slider(Ctx, A.Speed, A.SetSpeed, 0.f, 10.f, 0.5f, [G = A.Speed]() { return K::Plain(FString::Printf(TEXT("%.1f m/s"), G())); }, A.Enabled)), 0.f);
    Col.Add(K::Field(K::Txt(TEXT("Wind direction")),
        K::Slider(Ctx, A.Heading, A.SetHeading, 0.f, 355.f, 5.f, [G = A.Heading]() { return K::Plain(FString::Printf(TEXT("%.0f deg"), G())); }, A.Enabled)));
    Col.Add(K::Label(K::Txt(TEXT("Direction the air moves: 0 degrees is straight down range, 90 degrees is toward the shooter's right.")),
        Caption, Muted, false, true), Tight);
    Col.Add(K::Field(K::Txt(TEXT("Gusts")),
        K::Slider(Ctx, A.Gust, A.SetGust, 0.f, 1.f, 0.05f, [G = A.Gust]() { return K::Plain(FString::Printf(TEXT("%.0f%%"), G() * 100.f)); }, A.Enabled)));
    Col.Add(K::Field(K::Txt(TEXT("Weather")), K::Choice(Ctx, Weathers, A.Weather, A.SetWeather, A.Enabled)));
    Col.Add(K::Field(K::Txt(TEXT("Time of day")),
        K::Slider(Ctx, A.Hour, A.SetHour, 4.f, 22.f, 0.25f, [G = A.Hour]() { return K::Clock(G()); }, A.Enabled)));
    return Col.Done();
}
}

TSharedRef<SWidget> UDeadlineUI::BuildSetup()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    const auto D = [Self]() -> FDeadlineStation* { UDeadlineUI* U = Self.Get(); return U ? &U->Draft : nullptr; };

    K::FColumn Target;
    Target.Add(K::Heading(K::Txt(TEXT("Target"))), 0.f);
    Target.Add(K::Field(K::Txt(TEXT("Type")), K::Choice(Ctx,
        {K::ModelName(EDeadlineTarget::Plate), K::ModelName(EDeadlineTarget::Geometric), K::ModelName(EDeadlineTarget::Robot)},
        [D]() { const FDeadlineStation* S = D(); return S ? static_cast<int32>(S->Target.Model) : 0; },
        [D](int32 I) { if (FDeadlineStation* S = D()) S->Target.Model = static_cast<EDeadlineTarget>(I); })));
    Target.Add(K::Field(K::Txt(TEXT("Shape")), K::Choice(Ctx, {K::Txt(TEXT("Round")), K::Txt(TEXT("Square"))},
        [D]() { const FDeadlineStation* S = D(); return S && S->Target.Face.Shape == dl::TargetShape::Square ? 1 : 0; },
        [D](int32 I) { if (FDeadlineStation* S = D()) S->Target.Face.Shape = I == 1 ? dl::TargetShape::Square : dl::TargetShape::Circle; })));
    Target.Add(K::Field(K::Txt(TEXT("Size")), K::Slider(Ctx,
        [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(S->Target.Face.HalfSize) : 0.5f; },
        [D](float V) { if (FDeadlineStation* S = D()) S->Target.Face.HalfSize = V; },
        0.1f, 1.5f, 0.05f,
        [D]() { const FDeadlineStation* S = D(); return K::Plain(FString::Printf(TEXT("%.2f m %s"), S ? S->Target.Face.HalfSize : 0.0,
            S && S->Target.Face.Shape == dl::TargetShape::Square ? TEXT("half-width") : TEXT("radius"))); })));

    const auto Moving = [D]() { const FDeadlineStation* S = D(); return S && S->Target.Face.Motion.Kind != dl::MotionKind::Stationary; };
    K::FColumn Motion;
    Motion.Add(K::Heading(K::Txt(TEXT("Motion"))), 0.f);
    Motion.Add(K::Field(K::Txt(TEXT("Pattern")), K::Choice(Ctx,
        {K::MotionName(dl::MotionKind::Stationary), K::MotionName(dl::MotionKind::Shuttle), K::MotionName(dl::MotionKind::Sway),
         K::MotionName(dl::MotionKind::StopAndGo)},
        [D]() { const FDeadlineStation* S = D(); return S ? static_cast<int32>(S->Target.Face.Motion.Kind) : 0; },
        [D](int32 I)
        {
            FDeadlineStation* S = D();
            if (!S) return;
            dl::TargetMotion& M = S->Target.Face.Motion;
            M.Kind = static_cast<dl::MotionKind>(I);
            if (I == 0) return;
            if (M.Amplitude <= 0) M.Amplitude = 2;
            if (M.Speed <= 0) M.Speed = 1.5;
            if (M.Axis.Length() < 1e-6) M.Axis = S->Target.Face.Right;
        })));
    Motion.Add(K::Field(K::Txt(TEXT("Travel either side")), K::Slider(Ctx,
        [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(S->Target.Face.Motion.Amplitude) : 0.f; },
        [D](float V) { if (FDeadlineStation* S = D()) S->Target.Face.Motion.Amplitude = V; },
        0.5f, 6.f, 0.25f,
        [D]() { const FDeadlineStation* S = D(); return K::Plain(FString::Printf(TEXT("%.2f m"), S ? S->Target.Face.Motion.Amplitude : 0.0)); }, Moving)));
    Motion.Add(K::Field(K::Txt(TEXT("Speed")), K::Slider(Ctx,
        [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(S->Target.Face.Motion.Speed) : 0.f; },
        [D](float V) { if (FDeadlineStation* S = D()) S->Target.Face.Motion.Speed = V; },
        0.2f, 4.f, 0.1f,
        [D]() { const FDeadlineStation* S = D(); return K::Plain(FString::Printf(TEXT("%.1f m/s"), S ? S->Target.Face.Motion.Speed : 0.0)); }, Moving)));

    FEnvAccess Env;
    Env.Speed = [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(S->Wind.Settings.Speed) : 0.f; };
    Env.SetSpeed = [D](float V) { if (FDeadlineStation* S = D()) S->Wind.Settings.Speed = V; };
    Env.Heading = [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(FMath::Fmod(S->Wind.Settings.HeadingDegrees + 360.0, 360.0)) : 0.f; };
    Env.SetHeading = [D](float V) { if (FDeadlineStation* S = D()) S->Wind.Settings.HeadingDegrees = V; };
    Env.Gust = [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(S->Wind.Settings.GustFraction) : 0.f; };
    Env.SetGust = [D](float V) { if (FDeadlineStation* S = D()) S->Wind.Settings.GustFraction = V; };
    Env.Hour = [D]() { const FDeadlineStation* S = D(); return S ? static_cast<float>(S->Hour) : 10.f; };
    Env.SetHour = [D](float V) { if (FDeadlineStation* S = D()) S->Hour = V; };
    Env.Weather = [D]() { const FDeadlineStation* S = D(); return S ? static_cast<int32>(S->Weather) : 0; };
    Env.SetWeather = [D](int32 I) { if (FDeadlineStation* S = D()) S->Weather = static_cast<dl::WeatherKind>(I); };
    K::FColumn Air;
    Air.Add(K::Heading(K::Txt(TEXT("Conditions"))), 0.f).Add(EnvironmentControls(Ctx, Env));

    K::FColumn Aid;
    Aid.Add(K::Heading(K::Txt(TEXT("Assistance"))), 0.f);
    Aid.Add(K::Field(K::Txt(TEXT("Drop assist")), K::Toggle(Ctx,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S && S->bArcAssist; },
        [](bool b) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) { S->bArcAssist = b; S->SaveSettings(); } })));
    Aid.Add(K::Label(K::Txt(TEXT("Raises the aim to match the focused distance in still air. Wind and target motion are still yours to judge.")),
        Caption, Muted, false, true), Tight);

    K::FColumn Body;
    Body.Add(K::Card(Target.Done()), 0.f).Add(K::Card(Motion.Done())).Add(K::Card(Air.Done())).Add(K::Card(Aid.Done()));

    K::FRow Footer;
    K::FButtonSpec Start;
    Start.Text = K::Txt(TEXT("Start"));
    Start.bPrimary = true;
    Start.bCentre = true;
    Start.MinWidth = 180.f;
    Start.OnClick = [Self]()
    {
        UDeadlineUI* U = Self.Get();
        if (!U) return;
        const FDeadlineStation Copy = U->Draft;
        U->StartStation(Copy);
    };
    K::FButtonSpec Back;
    Back.Text = K::Txt(TEXT("Back"));
    Back.bCentre = true;
    Back.MinWidth = 140.f;
    Back.OnClick = [Self]() { if (UDeadlineUI* U = Self.Get()) U->Back(); };
    Footer.Add(K::Button(Ctx, Start)).Add(K::Button(Ctx, Back));

    return K::Page(K::Txt(TEXT("Practice setup")), Draft.Title, K::Scroll(Body.Done()), Footer.Done());
}

TSharedRef<SWidget> UDeadlineUI::BuildWeather()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    const K::FCtx Reader{Ctx.Ui, nullptr};

    // Only an unrestricted attempt that has not been launched may change the air.
    const auto Open = [Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        return F && F->Phase == EDeadlinePhase::Ready && !F->bPaused
            && (F->Station.Mode == EDeadlineMode::FreePractice || F->Station.Mode == EDeadlineMode::MovingTargetLab);
    };
    const auto GetFlow = [Reader]() { return Reader.Flow(); };

    FEnvAccess Env;
    Env.Enabled = Open;
    Env.Speed = [Self]() { const UDeadlineUI* U = Self.Get(); return U ? static_cast<float>(U->WindChoice.Speed) : 0.f; };
    Env.SetSpeed = [Self, GetFlow](float V)
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = GetFlow();
        if (U && F) { U->WindChoice.Speed = V; F->SetWind(U->WindChoice); }
    };
    Env.Heading = [Self]() { const UDeadlineUI* U = Self.Get(); return U ? static_cast<float>(FMath::Fmod(U->WindChoice.HeadingDegrees + 360.0, 360.0)) : 0.f; };
    Env.SetHeading = [Self, GetFlow](float V)
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = GetFlow();
        if (U && F) { U->WindChoice.HeadingDegrees = V; F->SetWind(U->WindChoice); }
    };
    Env.Gust = [Self]() { const UDeadlineUI* U = Self.Get(); return U ? static_cast<float>(U->WindChoice.GustFraction) : 0.f; };
    Env.SetGust = [Self, GetFlow](float V)
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = GetFlow();
        if (U && F) { U->WindChoice.GustFraction = V; F->SetWind(U->WindChoice); }
    };
    Env.Hour = [Self]() { const UDeadlineUI* U = Self.Get(); return U ? static_cast<float>(U->HourChoice) : 10.f; };
    Env.SetHour = [Self, GetFlow](float V)
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = GetFlow();
        if (U && F) { U->HourChoice = V; F->SetHour(V); }
    };
    Env.Weather = [Self]() { const UDeadlineUI* U = Self.Get(); return U ? static_cast<int32>(U->WeatherChoice) : 0; };
    Env.SetWeather = [Self, GetFlow](int32 I)
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = GetFlow();
        if (U && F) { U->WeatherChoice = static_cast<dl::WeatherKind>(I); F->SetWeather(U->WeatherChoice, 4.0); }
    };

    K::FColumn Col;
    Col.Add(K::Label(K::Txt(TEXT("Weather and wind")), Heading, Ink), 0.f);
    Col.Add(K::Hide(K::Label(K::Txt(TEXT("Conditions can only change before a shot in free practice and the moving target lab.")),
        Caption + 1, Muted, false, true), [Open]() { return !Open(); }), Tight);
    Col.Add(EnvironmentControls(Ctx, Env), Section);

    K::FButtonSpec Close;
    Close.Text = K::Txt(TEXT("Close"));
    Close.bCentre = true;
    Close.bPrimary = true;
    Close.MinWidth = 140.f;
    Close.OnClick = [Self]() { if (UDeadlineUI* U = Self.Get()) U->Back(); };
    Col.Add(K::Button(Ctx, Close), Section);

    return SNew(SHorizontalBox)
        .Visibility(EVisibility::SelfHitTestInvisible)
        + SHorizontalBox::Slot().AutoWidth()[K::Sidebar(K::Scroll(Col.Done()), 780.f)];
}
