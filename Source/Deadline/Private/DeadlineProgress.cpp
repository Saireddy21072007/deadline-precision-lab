#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineGraph.h"
#include "DeadlineFlow.h"
#include "DeadlineSave.h"
#include "Widgets/Layout/SBox.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
FText StationTitle(const FName& Id)
{
    for (const FDeadlineStation& S : ADeadlineFlow::Stations())
        if (S.Id == Id) return S.Title;
    return K::Plain(Id.ToString());
}

// A label on the left, a value on the right.
TSharedRef<SWidget> Pair(const FText& Name, const FText& Value, bool bBold = false)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f)[K::Label(Name, Body, Muted, false, true)]
        + SHorizontalBox::Slot().AutoWidth().Padding(Gap, 0.f, 0.f, 0.f)[K::Label(Value, Body, Ink, bBold)];
}
}

TSharedRef<SWidget> UDeadlineUI::BuildProgression()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    const ADeadlineFlow* F = Flow();
    const UDeadlineSave* Save = F ? F->Profile.Get() : nullptr;

    K::FColumn Left;
    K::FColumn Right;

    if (!Save)
    {
        Left.Add(K::Label(K::Txt(TEXT("No profile is loaded yet.")), Body, Muted), 0.f);
    }
    else
    {
        const dl::Progress& P = Save->Progress;
        const int32 Level = FMath::Max(1, P.Level());
        const int32 From = 100 * Level * (Level - 1);
        const int32 To = 100 * (Level + 1) * Level;
        const float Fraction = To > From ? FMath::Clamp(static_cast<float>(P.Xp - From) / static_cast<float>(To - From), 0.f, 1.f) : 0.f;

        K::FColumn Rank;
        Rank.Add(K::Heading(K::Txt(TEXT("Level"))), 0.f);
        Rank.Add(K::Label(K::Plain(FString::FromInt(Level)), Display, Ink));
        Rank.Add(SNew(SBox).HeightOverride(14.f)[SNew(SDeadlineBar).bSigned(false).Value(Fraction).Range(1.f)], Tight);
        Rank.Add(K::Label(K::Plain(FString::Printf(TEXT("%d XP, %d to level %d"), P.Xp, FMath::Max(0, To - P.Xp), Level + 1)), Body, Muted), Tight);
        Left.Add(K::Card(Rank.Done()), 0.f);

        K::FColumn Means;
        Means.Add(K::Heading(K::Txt(TEXT("Averages"))), 0.f);
        Means.Add(Pair(K::Txt(TEXT("Shots fired")), K::Plain(FString::FromInt(P.Shots))));
        Means.Add(Pair(K::Txt(TEXT("Hits")), K::Plain(FString::Printf(TEXT("%d of %d"), P.Hits, P.Shots))));
        Means.Add(Pair(K::Txt(TEXT("Mean accuracy")), K::Plain(FString::Printf(TEXT("%.0f"), P.MeanAccuracy()))));
        Means.Add(Pair(K::Txt(TEXT("Mean prediction")), P.Predictions > 0 ? K::Plain(FString::Printf(TEXT("%.0f"), P.MeanPrediction())) : K::Txt(TEXT("None yet"))));
        Left.Add(K::Card(Means.Done()));

        K::FColumn Best;
        Best.Add(K::Heading(K::Txt(TEXT("Personal bests"))), 0.f);
        if (P.PersonalBest.empty()) Best.Add(K::Label(K::Txt(TEXT("Finish a challenge to set one.")), Body, Muted));
        for (const auto& Entry : P.PersonalBest)
            Best.Add(Pair(StationTitle(FName(*K::Utf(Entry.first.c_str()))), K::Plain(FString::FromInt(Entry.second)), true), Tight);
        Left.Add(K::Card(Best.Done()));

        K::FColumn Modules;
        Modules.Add(K::Heading(K::Txt(TEXT("Physics modules"))), 0.f);
        for (const dl::Lesson& L : dl::Lessons())
        {
            const bool bDone = P.Modules.count(L.Id) > 0;
            Modules.Add(Pair(K::Narrow(L.Title), K::Txt(bDone ? TEXT("Complete") : TEXT("Not yet"))), Tight);
        }
        Right.Add(K::Card(Modules.Done()), 0.f);

        K::FColumn Awards;
        Awards.Add(K::Heading(K::Txt(TEXT("Achievements"))), 0.f);
        for (const dl::AchievementInfo& A : dl::Achievements())
        {
            const bool bEarned = P.Earned.count(A.Id) > 0;
            const TSharedRef<SWidget> Row = SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, Gap, 0.f)
                    [SNew(SBox).WidthOverride(MarkSize + 6.f)[bEarned ? StaticCastSharedRef<SWidget>(SNew(SDeadlineMark)) : K::Space(1.f, 1.f)]]
                + SHorizontalBox::Slot().FillWidth(1.f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[K::Label(K::Narrow(A.Title), Body, bEarned ? Ink : Muted, bEarned)]
                    + SVerticalBox::Slot().AutoHeight()[K::Label(K::Narrow(A.Description), Caption, Muted, false, true)]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[K::Label(K::Txt(bEarned ? TEXT("Earned") : TEXT("Locked")), Caption + 1, Muted)];
            Awards.Add(Row, Tight + 2.f);
        }
        Right.Add(K::Card(Awards.Done()));

        K::FColumn Recent;
        Recent.Add(K::Heading(K::Txt(TEXT("Recent attempts"))), 0.f);
        if (Save->History.Num() == 0) Recent.Add(K::Label(K::Txt(TEXT("Nothing recorded yet.")), Body, Muted));
        for (int32 I = Save->History.Num() - 1, Shown = 0; I >= 0 && Shown < 10; --I, ++Shown)
        {
            const FDeadlineHistory& H = Save->History[I];
            Recent.Add(Pair(StationTitle(H.Station),
                K::Plain(FString::Printf(TEXT("%d, %s, %s"), H.Score, H.bPassed ? TEXT("passed") : TEXT("not passed"), *H.Utc.ToString(TEXT("%Y-%m-%d"))))), Tight);
        }
        Right.Add(K::Card(Recent.Done()));
    }

    const TSharedRef<SWidget> Columns = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top)[Left.Done()]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(Padding, 0.f, 0.f, 0.f)[Right.Done()];

    K::FRow Footer;
    K::FButtonSpec Back;
    Back.Text = K::Txt(TEXT("Back"));
    Back.bCentre = true;
    Back.MinWidth = 140.f;
    Back.OnClick = [Self]() { if (UDeadlineUI* U = Self.Get()) U->Back(); };
    Footer.Add(K::Button(Ctx, Back));

    return K::Page(K::Txt(TEXT("Progression")), K::Txt(TEXT("Your record from every attempt and lesson.")), K::Scroll(Columns), Footer.Done());
}
