#pragma once
#include "CoreMinimal.h"
#include "DeadlineStyle.h"
#include "DeadlineTypes.h"
#include "Widgets/SWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"

class ADeadlineFlow;
class UDeadlineUI;
class UDeadlineInstrument;

// Small layer over Slate shared by every screen: scaled text, buttons with a visible focus state,
// sliders with step buttons so keyboard and gamepad reach every value, and page scaffolding.
namespace DeadlineKit
{
struct FCtx
{
    TWeakObjectPtr<UDeadlineUI> Ui;
    // Receives the first enabled button built, so the screen can focus it.
    TWeakPtr<SWidget>* FocusSlot = nullptr;

    ADeadlineFlow* Flow() const;
    UDeadlineInstrument* Instrument() const;
    void Sound(const char* Cue) const;
};

float Scale();
// The UI feeds in its laid-out size each frame so pages can cap their width.
void SetView(const FVector2f& Size);
float ViewWidth();
float ViewHeight();
TAttribute<FSlateFontInfo> Font(int32 Size, bool bBold = false);
inline FText Txt(const TCHAR* Text) { return FText::FromString(Text); }
FText Fixed(double Value, int32 Decimals);
FText Plain(const FString& Text);
// Core strings are UTF-8 char arrays.
FString Utf(const char* Text);
FText Narrow(const char* Text);

TSharedRef<SWidget> Label(const FText& Text, int32 Size = DeadlineStyle::Body, const FLinearColor& Colour = DeadlineStyle::Ink,
    bool bBold = false, bool bWrap = false);
TSharedRef<SWidget> Live(TFunction<FText()> Text, int32 Size = DeadlineStyle::Body, const FLinearColor& Colour = DeadlineStyle::Ink,
    bool bBold = false, bool bWrap = false);
TSharedRef<SWidget> Space(float Width, float Height);
TSharedRef<SWidget> Hide(TSharedRef<SWidget> Content, TFunction<bool()> Visible);

struct FButtonSpec
{
    TAttribute<FText> Text;
    TFunction<void()> OnClick;
    TFunction<bool()> Selected;
    TFunction<bool()> Enabled;
    bool bPrimary = false;
    bool bCentre = false;
    float MinWidth = 0.f;
    int32 Size = DeadlineStyle::Body;
};

TSharedRef<SWidget> Button(const FCtx& Ctx, const FButtonSpec& Spec);
TSharedRef<SWidget> ButtonWith(const FCtx& Ctx, const FButtonSpec& Spec, TSharedRef<SWidget> Content);
TSharedRef<SWidget> Slider(const FCtx& Ctx, TFunction<float()> Get, TFunction<void(float)> Set, float Min, float Max, float Step,
    TFunction<FText()> Value, TFunction<bool()> Enabled = nullptr);
TSharedRef<SWidget> Choice(const FCtx& Ctx, const TArray<FText>& Options, TFunction<int32()> Get, TFunction<void(int32)> Set,
    TFunction<bool()> Enabled = nullptr);
TSharedRef<SWidget> Toggle(const FCtx& Ctx, TFunction<bool()> Get, TFunction<void(bool)> Set);
TSharedRef<SWidget> Field(const FText& Name, TSharedRef<SWidget> Control);
TSharedRef<SWidget> Heading(const FText& Text);
TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, const FMargin& Padding = FMargin(DeadlineStyle::Gap + 4.f));
TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, const FMargin& Padding = FMargin(DeadlineStyle::Gap + 4.f));
TSharedRef<SWidget> Scroll(TSharedRef<SWidget> Content);
// Full-height dark column on the left, leaving the scene visible beside it.
TSharedRef<SWidget> Sidebar(TSharedRef<SWidget> Content, float Width);
// Centred panel over a dimmed scene.
TSharedRef<SWidget> Dialog(TSharedRef<SWidget> Content, float Width);
// 07:30 style clock from fractional hours.
FText Clock(double Hours);
TSharedRef<SWidget> Page(const FText& Title, const FText& Sub, TSharedRef<SWidget> Body, TSharedRef<SWidget> Footer);

// Player-facing names, shared so every screen says the same thing.
FText ModeName(EDeadlineMode Mode);
FText ModelName(EDeadlineTarget Model);
FText WeatherName(dl::WeatherKind Kind);
FText MotionName(dl::MotionKind Kind);
// One line about a catalogue entry: target, motion, limits.
FString Describe(const FDeadlineStation& Station);

struct FColumn
{
    TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
    bool bFirst = true;
    FColumn& Add(TSharedRef<SWidget> Item, float Top = DeadlineStyle::Gap);
    FColumn& Fill(TSharedRef<SWidget> Item, float Top = DeadlineStyle::Gap);
    TSharedRef<SWidget> Done() const { return Box; }
};

struct FRow
{
    TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
    bool bFirst = true;
    FRow& Add(TSharedRef<SWidget> Item, float Left = DeadlineStyle::Gap);
    FRow& Fill(TSharedRef<SWidget> Item, float Left = DeadlineStyle::Gap, float Weight = 1.f);
    TSharedRef<SWidget> Done() const { return Box; }
};
}
