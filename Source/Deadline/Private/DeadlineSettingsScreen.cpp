#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineController.h"
#include "DeadlineSettings.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Layout/SBox.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
// Resolution percentage that goes with each preset, per the performance table.
constexpr int32 PresetResolution[4] = {65, 75, 90, 100};

void ApplyPreset(UDeadlineSettings& S, int32 Level)
{
    Level = FMath::Clamp(Level, 0, 3);
    S.SetOverallScalabilityLevel(Level);
    S.SetResolutionScaleValueEx(static_cast<float>(PresetResolution[Level]));
    S.ApplySettings(false);
}

FString Humanize(const FString& Name)
{
    FString Out;
    for (int32 I = 0; I < Name.Len(); ++I)
    {
        if (I > 0 && FChar::IsUpper(Name[I]) && !FChar::IsUpper(Name[I - 1])) Out.AppendChar(TEXT(' '));
        Out.AppendChar(Name[I]);
    }
    return Out;
}

FString SlotLabel(const FName& SlotName)
{
    FString Action, Device;
    if (!SlotName.ToString().Split(TEXT("."), &Action, &Device)) return Humanize(SlotName.ToString());
    return Humanize(Action) + TEXT(" (") + Device.ToLower() + TEXT(")");
}

FKey EffectiveKey(const FName& SlotName)
{
    const UDeadlineSettings* S = UDeadlineSettings::Get();
    if (S)
        if (const FKey* Override = S->Bindings.Find(SlotName)) return *Override;
    const FKey* Default = ADeadlineController::DefaultBindings().Find(SlotName);
    return Default ? *Default : FKey();
}

TSharedRef<SWidget> Percent(const K::FCtx& Ctx, const FText& Name, float UDeadlineSettings::* Member)
{
    return K::Field(Name, K::Slider(Ctx,
        [Member]() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S ? S->*Member : 0.f; },
        [Member](float V) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->*Member = FMath::Clamp(V, 0.f, 1.f); },
        0.f, 1.f, 0.05f,
        [Member]() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return K::Plain(FString::Printf(TEXT("%.0f%%"), S ? S->*Member * 100.f : 0.f)); }));
}
}

TSharedRef<SWidget> UDeadlineUI::BuildSettings()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);

    K::FColumn Audio;
    Audio.Add(K::Heading(K::Txt(TEXT("Audio"))), 0.f);
    Audio.Add(Percent(Ctx, K::Txt(TEXT("Master")), &UDeadlineSettings::Master));
    Audio.Add(Percent(Ctx, K::Txt(TEXT("Environment")), &UDeadlineSettings::Environment));
    Audio.Add(Percent(Ctx, K::Txt(TEXT("Gameplay")), &UDeadlineSettings::Gameplay));
    Audio.Add(Percent(Ctx, K::Txt(TEXT("Music")), &UDeadlineSettings::Music));
    Audio.Add(Percent(Ctx, K::Txt(TEXT("Interface")), &UDeadlineSettings::Interface));

    K::FColumn Display_;
    Display_.Add(K::Heading(K::Txt(TEXT("Display"))), 0.f);
    Display_.Add(K::Field(K::Txt(TEXT("Quality preset")), K::Choice(Ctx,
        {K::Txt(TEXT("Low")), K::Txt(TEXT("Medium")), K::Txt(TEXT("High")), K::Txt(TEXT("Epic"))},
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S ? S->GetOverallScalabilityLevel() : -1; },
        [](int32 I) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) ApplyPreset(*S, I); })));
    Display_.Add(K::Field(K::Txt(TEXT("Resolution scale")), K::Slider(Ctx,
        []()
        {
            const UDeadlineSettings* S = UDeadlineSettings::Get();
            float Normalized = 0, Value = 75, Min = 0, Max = 100;
            if (S) S->GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
            return Value;
        },
        [](float V)
        {
            if (UDeadlineSettings* S = UDeadlineSettings::Get())
            {
                S->SetResolutionScaleValueEx(V);
                S->ApplySettings(false);
            }
        },
        50.f, 100.f, 5.f,
        []()
        {
            const UDeadlineSettings* S = UDeadlineSettings::Get();
            float Normalized = 0, Value = 75, Min = 0, Max = 100;
            if (S) S->GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
            return K::Plain(FString::Printf(TEXT("%.0f%%"), Value));
        })));
    Display_.Add(K::Field(K::Txt(TEXT("Frame rate limit")), K::Choice(Ctx,
        {K::Txt(TEXT("30")), K::Txt(TEXT("60")), K::Txt(TEXT("120"))},
        []()
        {
            const UDeadlineSettings* S = UDeadlineSettings::Get();
            const float Limit = S ? S->GetFrameRateLimit() : 60.f;
            return FMath::IsNearlyEqual(Limit, 30.f) ? 0 : FMath::IsNearlyEqual(Limit, 60.f) ? 1 : FMath::IsNearlyEqual(Limit, 120.f) ? 2 : -1;
        },
        [](int32 I)
        {
            if (UDeadlineSettings* S = UDeadlineSettings::Get())
            {
                S->SetFrameRateLimit(I == 0 ? 30.f : I == 1 ? 60.f : 120.f);
                S->ApplySettings(false);
            }
        })));

    K::FColumn Controls;
    Controls.Add(K::Heading(K::Txt(TEXT("Controls"))), 0.f);
    Controls.Add(K::Field(K::Txt(TEXT("Look sensitivity")), K::Slider(Ctx,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S ? S->Sensitivity : 1.f; },
        [](float V) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->Sensitivity = FMath::Clamp(V, 0.2f, 3.f); },
        0.2f, 3.f, 0.05f,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return K::Plain(FString::Printf(TEXT("%.2fx"), S ? S->Sensitivity : 1.f)); })));
    Controls.Add(K::Field(K::Txt(TEXT("Invert vertical look")), K::Toggle(Ctx,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S && S->bInvertY; },
        [](bool b) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->bInvertY = b; })));
    Controls.Add(K::Heading(K::Txt(TEXT("Key bindings"))), Section);
    Controls.Add(K::Live([Self]() { const UDeadlineUI* U = Self.Get(); return U ? K::Plain(U->Notice) : FText::GetEmpty(); }, Body, Ink, false, true), Tight);

    TArray<FName> Slots;
    ADeadlineController::DefaultBindings().GetKeys(Slots);
    Slots.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
    for (const FName& SlotName : Slots)
    {
        // Sticks, triggers read as axes and the mouse stay fixed; only discrete inputs are remapped.
        const FKey Default = ADeadlineController::DefaultBindings()[SlotName];
        const bool bFixed = !Default.IsValid() || Default.IsAxis1D() || Default.IsAxis2D() || Default.IsAxis3D();
        const FString Name = SlotLabel(SlotName);
        K::FRow Row;
        Row.Fill(K::Label(K::Plain(Name), Body, Muted), 0.f, 1.f);
        Row.Add(K::Live([Self, SlotName]()
        {
            const UDeadlineUI* U = Self.Get();
            if (U && U->PendingBinding == SlotName) return K::Txt(TEXT("Press a key..."));
            const FKey Key = EffectiveKey(SlotName);
            return Key.IsValid() ? Key.GetDisplayName(false) : K::Txt(TEXT("Unbound"));
        }, Body, Ink, true), Gap);
        if (!bFixed)
        {
            K::FButtonSpec Spec;
            Spec.Text = K::Txt(TEXT("Change"));
            Spec.bCentre = true;
            Spec.MinWidth = 120.f;
            Spec.Selected = [Self, SlotName]() { const UDeadlineUI* U = Self.Get(); return U && U->PendingBinding == SlotName; };
            Spec.OnClick = [Self, SlotName]()
            {
                UDeadlineUI* U = Self.Get();
                if (!U) return;
                const bool bCancel = U->PendingBinding == SlotName;
                U->PendingBinding = bCancel ? NAME_None : SlotName;
                U->Notice = bCancel ? FString() : FString(TEXT("Press the new key. Escape cancels."));
            };
            Row.Add(K::Button(Ctx, Spec), Gap);
        }
        else
        {
            Row.Add(K::Label(K::Txt(TEXT("Fixed")), Caption + 1, Muted), Gap);
        }
        Controls.Add(Row.Done(), Tight);
    }
    K::FButtonSpec ResetKeys;
    ResetKeys.Text = K::Txt(TEXT("Restore default bindings"));
    ResetKeys.MinWidth = 260.f;
    ResetKeys.OnClick = [Self]()
    {
        UDeadlineUI* U = Self.Get();
        UDeadlineSettings* S = UDeadlineSettings::Get();
        if (!U || !S) return;
        S->Bindings.Empty();
        if (ADeadlineController* C = Cast<ADeadlineController>(U->GetOwningPlayer())) C->RebuildMappings();
        U->PendingBinding = NAME_None;
        U->Notice = TEXT("Default bindings restored.");
    };
    Controls.Add(K::Button(Ctx, ResetKeys), Gap);

    K::FColumn Access;
    Access.Add(K::Heading(K::Txt(TEXT("Accessibility"))), 0.f);
    Access.Add(K::Field(K::Txt(TEXT("HUD")), K::Choice(Ctx, {K::Txt(TEXT("Full")), K::Txt(TEXT("Minimal"))},
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S && S->HudMode == EDeadlineHud::Minimal ? 1 : 0; },
        [](int32 I) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->HudMode = I == 1 ? EDeadlineHud::Minimal : EDeadlineHud::Full; })));
    Access.Add(K::Field(K::Txt(TEXT("Text size")), K::Slider(Ctx,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S ? S->TextScale : 1.f; },
        [](float V) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->TextScale = FMath::Clamp(V, 0.8f, 1.6f); },
        0.8f, 1.6f, 0.05f,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return K::Plain(FString::Printf(TEXT("%.0f%%"), (S ? S->TextScale : 1.f) * 100.f)); })));
    Access.Add(K::Field(K::Txt(TEXT("Reduced motion")), K::Toggle(Ctx,
        []() { const UDeadlineSettings* S = UDeadlineSettings::Get(); return S && S->bReducedMotion; },
        [](bool b) { if (UDeadlineSettings* S = UDeadlineSettings::Get()) S->bReducedMotion = b; })));
    Access.Add(K::Label(K::Txt(TEXT("Reduced motion removes screen fades, head bob and scope drift.")), Caption, Muted, false, true), Tight);

    struct FSwatch { const TCHAR* Name; FLinearColor Colour; };
    static const FSwatch Swatches[] = {
        {TEXT("White"), FLinearColor(1.f, 1.f, 1.f)}, {TEXT("Red"), FLinearColor(1.f, 0.22f, 0.2f)},
        {TEXT("Green"), FLinearColor(0.35f, 1.f, 0.45f)}, {TEXT("Amber"), FLinearColor(1.f, 0.72f, 0.2f)},
        {TEXT("Cyan"), FLinearColor(0.3f, 0.9f, 1.f)}};
    TArray<FText> SwatchNames;
    for (const FSwatch& W : Swatches) SwatchNames.Add(K::Txt(W.Name));
    Access.Add(K::Field(K::Txt(TEXT("Reticle colour")), K::Choice(Ctx, SwatchNames,
        []()
        {
            const UDeadlineSettings* S = UDeadlineSettings::Get();
            if (!S) return 0;
            for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Swatches)); ++I)
                if (Swatches[I].Colour.Equals(S->ReticleColour, 0.02f)) return I;
            return -1;
        },
        [](int32 I)
        {
            if (UDeadlineSettings* S = UDeadlineSettings::Get())
                if (I >= 0 && I < static_cast<int32>(UE_ARRAY_COUNT(Swatches))) S->ReticleColour = Swatches[I].Colour;
        })));

    K::FColumn Body_;
    Body_.Add(K::Card(Audio.Done()), 0.f).Add(K::Card(Display_.Done())).Add(K::Card(Controls.Done())).Add(K::Card(Access.Done()));

    K::FRow Footer;
    K::FButtonSpec Done;
    Done.Text = K::Txt(TEXT("Done"));
    Done.bPrimary = true;
    Done.bCentre = true;
    Done.MinWidth = 160.f;
    Done.OnClick = [Self]() { if (UDeadlineUI* U = Self.Get()) U->LeaveSettings(); };
    K::FButtonSpec Reset;
    Reset.Text = K::Txt(TEXT("Restore defaults"));
    Reset.bCentre = true;
    Reset.MinWidth = 200.f;
    Reset.OnClick = [Self]()
    {
        UDeadlineUI* U = Self.Get();
        UDeadlineSettings* S = UDeadlineSettings::Get();
        if (!U || !S) return;
        S->SetToDefaults();
        S->ApplySettings(false);
        if (ADeadlineController* C = Cast<ADeadlineController>(U->GetOwningPlayer())) C->RebuildMappings();
        U->PendingBinding = NAME_None;
        U->Notice = TEXT("All settings restored to their defaults.");
    };
    Footer.Add(K::Button(Ctx, Done)).Add(K::Button(Ctx, Reset));

    return K::Page(K::Txt(TEXT("Settings")), K::Txt(TEXT("Changes apply immediately and are saved when you leave this page.")),
        K::Scroll(Body_.Done()), Footer.Done());
}
