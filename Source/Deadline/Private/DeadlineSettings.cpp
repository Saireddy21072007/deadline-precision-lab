#include "DeadlineSettings.h"
#include "Engine/Engine.h"

namespace
{
float Sane(float Value, float Lo, float Hi, float Fallback)
{
    return FMath::IsFinite(Value) ? FMath::Clamp(Value, Lo, Hi) : Fallback;
}
}

UDeadlineSettings* UDeadlineSettings::Get()
{
    return GEngine ? Cast<UDeadlineSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UDeadlineSettings::SetToDefaults()
{
    Super::SetToDefaults();
    Master = 1.f;
    Environment = 0.8f;
    Gameplay = 1.f;
    Music = 0.4f;
    Interface = 0.8f;
    Sensitivity = 1.f;
    bInvertY = false;
    bReducedMotion = false;
    bArcAssist = true;
    TextScale = 1.f;
    ReticleColour = FLinearColor::White;
    HudMode = EDeadlineHud::Full;
    Bindings.Empty();

    // Medium, with its 75 percent resolution, at 60 frames per second.
    SetOverallScalabilityLevel(1);
    SetResolutionScaleValueEx(75.f);
    SetFrameRateLimit(60.f);
}

void UDeadlineSettings::Sanitise()
{
    Master = Sane(Master, 0.f, 1.f, 1.f);
    Environment = Sane(Environment, 0.f, 1.f, 0.8f);
    Gameplay = Sane(Gameplay, 0.f, 1.f, 1.f);
    Music = Sane(Music, 0.f, 1.f, 0.4f);
    Interface = Sane(Interface, 0.f, 1.f, 0.8f);
    Sensitivity = Sane(Sensitivity, 0.2f, 3.f, 1.f);
    TextScale = Sane(TextScale, 0.8f, 1.6f, 1.f);
    ReticleColour = FLinearColor(Sane(ReticleColour.R, 0.f, 1.f, 1.f), Sane(ReticleColour.G, 0.f, 1.f, 1.f),
        Sane(ReticleColour.B, 0.f, 1.f, 1.f), 1.f);
    if (static_cast<uint8>(HudMode) > static_cast<uint8>(EDeadlineHud::Minimal)) HudMode = EDeadlineHud::Full;
    for (auto It = Bindings.CreateIterator(); It; ++It)
        if (It.Key().IsNone() || !It.Value().IsValid()) It.RemoveCurrent();

    const float Rate = GetFrameRateLimit();
    if (!FMath::IsFinite(Rate) || Rate < 0.f) SetFrameRateLimit(60.f);
}

void UDeadlineSettings::ApplySettings(bool bCheckForCommandLineOverrides)
{
    Sanitise();
    // The base class pushes the scalability groups, resolution quality and frame cap to the engine.
    Super::ApplySettings(bCheckForCommandLineOverrides);
}

float UDeadlineSettings::Gain(EDeadlineBus Bus) const
{
    const float Main = Sane(Master, 0.f, 1.f, 1.f);
    switch (Bus)
    {
    case EDeadlineBus::Master: return Main;
    case EDeadlineBus::Environment: return Main * Sane(Environment, 0.f, 1.f, 0.8f);
    case EDeadlineBus::Gameplay: return Main * Sane(Gameplay, 0.f, 1.f, 1.f);
    case EDeadlineBus::Music: return Main * Sane(Music, 0.f, 1.f, 0.4f);
    case EDeadlineBus::Interface: return Main * Sane(Interface, 0.f, 1.f, 0.8f);
    }
    return Main;
}
