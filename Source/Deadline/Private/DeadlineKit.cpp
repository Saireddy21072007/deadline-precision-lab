#include "DeadlineKit.h"
#include "DeadlineUI.h"
#include "DeadlineFlow.h"
#include "DeadlineAudio.h"
#include "DeadlineSettings.h"
#include "DeadlineCharacter.h"
#include "DeadlineInstrument.h"
#include "Engine/World.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

using namespace DeadlineStyle;

namespace DeadlineKit
{
namespace
{
FVector2f GView(1920.f, 1080.f);

FLinearColor WithAlpha(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }

struct FBrushes
{
    FSlateColorBrush Scrim{DeadlineStyle::Scrim};
    FSlateColorBrush Plain{FLinearColor::White};
    FSlateRoundedBoxBrush PanelBrush{DeadlineStyle::PanelSoft, Radius * 1.5f, DeadlineStyle::Hairline, 1.f};
    FSlateRoundedBoxBrush CardBrush{DeadlineStyle::Card, Radius, DeadlineStyle::Hairline, 1.f};
    // Index: primary 8, selected 4, then idle 0, hover 1, pressed 2, focus 3.
    TArray<FSlateBrush> Buttons;
    FButtonStyle Flat;
    FSliderStyle SliderStyle;
    FSlateRoundedBoxBrush Bar{WithAlpha(FLinearColor::White, 0.22f), 2.f};
    FSlateRoundedBoxBrush Thumb{DeadlineStyle::Ink, 8.f, FVector2f(16.f, 16.f)};
    FSlateRoundedBoxBrush ThumbHover{DeadlineStyle::Actual, 8.f, FVector2f(16.f, 16.f)};

    FBrushes()
    {
        const FSlateNoResource None;
        Flat.SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None)
            .SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));

        SliderStyle.SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetDisabledBarImage(Bar)
            .SetNormalThumbImage(Thumb).SetHoveredThumbImage(ThumbHover).SetDisabledThumbImage(Thumb)
            .SetBarThickness(4.f);

        const float Fill[4] = {0.06f, 0.12f, 0.20f, 0.12f};
        const float Accent[4] = {0.16f, 0.26f, 0.38f, 0.30f};
        const float Soft[4] = {0.12f, 0.18f, 0.26f, 0.18f};
        Buttons.Reserve(16);
        for (int32 Primary = 0; Primary < 2; ++Primary)
        for (int32 Selected = 0; Selected < 2; ++Selected)
        for (int32 State = 0; State < 4; ++State)
        {
            FLinearColor Body = WithAlpha(FLinearColor::White, Fill[State]);
            FLinearColor Edge = State == 1 ? WithAlpha(FLinearColor::White, 0.30f) : DeadlineStyle::Hairline;
            float Width = 1.f;
            if (Primary) { Body = WithAlpha(DeadlineStyle::Actual, Accent[State]); Edge = WithAlpha(DeadlineStyle::Actual, 0.9f); Width = 1.5f; }
            else if (Selected) { Body = WithAlpha(DeadlineStyle::Actual, Soft[State]); Edge = WithAlpha(DeadlineStyle::Actual, 0.9f); Width = 1.5f; }
            if (State == 3) { Edge = DeadlineStyle::Ink; Width = FocusWidth; }
            Buttons.Add(FSlateRoundedBoxBrush(Body, Radius, Edge, Width));
        }
    }
};

const FBrushes& B()
{
    static const FBrushes Instance;
    return Instance;
}
}

ADeadlineFlow* FCtx::Flow() const
{
    const UDeadlineUI* U = Ui.Get();
    UWorld* World = U ? U->GetWorld() : nullptr;
    return World ? World->GetAuthGameMode<ADeadlineFlow>() : nullptr;
}

UDeadlineInstrument* FCtx::Instrument() const
{
    const UDeadlineUI* U = Ui.Get();
    const ADeadlineCharacter* Pawn = U ? Cast<ADeadlineCharacter>(U->GetOwningPlayerPawn()) : nullptr;
    return Pawn ? Pawn->Instrument.Get() : nullptr;
}

void FCtx::Sound(const char* Cue) const
{
    ADeadlineFlow* F = Flow();
    if (F && F->Audio) F->Audio->Play(FName(Cue), EDeadlineBus::Interface);
}

float Scale()
{
    const UDeadlineSettings* S = UDeadlineSettings::Get();
    const float V = S ? S->TextScale : 1.f;
    return FMath::IsFinite(V) ? FMath::Clamp(V, 0.75f, 1.75f) : 1.f;
}

void SetView(const FVector2f& Size)
{
    if (Size.X > 64.f && Size.Y > 64.f) GView = Size;
}
float ViewWidth() { return GView.X; }
float ViewHeight() { return GView.Y; }

TAttribute<FSlateFontInfo> Font(int32 Size, bool bBold)
{
    return TAttribute<FSlateFontInfo>::CreateLambda([Size, bBold]()
    {
        return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::Max(8, FMath::RoundToInt(Size * Scale())));
    });
}

FText Fixed(double Value, int32 Decimals)
{
    return FText::FromString(FString::Printf(TEXT("%.*f"), Decimals, FMath::IsFinite(Value) ? Value : 0.0));
}

FText Plain(const FString& Text) { return FText::FromString(Text); }
FString Utf(const char* Text) { return FString(UTF8_TO_TCHAR(Text ? Text : "")); }
FText Narrow(const char* Text) { return FText::FromString(Utf(Text)); }

TSharedRef<SWidget> Label(const FText& Text, int32 Size, const FLinearColor& Colour, bool bBold, bool bWrap)
{
    return SNew(STextBlock).Text(Text).Font(Font(Size, bBold)).ColorAndOpacity(Colour).AutoWrapText(bWrap);
}

TSharedRef<SWidget> Live(TFunction<FText()> Text, int32 Size, const FLinearColor& Colour, bool bBold, bool bWrap)
{
    return SNew(STextBlock)
        .Text(TAttribute<FText>::CreateLambda([Text]() { return Text(); }))
        .Font(Font(Size, bBold)).ColorAndOpacity(Colour).AutoWrapText(bWrap);
}

TSharedRef<SWidget> Space(float Width, float Height)
{
    return SNew(SBox).WidthOverride(Width).HeightOverride(Height);
}

TSharedRef<SWidget> Hide(TSharedRef<SWidget> Content, TFunction<bool()> Visible)
{
    return SNew(SBox)
        .Visibility(TAttribute<EVisibility>::CreateLambda([Visible]()
            { return !Visible || Visible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }))
        [Content];
}

TSharedRef<SWidget> ButtonWith(const FCtx& Ctx, const FButtonSpec& Spec, TSharedRef<SWidget> Content)
{
    const TSharedRef<TWeakPtr<SButton>> Holder = MakeShared<TWeakPtr<SButton>>();
    const TSharedRef<bool> bHadFocus = MakeShared<bool>(false);
    const TFunction<bool()> Enabled = Spec.Enabled;
    const TFunction<bool()> Selected = Spec.Selected;
    const bool bPrimary = Spec.bPrimary;
    const TFunction<void()> OnClick = Spec.OnClick;
    const FCtx Local{Ctx.Ui, nullptr};

    const TAttribute<const FSlateBrush*> Image = TAttribute<const FSlateBrush*>::CreateLambda(
        [Holder, bHadFocus, Enabled, Selected, bPrimary, Local]() -> const FSlateBrush*
    {
        const TSharedPtr<SButton> W = Holder->Pin();
        const bool bOn = !Enabled || Enabled();
        const bool bFocus = bOn && W.IsValid() && W->HasKeyboardFocus();
        const bool bHover = bOn && W.IsValid() && W->IsHovered();
        const bool bPress = bOn && W.IsValid() && W->IsPressed();
        // Navigation by key or stick gets the hover tick that the mouse gets from OnHovered.
        if (bFocus && !*bHadFocus && !bHover) Local.Sound("UI_Hover");
        *bHadFocus = bFocus;
        const int32 State = bPress ? 2 : bFocus ? 3 : bHover ? 1 : 0;
        const bool bSel = Selected && Selected();
        return &B().Buttons[(bPrimary ? 8 : 0) + (bSel ? 4 : 0) + State];
    });

    const TSharedRef<SWidget> Marker = SNew(SBox).WidthOverride(4.f).HeightOverride(18.f)
        .Visibility(TAttribute<EVisibility>::CreateLambda([Selected]()
            { return Selected && Selected() ? EVisibility::Visible : EVisibility::Hidden; }))
        [SNew(SBorder).BorderImage(&B().Plain).BorderBackgroundColor(DeadlineStyle::Actual)];

    const TSharedRef<SWidget> Body = SNew(SBorder)
        .BorderImage(Image)
        .Padding(FMargin(16.f, 10.f))
        .VAlign(VAlign_Center)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)[Marker]
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).HAlign(Spec.bCentre ? HAlign_Center : HAlign_Left)[Content]
        ];

    const TSharedRef<SButton> Btn = SNew(SButton)
        .ButtonStyle(&B().Flat)
        .ContentPadding(FMargin(0.f))
        .IsEnabled(TAttribute<bool>::CreateLambda([Enabled]() { return !Enabled || Enabled(); }))
        .OnClicked(FOnClicked::CreateLambda([Local, OnClick]()
        {
            Local.Sound("UI_Click");
            if (OnClick) OnClick();
            return FReply::Handled();
        }))
        .OnHovered(FSimpleDelegate::CreateLambda([Local, Enabled]()
        {
            if (!Enabled || Enabled()) Local.Sound("UI_Hover");
        }))
        [Body];
    *Holder = Btn;

    if (Ctx.FocusSlot && !Ctx.FocusSlot->IsValid() && (!Enabled || Enabled())) *Ctx.FocusSlot = Btn;

    return SNew(SBox).MinDesiredWidth(Spec.MinWidth).MinDesiredHeight(ControlHeight)[Btn];
}

TSharedRef<SWidget> Button(const FCtx& Ctx, const FButtonSpec& Spec)
{
    const TFunction<bool()> Enabled = Spec.Enabled;
    const TFunction<bool()> Selected = Spec.Selected;
    const TSharedRef<SWidget> Text = SNew(STextBlock)
        .Text(Spec.Text)
        .Font(TAttribute<FSlateFontInfo>::CreateLambda([Size = Spec.Size, Selected]()
        {
            return FCoreStyle::GetDefaultFontStyle(Selected && Selected() ? "Bold" : "Regular", FMath::Max(8, FMath::RoundToInt(Size * Scale())));
        }))
        .ColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([Enabled]()
        {
            return FSlateColor(!Enabled || Enabled() ? DeadlineStyle::Ink : DeadlineStyle::Muted);
        }));
    return ButtonWith(Ctx, Spec, Text);
}

TSharedRef<SWidget> Slider(const FCtx& Ctx, TFunction<float()> Get, TFunction<void(float)> Set, float Min, float Max, float Step,
    TFunction<FText()> Value, TFunction<bool()> Enabled)
{
    const float Span = FMath::Max(Max - Min, KINDA_SMALL_NUMBER);
    const auto Apply = [Set, Min, Max, Step](float V) { Set(FMath::Clamp(FMath::GridSnap(V, Step), Min, Max)); };

    FButtonSpec Less;
    Less.Text = FText::FromString(TEXT("-"));
    Less.bCentre = true;
    Less.MinWidth = ControlHeight;
    Less.Enabled = Enabled;
    Less.OnClick = [Get, Apply, Step]() { Apply(Get() - Step); };
    FButtonSpec More = Less;
    More.Text = FText::FromString(TEXT("+"));
    More.OnClick = [Get, Apply, Step]() { Apply(Get() + Step); };

    const TSharedRef<SWidget> Bar = SNew(SBox).MinDesiredWidth(220.f).VAlign(VAlign_Center)
    [
        SNew(SSlider)
        .Style(&B().SliderStyle)
        .IsFocusable(false)
        .IsEnabled(TAttribute<bool>::CreateLambda([Enabled]() { return !Enabled || Enabled(); }))
        .Value(TAttribute<float>::CreateLambda([Get, Min, Span]() { return FMath::Clamp((Get() - Min) / Span, 0.f, 1.f); }))
        .OnValueChanged(FOnFloatValueChanged::CreateLambda([Apply, Min, Span](float V) { Apply(Min + V * Span); }))
    ];

    const TSharedRef<SWidget> Text = SNew(SBox).MinDesiredWidth(104.f).VAlign(VAlign_Center)
    [
        SNew(STextBlock).Justification(ETextJustify::Right)
        .Text(TAttribute<FText>::CreateLambda([Value]() { return Value(); }))
        .Font(Font(Body)).ColorAndOpacity(DeadlineStyle::Ink)
    ];

    FRow Row;
    Row.Add(Button(Ctx, Less), 0.f).Fill(Bar, Tight).Add(Button(Ctx, More), Tight).Add(Text, Gap);
    return Row.Done();
}

TSharedRef<SWidget> Choice(const FCtx& Ctx, const TArray<FText>& Options, TFunction<int32()> Get, TFunction<void(int32)> Set,
    TFunction<bool()> Enabled)
{
    const TSharedRef<SWrapBox> Row = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(Tight, Tight));
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        FButtonSpec Spec;
        Spec.Text = Options[I];
        Spec.bCentre = true;
        Spec.Enabled = Enabled;
        Spec.Selected = [Get, I]() { return Get() == I; };
        Spec.OnClick = [Set, I]() { Set(I); };
        Row->AddSlot()[Button(Ctx, Spec)];
    }
    return Row;
}

TSharedRef<SWidget> Toggle(const FCtx& Ctx, TFunction<bool()> Get, TFunction<void(bool)> Set)
{
    return Choice(Ctx, {FText::FromString(TEXT("Off")), FText::FromString(TEXT("On"))},
        [Get]() { return Get() ? 1 : 0; }, [Set](int32 I) { Set(I == 1); });
}

TSharedRef<SWidget> Field(const FText& Name, TSharedRef<SWidget> Control)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(LabelWidth)[Label(Name, Body, DeadlineStyle::Muted)]]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Control];
}

TSharedRef<SWidget> Heading(const FText& Text)
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Label(Text, Lead, DeadlineStyle::Ink)]
        + SVerticalBox::Slot().AutoHeight().Padding(0.f, Tight, 0.f, 0.f)
            [SNew(SBox).HeightOverride(1.f)[SNew(SBorder).BorderImage(&B().Plain).BorderBackgroundColor(DeadlineStyle::Hairline)]];
}

TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, const FMargin& Padding)
{
    return SNew(SBorder).BorderImage(&B().CardBrush).Padding(Padding)[Content];
}

TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, const FMargin& Padding)
{
    return SNew(SBorder).BorderImage(&B().PanelBrush).Padding(Padding)[Content];
}

TSharedRef<SWidget> Scroll(TSharedRef<SWidget> Content)
{
    return SNew(SScrollBox)
        + SScrollBox::Slot().Padding(0.f, 0.f, Gap, 0.f)[Content];
}

TSharedRef<SWidget> Sidebar(TSharedRef<SWidget> Content, float Width)
{
    return SNew(SBox).WidthOverride(Width)
    [
        SNew(SBorder)
        .BorderImage(&B().Plain)
        .BorderBackgroundColor(DeadlineStyle::PanelSoft)
        .Padding(FMargin(Section, Section))
        [Content]
    ];
}

TSharedRef<SWidget> Dialog(TSharedRef<SWidget> Content, float Width)
{
    return SNew(SBorder)
        .BorderImage(&B().Scrim)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(Width)[Panel(Content, FMargin(Section))]];
}

FText Clock(double Hours)
{
    const int32 Total = FMath::Clamp(FMath::RoundToInt(static_cast<float>(FMath::Fmod(FMath::Max(Hours, 0.0), 24.0)) * 60.f), 0, 24 * 60 - 1);
    return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60));
}

TSharedRef<SWidget> Page(const FText& Title, const FText& Sub, TSharedRef<SWidget> Body, TSharedRef<SWidget> Footer)
{
    FColumn Col;
    Col.Add(Label(Title, 44, DeadlineStyle::Ink), 0.f);
    if (!Sub.IsEmpty()) Col.Add(Label(Sub, Lead, DeadlineStyle::Muted, false, true), Tight);
    Col.Fill(Body, Edge).Add(Footer, Edge);
    return SNew(SBorder)
        .BorderImage(&B().Scrim)
        .Padding(FMargin(Edge, Edge * 1.5f))
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Fill)
        [
            SNew(SBox).WidthOverride(TAttribute<FOptionalSize>::CreateLambda([]()
                { return FOptionalSize(FMath::Min(PageWidth, FMath::Max(480.f, ViewWidth() - Edge * 2.f))); }))
            [Col.Done()]
        ];
}

FText ModeName(EDeadlineMode Mode)
{
    switch (Mode)
    {
    case EDeadlineMode::TrainingAcademy: return Txt(TEXT("Field training"));
    case EDeadlineMode::FreePractice: return Txt(TEXT("Free practice"));
    case EDeadlineMode::PrecisionChallenge: return Txt(TEXT("Precision challenges"));
    case EDeadlineMode::MovingTargetLab: return Txt(TEXT("Moving target lab"));
    case EDeadlineMode::EnvironmentalChallenge: return Txt(TEXT("Environmental challenges"));
    }
    return FText::GetEmpty();
}

FText ModelName(EDeadlineTarget Model)
{
    switch (Model)
    {
    case EDeadlineTarget::Plate: return Txt(TEXT("Steel plate"));
    case EDeadlineTarget::Geometric: return Txt(TEXT("Steel shape"));
    case EDeadlineTarget::Robot: return Txt(TEXT("Robot"));
    }
    return FText::GetEmpty();
}

FText WeatherName(dl::WeatherKind Kind)
{
    switch (Kind)
    {
    case dl::WeatherKind::Clear: return Txt(TEXT("Clear"));
    case dl::WeatherKind::Cloudy: return Txt(TEXT("Cloudy"));
    case dl::WeatherKind::Fog: return Txt(TEXT("Fog"));
    case dl::WeatherKind::LightRain: return Txt(TEXT("Light rain"));
    case dl::WeatherKind::HeavyRain: return Txt(TEXT("Heavy rain"));
    default: break;
    }
    return FText::GetEmpty();
}

FText MotionName(dl::MotionKind Kind)
{
    switch (Kind)
    {
    case dl::MotionKind::Stationary: return Txt(TEXT("Still"));
    case dl::MotionKind::Shuttle: return Txt(TEXT("Shuttle"));
    case dl::MotionKind::Sway: return Txt(TEXT("Sway"));
    case dl::MotionKind::StopAndGo: return Txt(TEXT("Stop and go"));
    default: break;
    }
    return FText::GetEmpty();
}

FString Describe(const FDeadlineStation& S)
{
    const dl::TargetFace& F = S.Target.Face;
    TArray<FString> Parts;
    Parts.Add(FString::Printf(TEXT("%s, %s %.2f m"), *ModelName(S.Target.Model).ToString(),
        F.Shape == dl::TargetShape::Circle ? TEXT("radius") : TEXT("half-width"), F.HalfSize));
    if (F.Motion.Kind != dl::MotionKind::Stationary)
        Parts.Add(FString::Printf(TEXT("%s, %.1f m/s"), *MotionName(F.Motion.Kind).ToString(), F.Motion.Speed));
    if (S.Course.Num() > 0) Parts.Add(FString::Printf(TEXT("%d targets"), 1 + S.Course.Num()));
    if (S.ShotLimit > 0) Parts.Add(FString::Printf(TEXT("%d shots"), S.ShotLimit));
    if (S.TimeLimit > 0) Parts.Add(FString::Printf(TEXT("%d s"), FMath::RoundToInt(static_cast<float>(S.TimeLimit))));
    if (S.PassMean > 0) Parts.Add(FString::Printf(TEXT("pass at %d"), S.PassMean));
    if (S.Weather != dl::WeatherKind::Clear) Parts.Add(WeatherName(S.Weather).ToString());
    return FString::Join(Parts, TEXT(", "));
}

FColumn& FColumn::Add(TSharedRef<SWidget> Item, float Top)
{
    Box->AddSlot().AutoHeight().Padding(0.f, bFirst ? 0.f : Top, 0.f, 0.f)[Item];
    bFirst = false;
    return *this;
}

FColumn& FColumn::Fill(TSharedRef<SWidget> Item, float Top)
{
    Box->AddSlot().FillHeight(1.f).Padding(0.f, bFirst ? 0.f : Top, 0.f, 0.f)[Item];
    bFirst = false;
    return *this;
}

FRow& FRow::Add(TSharedRef<SWidget> Item, float Left)
{
    Box->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(bFirst ? 0.f : Left, 0.f, 0.f, 0.f)[Item];
    bFirst = false;
    return *this;
}

FRow& FRow::Fill(TSharedRef<SWidget> Item, float Left, float Weight)
{
    Box->AddSlot().FillWidth(Weight).VAlign(VAlign_Center).Padding(bFirst ? 0.f : Left, 0.f, 0.f, 0.f)[Item];
    bFirst = false;
    return *this;
}
}
