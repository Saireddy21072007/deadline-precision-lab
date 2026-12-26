#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineGraph.h"
#include "DeadlineFlow.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
const FDeadlineShot* LastShotOf(const K::FCtx& Ctx)
{
    const ADeadlineFlow* F = Ctx.Flow();
    return F && F->LastShot.IsSet() ? &F->LastShot.GetValue() : nullptr;
}

FText CauseName(dl::Cause Cause)
{
    switch (Cause)
    {
    case dl::Cause::Aim: return K::Txt(TEXT("Your aim"));
    case dl::Cause::Wind: return K::Txt(TEXT("Wind"));
    case dl::Cause::Drag: return K::Txt(TEXT("Air resistance"));
    case dl::Cause::TargetMotion: return K::Txt(TEXT("Target movement"));
    }
    return FText::GetEmpty();
}

TSharedRef<SWidget> SignedBar(const FText& Name, float Value, float Range)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(96.f)[K::Label(Name, Body, Muted)]]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(Tight, 0.f)
            [SNew(SBox).MinDesiredWidth(180.f).HeightOverride(16.f)[SNew(SDeadlineBar).Value(Value).Range(Range)]]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(92.f)[SNew(STextBlock).Justification(ETextJustify::Right)
                .Text(K::Plain(FString::Printf(TEXT("%+.2f m"), Value))).Font(K::Font(Body)).ColorAndOpacity(Ink)]];
}

TSharedRef<SWidget> Fact(const FText& Name, const FText& Value)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f)[K::Label(Name, Body, Muted, false, true)]
        + SHorizontalBox::Slot().AutoWidth().Padding(Gap, 0.f, 0.f, 0.f)[K::Label(Value, Body, Ink, true, true)];
}
}

TSharedRef<SWidget> UDeadlineUI::BuildReview()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const K::FCtx Reader{Ctx.Ui, nullptr};
    const FDeadlineShot* Shot = LastShotOf(Reader);

    K::FRow Footer;
    K::FButtonSpec Next;
    Next.Text = TAttribute<FText>::CreateLambda([Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        return F && F->IsFinished() ? K::Txt(TEXT("Finish")) : K::Txt(TEXT("Next attempt"));
    });
    Next.bPrimary = true;
    Next.bCentre = true;
    Next.MinWidth = 180.f;
    Next.OnClick = [Reader]() { if (ADeadlineFlow* F = Reader.Flow()) F->ContinueSession(); };
    K::FButtonSpec Replay;
    Replay.Text = K::Txt(TEXT("Replay"));
    Replay.bCentre = true;
    Replay.MinWidth = 140.f;
    Replay.Enabled = [Reader]() { return LastShotOf(Reader) != nullptr; };
    Replay.OnClick = [Reader]() { if (ADeadlineFlow* F = Reader.Flow()) F->BeginReplay(); };
    K::FButtonSpec Menu;
    Menu.Text = K::Txt(TEXT("Main menu"));
    Menu.bCentre = true;
    Menu.MinWidth = 140.f;
    Menu.OnClick = [Reader]() { if (ADeadlineFlow* F = Reader.Flow()) F->ReturnToMenu(); };
    Footer.Add(K::Button(Ctx, Next)).Add(K::Button(Ctx, Replay)).Add(K::Button(Ctx, Menu));

    if (!Shot)
        return K::Page(K::Txt(TEXT("Results")), K::Txt(TEXT("No attempt has been recorded yet.")), SNullWidget::NullWidget, Footer.Done());

    const dl::ShotResult& R = Shot->Result;
    const bool bPredicted = Shot->Marker.IsSet();

    K::FColumn Score;
    Score.Add(K::Label(K::Txt(TEXT("Accuracy")), Body, Muted), 0.f);
    Score.Add(K::Label(K::Plain(FString::FromInt(Shot->Score.Accuracy)), Display, Ink), 0.f);
    Score.Add(K::Label(K::Txt(TEXT("Prediction")), Body, Muted), Gap);
    Score.Add(K::Label(bPredicted ? K::Plain(FString::FromInt(Shot->Score.Prediction)) : K::Txt(TEXT("No marker placed")),
        bPredicted ? Heading : Body, bPredicted ? Ink : Muted), 0.f);
    Score.Add(K::Label(!R.ReachedFace ? K::Txt(TEXT("The bullet did not reach the target."))
        : R.Hit ? K::Plain(FString::Printf(TEXT("Hit, ring %d of 5."), Shot->Score.Ring)) : K::Txt(TEXT("Missed the target face.")), Body, Ink, false, true), Gap);
    if (R.ReachedFace && bPredicted)
        Score.Add(K::Label(K::Plain(FString::Printf(TEXT("Your marker was %.2f m from where the bullet arrived."), Shot->Score.PredictionError)),
            Body, Muted, false, true), Tight);

    K::FColumn Diagram;
    Diagram.Add(SNew(SBox).WidthOverride(300.f).HeightOverride(300.f)
        [SNew(SDeadlineFace).Shot([Reader]() { return LastShotOf(Reader); })], 0.f);
    K::FRow Legend;
    Legend.Add(SNew(SDeadlineMark), 0.f).Add(K::Label(K::Txt(TEXT("Where it arrived")), Caption + 1, Muted), Tight)
        .Add(SNew(SDeadlineMark).bPredicted(true), Gap).Add(K::Label(K::Txt(TEXT("Your marker")), Caption + 1, Muted), Tight);
    Diagram.Add(Legend.Done(), Gap);
    Diagram.Add(K::Label(K::Txt(TEXT("Rings are one fifth of the target radius apart.")), Caption, Muted, false, true), Tight);

    K::FColumn Conditions;
    Conditions.Add(K::Heading(K::Txt(TEXT("Conditions"))), 0.f);
    if (R.ReachedFace)
        Conditions.Add(Fact(K::Txt(TEXT("Range")), K::Plain(FString::Printf(TEXT("%.0f m"), (R.ImpactPosition - Shot->Input.Origin).Length()))), Gap);
    Conditions.Add(Fact(K::Txt(TEXT("Flight time")), K::Plain(FString::Printf(TEXT("%.2f s"), R.FlightTime))), Tight);
    Conditions.Add(Fact(K::Txt(TEXT("Wind")), K::Plain(FString::Printf(TEXT("%.1f m/s, direction %.0f deg"), Shot->Wind.Settings.Speed,
        FMath::Fmod(Shot->Wind.Settings.HeadingDegrees + 360.0, 360.0)))), Tight);
    Conditions.Add(Fact(K::Txt(TEXT("Visibility")), K::Plain(FString::Printf(TEXT("%.0f m"), Shot->Weather.Visibility))), Tight);
    Conditions.Add(Fact(K::Txt(TEXT("Time of day")), K::Clock(Shot->Hour)), Tight);
    const dl::TargetFace& Face = Shot->Face;
    Conditions.Add(Fact(K::Txt(TEXT("Target")), K::Plain(FString::Printf(TEXT("%s, %s %.2f m"),
        Face.Shape == dl::TargetShape::Circle ? TEXT("round") : TEXT("square"),
        Face.Shape == dl::TargetShape::Circle ? TEXT("radius") : TEXT("half-width"), Face.HalfSize))), Tight);
    Conditions.Add(Fact(K::Txt(TEXT("Target movement")), Face.Motion.Kind == dl::MotionKind::Stationary ? K::Txt(TEXT("None"))
        : K::Plain(FString::Printf(TEXT("%s, %.1f m either side at %.1f m/s"), *K::MotionName(Face.Motion.Kind).ToString(), Face.Motion.Amplitude, Face.Motion.Speed))), Tight);

    // Every bar uses one scale so causes compare honestly.
    float Range = 0.5f;
    for (const dl::Contribution& C : Shot->Review.Causes)
        Range = FMath::Max(Range, static_cast<float>(FMath::Max(FMath::Abs(C.Shift.Right), FMath::Abs(C.Shift.Up))));
    K::FColumn Causes;
    Causes.Add(K::Heading(K::Txt(TEXT("What moved the bullet"))), 0.f);
    bool bAny = false;
    for (const dl::Contribution& C : Shot->Review.Causes)
    {
        if (C.Shift.Distance() < 0.05) continue;
        bAny = true;
        Causes.Add(K::Label(CauseName(C.What), Body, Ink, true), Gap);
        Causes.Add(SignedBar(K::Txt(TEXT("Sideways")), static_cast<float>(C.Shift.Right), Range), Tight);
        Causes.Add(SignedBar(K::Txt(TEXT("Height")), static_cast<float>(C.Shift.Up), Range), Tight);
    }
    if (!bAny) Causes.Add(K::Label(K::Txt(TEXT("No single cause moved the bullet by more than a few centimetres.")), Body, Muted, false, true), Gap);
    Causes.Add(K::Label(K::Plain(FString::Printf(TEXT("Right and up are positive. A full bar is %.1f m. Each cause is the shift with only that influence removed, so they need not add up exactly."), Range)),
        Caption, Muted, false, true), Gap);

    K::FColumn Story;
    Story.Add(K::Label(K::Narrow(Shot->Review.Headline.c_str()), Lead, Ink, true, true), 0.f);
    Story.Add(K::Label(K::Narrow(Shot->Review.Explanation.c_str()), Body, Ink, false, true), Gap);
    Story.Add(K::Live([Reader]()
    {
        const ADeadlineFlow* F = Reader.Flow();
        if (!F || !F->IsFinished()) return FText::GetEmpty();
        FString Line = FString::Printf(TEXT("Run complete. Mean score %d."), F->MeanScore());
        if (F->Station.PassMean > 0)
            Line += FString::Printf(TEXT(" Pass mark %d: %s."), F->Station.PassMean, F->MeanScore() >= F->Station.PassMean ? TEXT("passed") : TEXT("not yet passed"));
        return K::Plain(Line);
    }, Body, Ink, true, true), Gap);

    const TSharedRef<SWidget> Columns = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
            [SNew(SBox).WidthOverride(340.f)[K::Card(K::FColumn().Add(Score.Done(), 0.f).Add(Diagram.Done(), Section).Done())]]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(Padding, 0.f, 0.f, 0.f)
            [K::FColumn().Add(K::Card(Story.Done()), 0.f).Add(K::Card(Causes.Done())).Add(K::Card(Conditions.Done())).Done()];

    return K::Page(K::Txt(TEXT("Results")), FText::GetEmpty(), K::Scroll(Columns), Footer.Done());
}

TSharedRef<SWidget> UDeadlineUI::BuildReplay()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const K::FCtx Reader{Ctx.Ui, nullptr};
    const FDeadlineShot* Shot = LastShotOf(Reader);
    const float Length = Shot ? FMath::Max(0.1f, static_cast<float>(Shot->Result.FlightTime)) : 1.f;

    const auto ShotFn = [Reader]() { return LastShotOf(Reader); };
    const auto CursorFn = [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F ? F->ReplaySeconds : 0.0; };

    K::FColumn Graphs;
    Graphs.Add(K::Heading(K::Txt(TEXT("Side view"))), 0.f);
    Graphs.Add(SNew(SBox).HeightOverride(190.f)[SNew(SDeadlinePath).Shot(ShotFn).Cursor(CursorFn)], Gap);
    Graphs.Add(K::Label(K::Txt(TEXT("Height against distance. The vertical axis is stretched so a few metres of drop stay visible.")), Caption, Muted, false, true), Tight);
    Graphs.Add(K::Heading(K::Txt(TEXT("Top view"))), Section);
    Graphs.Add(SNew(SBox).HeightOverride(190.f)[SNew(SDeadlinePath).bTop(true).Shot(ShotFn).Cursor(CursorFn)], Gap);
    Graphs.Add(K::Label(K::Txt(TEXT("Distance across, with the shooter's right toward the bottom. Sideways drift is stretched.")), Caption, Muted, false, true), Tight);
    K::FRow Legend;
    Legend.Add(SNew(SDeadlineMark), 0.f).Add(K::Label(K::Txt(TEXT("Where it arrived")), Caption + 1, Muted), Tight)
        .Add(SNew(SDeadlineMark).bPredicted(true), Gap).Add(K::Label(K::Txt(TEXT("Your marker")), Caption + 1, Muted), Tight);
    Graphs.Add(Legend.Done(), Gap);

    const auto Rate = [Reader, &Ctx](const TCHAR* Text, double Value)
    {
        K::FButtonSpec Spec;
        Spec.Text = K::Txt(Text);
        Spec.bCentre = true;
        Spec.MinWidth = 72.f;
        Spec.Selected = [Reader, Value]() { const ADeadlineFlow* F = Reader.Flow(); return F && FMath::IsNearlyEqual(F->ReplayRate, Value, 1e-6); };
        Spec.OnClick = [Reader, Value]() { if (ADeadlineFlow* F = Reader.Flow()) F->SetReplayRate(Value); };
        return K::Button(Ctx, Spec);
    };
    K::FRow Rates;
    Rates.Add(Rate(TEXT("Hold"), 0.0), 0.f).Add(Rate(TEXT("0.1x"), 0.1), Tight).Add(Rate(TEXT("0.25x"), 0.25), Tight).Add(Rate(TEXT("1x"), 1.0), Tight);

    K::FButtonSpec Restart;
    Restart.Text = K::Txt(TEXT("Restart"));
    Restart.bCentre = true;
    Restart.MinWidth = 110.f;
    Restart.OnClick = [Reader]() { if (ADeadlineFlow* F = Reader.Flow()) F->Scrub(0.0); };
    K::FButtonSpec Done;
    Done.Text = K::Txt(TEXT("Back to results"));
    Done.bPrimary = true;
    Done.bCentre = true;
    Done.MinWidth = 180.f;
    Done.OnClick = [Reader]() { if (ADeadlineFlow* F = Reader.Flow()) F->EndReplay(); };

    const TSharedRef<SWidget> Scrub = K::Slider(Ctx,
        [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F ? static_cast<float>(F->ReplaySeconds) : 0.f; },
        [Reader](float V) { if (ADeadlineFlow* F = Reader.Flow()) F->Scrub(V); },
        0.f, Length, 0.02f,
        [Reader, Length]()
        {
            const ADeadlineFlow* F = Reader.Flow();
            return K::Plain(FString::Printf(TEXT("%.2f / %.2f s"), F ? F->ReplaySeconds : 0.0, Length));
        });

    K::FRow Controls;
    Controls.Fill(Scrub, 0.f, 2.f).Add(Rates.Done(), Section).Add(K::Button(Ctx, Restart), Gap).Add(K::Button(Ctx, Done), Gap);

    return SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(Padding)
            [SNew(SBox).WidthOverride(520.f)[K::Panel(Graphs.Done(), FMargin(Padding))]]
        + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(Padding)
            [K::Panel(K::FColumn().Add(K::Label(K::Txt(TEXT("Replay")), Lead, Ink), 0.f).Add(Controls.Done(), Gap).Done(), FMargin(Padding, Gap + 4.f))];
}
