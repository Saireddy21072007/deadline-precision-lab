#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineGraph.h"
#include "DeadlineFlow.h"
#include "DeadlineSave.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBox.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
const dl::Lesson* LessonAt(int32 Index)
{
    const std::vector<dl::Lesson>& All = dl::Lessons();
    return Index >= 0 && Index < static_cast<int32>(All.size()) ? &All[Index] : nullptr;
}

int32 DecimalsFor(double Span) { return Span < 1.0 ? 3 : Span < 10.0 ? 2 : Span < 100.0 ? 1 : 0; }

FText WithUnit(double Value, double Span, const char* Unit)
{
    return K::Plain(FString::Printf(TEXT("%.*f %s"), DecimalsFor(Span), FMath::IsFinite(Value) ? Value : 0.0, *K::Utf(Unit)));
}

// A row whose name changes with the selected lesson.
TSharedRef<SWidget> NamedRow(TFunction<FText()> Name, TSharedRef<SWidget> Control)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(LabelWidth)[K::Live(MoveTemp(Name), Body, Muted, false, true)]]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Control];
}
}

void UDeadlineUI::OpenLesson(int32 Index)
{
    const dl::Lesson* L = LessonAt(Index);
    if (!L) { Index = 0; L = LessonAt(0); }
    if (!L) return;
    LessonIndex = Index;
    const dl::Experiment& X = L->Lab;
    Variable = X.Start;

    double Lo = 0, Hi = 0;
    for (int32 I = 0; I <= 20; ++I)
    {
        const double V = X.Evaluate(dl::Lerp(X.Min, X.Max, I / 20.0));
        if (!std::isfinite(V)) continue;
        Lo = FMath::Min(Lo, V);
        Hi = FMath::Max(Hi, V);
    }
    Hi += (Hi - Lo) * 0.15;
    if (Hi - Lo < 1e-6) Hi = Lo + 1.0;
    PredictionLo = Lo;
    PredictionHi = Hi;
    // Start away from the answer: opening on the right value would give it away.
    Prediction = Lo + (Hi - Lo) * 0.5;

    bEvaluated = false;
    bLessonPassed = false;
    if (LessonGraph.IsValid())
    {
        LessonGraph->Curve.Reset();
        LessonGraph->Actual.Reset();
        LessonGraph->Predicted.Reset();
    }
}

void UDeadlineUI::RunLesson()
{
    ADeadlineFlow* F = Flow();
    const dl::Lesson* L = LessonAt(LessonIndex);
    if (!F || !L) return;
    const dl::Experiment& X = L->Lab;
    if (!std::isfinite(Variable) || !std::isfinite(Prediction) || Variable < X.Min || Variable > X.Max) return;

    bLessonPassed = F->SubmitLesson(LessonIndex, Variable, Prediction);
    bEvaluated = true;
    if (!LessonGraph.IsValid()) return;

    LessonGraph->Curve.Reset();
    constexpr int32 Samples = 64;
    for (int32 I = 0; I <= Samples; ++I)
    {
        const dl::GraphPoint P = X.Curve(Variable, static_cast<double>(I) / Samples);
        LessonGraph->Curve.Add(FVector2f(static_cast<float>(P.X), static_cast<float>(P.Y)));
    }
    // The predicted quantity is either the curve's last x or its last y; pick the axis it matches.
    const double Result = X.Evaluate(Variable);
    const FVector2f End = LessonGraph->Curve.Last();
    const bool bOnX = FMath::Abs(End.X - Result) < FMath::Abs(End.Y - Result);
    LessonGraph->Actual = End;
    LessonGraph->Predicted = bOnX ? FVector2f(static_cast<float>(Prediction), End.Y) : FVector2f(End.X, static_cast<float>(Prediction));
    LessonGraph->Fit();
}

TSharedRef<SWidget> UDeadlineUI::BuildLesson()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    const K::FCtx Reader{Ctx.Ui, nullptr};
    if (!LessonGraph.IsValid()) LessonGraph = MakeShared<FDeadlineGraphData>();
    if (!LessonAt(LessonIndex)) OpenLesson(0);

    const TSharedRef<TWeakPtr<SWidget>> RunFocus = MakeShared<TWeakPtr<SWidget>>();
    const TSharedRef<TWeakPtr<SWidget>> ResultFocus = MakeShared<TWeakPtr<SWidget>>();
    const K::FCtx RunCtx{Ctx.Ui, &*RunFocus};
    const K::FCtx ResultCtx{Ctx.Ui, &*ResultFocus};

    // Selected lesson, read fresh because the list stays on screen while it changes.
    const auto Picked = [Self]() -> const dl::Lesson* { const UDeadlineUI* U = Self.Get(); return U ? LessonAt(U->LessonIndex) : nullptr; };

    K::FColumn List;
    const std::vector<dl::Lesson>& All = dl::Lessons();
    for (int32 I = 0; I < static_cast<int32>(All.size()); ++I)
    {
        const std::string Id = All[I].Id;
        const TSharedRef<SWidget> Row = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[K::Label(K::Narrow(All[I].Title), Body, Ink)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Gap, 0.f, 0.f, 0.f)
            [
                K::Live([Reader, Id]()
                {
                    const ADeadlineFlow* F = Reader.Flow();
                    return F && F->Profile && F->Profile->Progress.Modules.count(Id) > 0 ? K::Txt(TEXT("Complete")) : FText::GetEmpty();
                }, Caption + 1, Actual)
            ];
        K::FButtonSpec Spec;
        Spec.Selected = [Self, I]() { const UDeadlineUI* U = Self.Get(); return U && U->LessonIndex == I; };
        Spec.OnClick = [Self, I]() { if (UDeadlineUI* U = Self.Get()) U->OpenLesson(I); };
        List.Add(K::ButtonWith(Ctx, Spec, Row), Tight);
    }

    // Before the run: ideas, task, the two sliders.
    K::FColumn Setup;
    for (int32 N = 0; N < 3; ++N)
        Setup.Add(K::Live([Picked, N]() { const dl::Lesson* L = Picked(); return L ? K::Plain(FString::Printf(TEXT("%d. %s"), N + 1, *K::Utf(L->Ideas[N]))) : FText::GetEmpty(); },
            Body, Ink, false, true), N == 0 ? 0.f : Tight);
    Setup.Add(K::Heading(K::Txt(TEXT("Task"))), Section);
    Setup.Add(K::Live([Picked]() { const dl::Lesson* L = Picked(); return L ? K::Narrow(L->Task) : FText::GetEmpty(); }, Body, Ink, false, true), Tight);

    const auto Norm = [](double V, double Lo, double Hi) { return Hi > Lo ? static_cast<float>(FMath::Clamp((V - Lo) / (Hi - Lo), 0.0, 1.0)) : 0.f; };
    Setup.Add(NamedRow([Picked]()
    {
        const dl::Lesson* L = Picked();
        return L ? K::Plain(FString::Printf(TEXT("Set the %s"), *K::Utf(L->Lab.Variable))) : FText::GetEmpty();
    }, K::Slider(Ctx,
        [Self, Norm]() { const UDeadlineUI* U = Self.Get(); const dl::Lesson* L = U ? LessonAt(U->LessonIndex) : nullptr; return L ? Norm(U->Variable, L->Lab.Min, L->Lab.Max) : 0.f; },
        [Self](float T)
        {
            UDeadlineUI* U = Self.Get();
            const dl::Lesson* L = U ? LessonAt(U->LessonIndex) : nullptr;
            if (L) U->Variable = dl::Lerp(L->Lab.Min, L->Lab.Max, T);
        },
        0.f, 1.f, 0.01f,
        [Self]()
        {
            const UDeadlineUI* U = Self.Get();
            const dl::Lesson* L = U ? LessonAt(U->LessonIndex) : nullptr;
            return L ? WithUnit(U->Variable, L->Lab.Max - L->Lab.Min, L->Lab.VariableUnit) : FText::GetEmpty();
        })), Section);
    Setup.Add(NamedRow([Picked]()
    {
        const dl::Lesson* L = Picked();
        return L ? K::Plain(FString::Printf(TEXT("Predict the %s"), *K::Utf(L->Lab.Outcome))) : FText::GetEmpty();
    }, K::Slider(Ctx,
        [Self, Norm]() { const UDeadlineUI* U = Self.Get(); return U ? Norm(U->Prediction, U->PredictionLo, U->PredictionHi) : 0.f; },
        [Self](float T) { if (UDeadlineUI* U = Self.Get()) U->Prediction = dl::Lerp(U->PredictionLo, U->PredictionHi, T); },
        0.f, 1.f, 0.01f,
        [Self]()
        {
            const UDeadlineUI* U = Self.Get();
            const dl::Lesson* L = U ? LessonAt(U->LessonIndex) : nullptr;
            return L ? WithUnit(U->Prediction, U->PredictionHi - U->PredictionLo, L->Lab.OutcomeUnit) : FText::GetEmpty();
        })));

    K::FButtonSpec Run;
    Run.Text = K::Txt(TEXT("Run it"));
    Run.bPrimary = true;
    Run.bCentre = true;
    Run.MinWidth = 180.f;
    Run.OnClick = [Self, ResultFocus]()
    {
        UDeadlineUI* U = Self.Get();
        if (!U) return;
        U->RunLesson();
        if (U->bEvaluated) { U->FirstFocus = *ResultFocus; U->bFocusPending = true; }
    };
    Setup.Add(K::Button(RunCtx, Run), Section);

    // After the run: graph, numbers, explanation, next steps.
    K::FColumn Result;
    Result.Add(K::Heading(K::Txt(TEXT("Result"))), 0.f);
    Result.Add(SNew(SBox).MinDesiredHeight(260.f)[SNew(SDeadlineCurve).Data(LessonGraph)], Gap);
    Result.Add(K::Live([Picked]()
    {
        const dl::Lesson* L = Picked();
        return L ? K::Plain(FString::Printf(TEXT("Across: %s. Up: %s."), *K::Utf(L->Lab.GraphX), *K::Utf(L->Lab.GraphY))) : FText::GetEmpty();
    }, Caption + 1, Muted, false, true), Tight);
    K::FRow Legend;
    Legend.Add(SNew(SDeadlineMark), 0.f).Add(K::Label(K::Txt(TEXT("What happened")), Caption + 1, Muted), Tight)
        .Add(SNew(SDeadlineMark).bPredicted(true), Section).Add(K::Label(K::Txt(TEXT("Your prediction")), Caption + 1, Muted), Tight);
    Result.Add(Legend.Done(), Tight);
    Result.Add(K::Live([Self]()
    {
        const UDeadlineUI* U = Self.Get();
        const dl::Lesson* L = U ? LessonAt(U->LessonIndex) : nullptr;
        if (!U || !L) return FText::GetEmpty();
        const dl::Experiment& X = L->Lab;
        const double Truth = X.Evaluate(U->Variable);
        const double Span = U->PredictionHi - U->PredictionLo;
        return K::Plain(FString::Printf(TEXT("You predicted %s. The result is %s. %s"),
            *WithUnit(U->Prediction, Span, X.OutcomeUnit).ToString(), *WithUnit(Truth, Span, X.OutcomeUnit).ToString(),
            U->bLessonPassed ? TEXT("That is close enough. Module complete.") : TEXT("That is outside the tolerance, so the module stays open.")));
    }, Body, Ink, true, true), Gap);
    Result.Add(K::Live([Picked]() { const dl::Lesson* L = Picked(); return L ? K::Narrow(L->Explanation) : FText::GetEmpty(); },
        Body, Ink, false, true), Gap);

    K::FButtonSpec Again;
    Again.Text = K::Txt(TEXT("Try again"));
    Again.bCentre = true;
    Again.MinWidth = 160.f;
    Again.OnClick = [Self, RunFocus]()
    {
        UDeadlineUI* U = Self.Get();
        if (!U) return;
        U->bEvaluated = false;
        U->FirstFocus = *RunFocus;
        U->bFocusPending = true;
    };
    K::FButtonSpec Next;
    Next.Text = K::Txt(TEXT("Next lesson"));
    Next.bCentre = true;
    Next.bPrimary = true;
    Next.MinWidth = 160.f;
    Next.Enabled = [Self]() { const UDeadlineUI* U = Self.Get(); return U && U->LessonIndex + 1 < static_cast<int32>(dl::Lessons().size()); };
    Next.OnClick = [Self, RunFocus]()
    {
        UDeadlineUI* U = Self.Get();
        if (!U) return;
        U->OpenLesson(U->LessonIndex + 1);
        U->FirstFocus = *RunFocus;
        U->bFocusPending = true;
    };
    K::FRow Steps;
    Steps.Add(K::Button(ResultCtx, Again)).Add(K::Button(ResultCtx, Next));
    Result.Add(Steps.Done(), Section);

    K::FColumn Detail;
    Detail.Add(K::Live([Picked]() { const dl::Lesson* L = Picked(); return L ? K::Narrow(L->Title) : FText::GetEmpty(); }, Heading, Ink), 0.f);
    Detail.Add(K::Hide(Setup.Done(), [Self]() { const UDeadlineUI* U = Self.Get(); return U && !U->bEvaluated; }), Gap);
    Detail.Add(K::Hide(Result.Done(), [Self]() { const UDeadlineUI* U = Self.Get(); return U && U->bEvaluated; }), Gap);

    const TSharedRef<SWidget> Body_ = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[SNew(SBox).WidthOverride(340.f)[List.Done()]]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(Padding, 0.f, 0.f, 0.f)[K::Card(Detail.Done(), FMargin(Padding))];

    K::FRow Footer;
    K::FButtonSpec Back;
    Back.Text = K::Txt(TEXT("Back"));
    Back.bCentre = true;
    Back.MinWidth = 140.f;
    Back.OnClick = [Self]() { if (UDeadlineUI* U = Self.Get()) U->Back(); };
    Footer.Add(K::Button(Ctx, Back));

    return K::Page(K::Txt(TEXT("Training academy")), K::Txt(TEXT("Learn the physics, predict the result, then see how it plays out.")),
        K::Scroll(Body_), Footer.Done());
}
