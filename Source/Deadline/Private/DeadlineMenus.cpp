#include "DeadlineUI.h"
#include "DeadlineKit.h"
#include "DeadlineFlow.h"
#include "DeadlineSave.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace K = DeadlineKit;
using namespace DeadlineStyle;

namespace
{
bool IsChallenge(EDeadlineMode Mode)
{
    return Mode == EDeadlineMode::PrecisionChallenge || Mode == EDeadlineMode::EnvironmentalChallenge;
}

std::string KeyOf(const FName& Id)
{
    const FTCHARToUTF8 Conv(*Id.ToString());
    return std::string(Conv.Get(), static_cast<size_t>(Conv.Length()));
}
}

TSharedRef<SWidget> UDeadlineUI::BuildMainMenu()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);

    K::FColumn Menu;
    const auto Item = [&](const TCHAR* Text, TFunction<void()> Do, bool bPrimary)
    {
        K::FButtonSpec Spec;
        Spec.Text = K::Txt(Text);
        Spec.OnClick = MoveTemp(Do);
        Spec.MinWidth = MenuWidth;
        Spec.bPrimary = bPrimary;
        Menu.Add(K::Button(Ctx, Spec), Tight);
    };

    Item(TEXT("Continue"), [Self]() { if (UDeadlineUI* U = Self.Get()) U->ContinueGame(); }, true);
    Item(TEXT("New game"), [Self]()
    {
        UDeadlineUI* U = Self.Get();
        if (!U) return;
        const FDeadlineStation* Field = ADeadlineFlow::Stations().FindByPredicate(
            [](const FDeadlineStation& S) { return S.Mode == EDeadlineMode::TrainingAcademy; });
        if (Field)
        {
            const FDeadlineStation Copy = *Field;
            U->StartStation(Copy);
        }
        else
        {
            U->OpenLesson(0);
            U->Show(EDeadlineScreen::Academy);
        }
    }, false);
    Item(TEXT("Training academy"), [Self]()
    {
        if (UDeadlineUI* U = Self.Get()) { U->OpenLesson(U->LessonIndex); U->Show(EDeadlineScreen::Academy); }
    }, false);
    Item(TEXT("Free practice"), [Self]()
    {
        UDeadlineUI* U = Self.Get();
        if (!U) return;
        const FDeadlineStation* Found = ADeadlineFlow::Stations().FindByPredicate(
            [](const FDeadlineStation& S) { return S.Mode == EDeadlineMode::FreePractice; });
        if (Found) { U->Draft = *Found; U->Show(EDeadlineScreen::PracticeSetup); }
        else U->Show(EDeadlineScreen::EnvironmentSelect);
    }, false);
    Item(TEXT("Challenges"), [Self]() { if (UDeadlineUI* U = Self.Get()) U->Show(EDeadlineScreen::EnvironmentSelect); }, false);
    Item(TEXT("Progression"), [Self]() { if (UDeadlineUI* U = Self.Get()) U->Show(EDeadlineScreen::Progression); }, false);
    Item(TEXT("Settings"), [Self]() { if (UDeadlineUI* U = Self.Get()) U->Show(EDeadlineScreen::Settings); }, false);
    Item(TEXT("Exit"), [Self]()
    {
        if (UDeadlineUI* U = Self.Get()) UKismetSystemLibrary::QuitGame(U, U->GetOwningPlayer(), EQuitPreference::Quit, false);
    }, false);

    const K::FCtx Reader{Ctx.Ui, nullptr};
    K::FColumn Content;
    Content.Add(K::Label(K::Txt(TEXT("DEADLINE")), Display, Ink), 0.f)
        .Add(K::Label(K::Txt(TEXT("Precision lab")), Lead, Muted), Tight)
        .Add(K::Live([Reader]()
        {
            const ADeadlineFlow* F = Reader.Flow();
            if (!F || !F->Profile) return FText::GetEmpty();
            return K::Plain(FString::Printf(TEXT("Level %d, %d XP"), F->Profile->Progress.Level(), F->Profile->Progress.Xp));
        }, Body, Muted), Gap)
        .Add(K::Space(1.f, Section), 0.f)
        .Add(Menu.Done(), 0.f)
        .Add(K::Hide(K::Label(K::Txt(TEXT("Progress cannot be saved. The existing save is unreadable or from a newer version, so it has been left untouched.")),
            Caption + 1, Warning, false, true), [Reader]()
        {
            const ADeadlineFlow* F = Reader.Flow();
            return F && F->Profile && F->Profile->bSaveFailed;
        }), Section);

    return SNew(SHorizontalBox)
        .Visibility(EVisibility::SelfHitTestInvisible)
        + SHorizontalBox::Slot().AutoWidth()[K::Sidebar(Content.Done(), MenuWidth + Section * 2.f)];
}

TSharedRef<SWidget> UDeadlineUI::BuildStations()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    const TArray<FDeadlineStation>& All = ADeadlineFlow::Stations();
    const UDeadlineSave* Save = Flow() ? Flow()->Profile.Get() : nullptr;

    K::FColumn List;
    List.Add(K::Heading(K::Txt(TEXT("Mountain valley - available"))), 0.f);

    const EDeadlineMode Order[] = {EDeadlineMode::TrainingAcademy, EDeadlineMode::FreePractice, EDeadlineMode::MovingTargetLab,
        EDeadlineMode::PrecisionChallenge, EDeadlineMode::EnvironmentalChallenge};
    for (const EDeadlineMode Mode : Order)
    {
        bool bAny = false;
        for (int32 I = 0; I < All.Num(); ++I)
        {
            const FDeadlineStation& S = All[I];
            if (S.Mode != Mode) continue;
            if (!bAny)
            {
                List.Add(K::Label(K::ModeName(Mode), Body, Muted, true), Section);
                bAny = true;
            }
            FString Best;
            if (IsChallenge(Mode))
            {
                const auto It = Save ? Save->Progress.PersonalBest.find(KeyOf(S.Id)) : std::map<std::string, int>::const_iterator();
                Best = Save && It != Save->Progress.PersonalBest.end() ? FString::Printf(TEXT("Best %d"), It->second) : FString(TEXT("No score yet"));
            }
            const TSharedRef<SWidget> Content = SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[K::Label(S.Title, Body, Ink, true)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)[K::Label(K::Plain(K::Describe(S)), Caption, Muted)]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Gap, 0.f, 0.f, 0.f)
                [K::Label(K::Plain(Best), Body, Muted)];

            K::FButtonSpec Spec;
            Spec.OnClick = [Self, I]()
            {
                UDeadlineUI* U = Self.Get();
                if (!U || !ADeadlineFlow::Stations().IsValidIndex(I)) return;
                const FDeadlineStation Chosen = ADeadlineFlow::Stations()[I];
                if (Chosen.Mode == EDeadlineMode::FreePractice || Chosen.Mode == EDeadlineMode::MovingTargetLab)
                {
                    U->Draft = Chosen;
                    U->Show(EDeadlineScreen::PracticeSetup);
                }
                else U->StartStation(Chosen);
            };
            List.Add(K::ButtonWith(Ctx, Spec, Content), Tight);
        }
    }

    List.Add(K::Heading(K::Txt(TEXT("Other environments"))), Section);
    const TCHAR* Planned[] = {TEXT("Forest"), TEXT("Desert"), TEXT("Training ground")};
    for (const TCHAR* Name : Planned)
    {
        const TSharedRef<SWidget> Row = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[K::Label(K::Txt(Name), Body, Muted)]
            + SHorizontalBox::Slot().AutoWidth()[K::Label(K::Txt(TEXT("Planned, not yet available")), Caption + 1, Muted)];
        List.Add(K::Card(Row, FMargin(16.f, 12.f)), Tight);
    }

    K::FRow Footer;
    K::FButtonSpec Back;
    Back.Text = K::Txt(TEXT("Back"));
    Back.MinWidth = 140.f;
    Back.OnClick = [Self]() { if (UDeadlineUI* U = Self.Get()) U->Back(); };
    Footer.Add(K::Button(Ctx, Back));

    return K::Page(K::Txt(TEXT("Choose a station")), K::Txt(TEXT("Best scores are shown for challenges. Practice stations let you change the target and the conditions.")),
        K::Scroll(List.Done()), Footer.Done());
}

TSharedRef<SWidget> UDeadlineUI::BuildPause()
{
    const K::FCtx Ctx{TWeakObjectPtr<UDeadlineUI>(this), &FirstFocus};
    const TWeakObjectPtr<UDeadlineUI> Self(this);
    const K::FCtx Reader{Ctx.Ui, nullptr};

    K::FColumn Col;
    Col.Add(K::Label(K::Txt(TEXT("Paused")), Heading, Ink), 0.f);

    const auto Item = [&](const TCHAR* Text, TFunction<void()> Do, bool bPrimary, TFunction<bool()> Enabled)
    {
        K::FButtonSpec Spec;
        Spec.Text = K::Txt(Text);
        Spec.OnClick = MoveTemp(Do);
        Spec.bPrimary = bPrimary;
        Spec.Enabled = MoveTemp(Enabled);
        Col.Add(K::Button(Ctx, Spec), bPrimary ? Section : Tight);
    };
    Item(TEXT("Resume"), [Self]() { if (UDeadlineUI* U = Self.Get()) U->Back(); }, true, nullptr);
    Item(TEXT("Restart this station"), [Self]()
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = U ? U->Flow() : nullptr;
        if (!F) return;
        const FDeadlineStation Copy = F->Station;
        F->SetPaused(false);
        U->StartStation(Copy);
        U->Show(EDeadlineScreen::Hud);
    }, false, [Reader]() { const ADeadlineFlow* F = Reader.Flow(); return F && F->Phase != EDeadlinePhase::Menu && F->Phase != EDeadlinePhase::Lesson; });
    Item(TEXT("Settings"), [Self]() { if (UDeadlineUI* U = Self.Get()) U->Show(EDeadlineScreen::Settings); }, false, nullptr);
    Item(TEXT("Quit to main menu"), [Self]()
    {
        UDeadlineUI* U = Self.Get();
        ADeadlineFlow* F = U ? U->Flow() : nullptr;
        if (!F) return;
        F->SetPaused(false);
        F->ReturnToMenu();
        U->Show(EDeadlineScreen::MainMenu);
    }, false, nullptr);
    return K::Dialog(Col.Done(), 400.f);
}
