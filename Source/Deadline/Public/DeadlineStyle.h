#pragma once
#include "CoreMinimal.h"
#ifdef _MSC_VER
#pragma warning(disable : 4459)  // short token names such as Gap are also used as local names
#endif
namespace DeadlineStyle
{
    // Neutral charcoal and off-white. Teal marks what happened, amber what the player predicted.
    inline const FLinearColor Panel(0.055f, 0.057f, 0.060f, 0.94f);
    inline const FLinearColor Ink(0.93f, 0.92f, 0.89f);
    inline const FLinearColor Actual(0.36f, 0.78f, 0.72f);
    inline const FLinearColor Predicted(0.93f, 0.64f, 0.26f);
    constexpr float Gap = 12.f;
    constexpr float Padding = 24.f;
    constexpr int32 Body = 16;
    constexpr int32 Heading = 30;

    // Surfaces. PanelSoft sits over the live scene, Scrim dims the whole frame behind a full page.
    inline const FLinearColor PanelSoft(0.055f, 0.057f, 0.060f, 0.84f);
    inline const FLinearColor Scrim(0.f, 0.f, 0.f, 0.52f);
    inline const FLinearColor Card(1.f, 1.f, 1.f, 0.05f);
    inline const FLinearColor Hairline(1.f, 1.f, 1.f, 0.14f);
    inline const FLinearColor Outline(0.f, 0.f, 0.f, 0.85f);

    // Text and signals.
    inline const FLinearColor Muted(0.64f, 0.65f, 0.66f);
    inline const FLinearColor Warning(0.88f, 0.42f, 0.36f);

    // Rhythm.
    constexpr float Tight = 6.f;
    constexpr float Section = 32.f;
    constexpr float Radius = 8.f;
    constexpr float FocusWidth = 2.5f;
    constexpr float ControlHeight = 44.f;
    constexpr float LabelWidth = 220.f;
    constexpr float MenuWidth = 340.f;
    constexpr float PageWidth = 1180.f;
    constexpr float MarkSize = 14.f;

    // Type sizes before the player's text scale.
    constexpr int32 Caption = 13;
    constexpr int32 Lead = 20;
    constexpr int32 Display = 56;

    // Seconds.
    constexpr float FadeOut = 0.10f;
    constexpr float FadeIn = 0.18f;
}
