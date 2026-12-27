#include "DeadlineGraph.h"
#include "DeadlineStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"

using namespace DeadlineStyle;

namespace
{
using FPts = TArray<FVector2f>;

FLinearColor Tint(const FWidgetStyle& Style, const FLinearColor& C)
{
    FLinearColor Out = C;
    Out.A *= Style.GetColorAndOpacityTint().A;
    return Out;
}

const FSlateBrush* PlainBrush()
{
    static const FSlateColorBrush Brush(FLinearColor::White);
    return &Brush;
}

int32 DiscRadius(float R) { return FMath::Clamp(FMath::RoundToInt(R), 1, 16); }

// A rounded box whose corner radius equals half its size is a disc.
const FSlateBrush* DiscBrush(int32 R)
{
    static const TArray<FSlateBrush> Brushes = []()
    {
        TArray<FSlateBrush> All;
        for (int32 I = 0; I <= 16; ++I) All.Add(FSlateRoundedBoxBrush(FLinearColor::White, static_cast<float>(FMath::Max(1, I))));
        return All;
    }();
    return &Brushes[R];
}

void Line(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FPts& P, const FLinearColor& C, float Thick)
{
    // Slate stops the program on a line without length, so drop repeated and invalid points.
    FPts Clean;
    for (const FVector2f& Point : P)
    {
        if (Point.ContainsNaN()) continue;
        if (Clean.Num() == 0 || FVector2f::DistSquared(Clean.Last(), Point) > 1e-4f) Clean.Add(Point);
    }
    if (Clean.Num() < 2 || C.A <= 0.f) return;
    FSlateDrawElement::MakeLines(L, ++Layer, G.ToPaintGeometry(), MoveTemp(Clean), ESlateDrawEffect::None, C, true, Thick);
}

void Seg(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FVector2f& A, const FVector2f& B, const FLinearColor& C, float Thick)
{
    FPts P;
    P.Add(A);
    P.Add(B);
    Line(G, L, Layer, P, C, Thick);
}

void FillRect(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FVector2f& Pos, const FVector2f& Size, const FLinearColor& C)
{
    if (Size.X <= 0.f || Size.Y <= 0.f || C.A <= 0.f) return;
    FSlateDrawElement::MakeBox(L, ++Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), PlainBrush(), ESlateDrawEffect::None, C);
}

void Disc(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FVector2f& Centre, float Radius, const FLinearColor& C)
{
    if (C.A <= 0.f) return;
    const int32 R = DiscRadius(Radius);
    const FVector2f Size(R * 2.f, R * 2.f);
    FSlateDrawElement::MakeBox(L, ++Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Centre - FVector2f(R, R))), DiscBrush(R),
        ESlateDrawEffect::None, C);
}

void Diamond(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FVector2f& Centre, float Side, const FLinearColor& C)
{
    if (C.A <= 0.f) return;
    const FVector2f Size(Side, Side);
    FSlateDrawElement::MakeRotatedBox(L, ++Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Centre - Size * 0.5f)), PlainBrush(),
        ESlateDrawEffect::None, UE_PI * 0.25f, {}, FSlateDrawElement::RelativeToElement, C);
}

void Mark(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FWidgetStyle& Style, const FVector2f& Centre, bool bPredicted)
{
    if (bPredicted)
    {
        Diamond(G, L, Layer, Centre, 18.f, Tint(Style, Outline));
        Diamond(G, L, Layer, Centre, 13.f, Tint(Style, Predicted));
    }
    else
    {
        Disc(G, L, Layer, Centre, 9.f, Tint(Style, Outline));
        Disc(G, L, Layer, Centre, 7.f, Tint(Style, Actual));
    }
}

FPts Ellipse(const FVector2f& C, float R, int32 N = 48)
{
    FPts P;
    for (int32 I = 0; I <= N; ++I)
    {
        const float A = 2.f * UE_PI * I / N;
        P.Add(C + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R);
    }
    return P;
}

FPts Square(const FVector2f& C, float H)
{
    FPts P;
    P.Add(C + FVector2f(-H, -H));
    P.Add(C + FVector2f(H, -H));
    P.Add(C + FVector2f(H, H));
    P.Add(C + FVector2f(-H, H));
    P.Add(C + FVector2f(-H, -H));
    return P;
}

// Maps data space to a rectangle with y up.
struct FAxes
{
    FVector2f Lo, Hi, Origin, Size;
    FVector2f operator()(const FVector2f& P) const
    {
        const float X = (P.X - Lo.X) / FMath::Max(Hi.X - Lo.X, 1e-6f);
        const float Y = (P.Y - Lo.Y) / FMath::Max(Hi.Y - Lo.Y, 1e-6f);
        return FVector2f(Origin.X + X * Size.X, Origin.Y + (1.f - Y) * Size.Y);
    }
};

void Frame(const FGeometry& G, FSlateWindowElementList& L, int32& Layer, const FWidgetStyle& Style, const FAxes& A)
{
    for (int32 I = 1; I < 4; ++I)
    {
        const float T = I / 4.f;
        Seg(G, L, Layer, FVector2f(A.Origin.X, A.Origin.Y + A.Size.Y * T), FVector2f(A.Origin.X + A.Size.X, A.Origin.Y + A.Size.Y * T),
            Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.07f)), 1.f);
        Seg(G, L, Layer, FVector2f(A.Origin.X + A.Size.X * T, A.Origin.Y), FVector2f(A.Origin.X + A.Size.X * T, A.Origin.Y + A.Size.Y),
            Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.07f)), 1.f);
    }
    FPts Axis;
    Axis.Add(A.Origin);
    Axis.Add(A.Origin + FVector2f(0.f, A.Size.Y));
    Axis.Add(A.Origin + A.Size);
    Line(G, L, Layer, Axis, Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.35f)), 1.5f);
}
}

void FDeadlineGraphData::Fit()
{
    if (Curve.Num() == 0)
    {
        Lo = FVector2f::ZeroVector;
        Hi = FVector2f(1.f, 1.f);
        return;
    }
    FVector2f A = Curve[0], B = Curve[0];
    const auto Include = [&A, &B](const FVector2f& P)
    {
        A.X = FMath::Min(A.X, P.X); A.Y = FMath::Min(A.Y, P.Y);
        B.X = FMath::Max(B.X, P.X); B.Y = FMath::Max(B.Y, P.Y);
    };
    for (const FVector2f& P : Curve) Include(P);
    if (Actual) Include(*Actual);
    if (Predicted) Include(*Predicted);
    // Start at zero when the data is non-negative so the shape reads honestly.
    const bool bZeroX = A.X >= 0.f, bZeroY = A.Y >= 0.f;
    if (bZeroX) A.X = 0.f;
    if (bZeroY) A.Y = 0.f;
    if (B.X - A.X < 1e-4f) B.X = A.X + 1.f;
    if (B.Y - A.Y < 1e-4f) B.Y = A.Y + 1.f;
    const FVector2f Pad((B.X - A.X) * 0.06f, (B.Y - A.Y) * 0.08f);
    Lo = FVector2f(bZeroX ? 0.f : A.X - Pad.X, bZeroY ? 0.f : A.Y - Pad.Y);
    Hi = B + Pad;
}

FVector2D SDeadlineMark::ComputeDesiredSize(float) const { return FVector2D(MarkSize + 6.f, MarkSize + 6.f); }

int32 SDeadlineMark::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    const FVector2f Size = Geometry.GetLocalSize();
    Mark(Geometry, Out, Layer, Style, Size * 0.5f, bPredicted);
    return Layer;
}

int32 SDeadlineCurve::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    if (!Data.IsValid() || Data->Curve.Num() < 2) return Layer;
    const FVector2f Size = Geometry.GetLocalSize();
    const float M = 12.f;
    const FAxes Axes{Data->Lo, Data->Hi, FVector2f(M, M), FVector2f(Size.X - 2.f * M, Size.Y - 2.f * M)};
    Frame(Geometry, Out, Layer, Style, Axes);

    FPts Curve;
    for (const FVector2f& P : Data->Curve) Curve.Add(Axes(P));
    Line(Geometry, Out, Layer, Curve, Tint(Style, Actual), 2.f);

    if (Data->Actual && Data->Predicted)
        Seg(Geometry, Out, Layer, Axes(*Data->Predicted), Axes(*Data->Actual), Tint(Style, FLinearColor(Predicted.R, Predicted.G, Predicted.B, 0.7f)), 1.f);
    if (Data->Actual) Mark(Geometry, Out, Layer, Style, Axes(*Data->Actual), false);
    if (Data->Predicted) Mark(Geometry, Out, Layer, Style, Axes(*Data->Predicted), true);
    return Layer;
}

dl::Vec3 DeadlineGraph::PathAt(const FDeadlineShot& Shot, double Seconds)
{
    const auto& P = Shot.Result.Path;
    if (P.empty()) return {};
    if (Seconds <= P.front().Time) return P.front().Position;
    if (Seconds >= P.back().Time) return P.back().Position;
    for (size_t I = 0; I + 1 < P.size(); ++I)
    {
        if (P[I + 1].Time < Seconds) continue;
        const double Dt = P[I + 1].Time - P[I].Time;
        const double A = Dt > 1e-12 ? (Seconds - P[I].Time) / Dt : 1.0;
        return P[I].Position + (P[I + 1].Position - P[I].Position) * A;
    }
    return P.back().Position;
}

int32 SDeadlinePath::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    const FDeadlineShot* Sh = Shot ? Shot() : nullptr;
    if (!Sh || Sh->Result.Path.size() < 2) return Layer;
    const dl::ShotResult& R = Sh->Result;
    const double Cur = Cursor ? Cursor() : -1.0;
    const auto UV = [this](const dl::Vec3& P) { return FVector2f(static_cast<float>(P.X), static_cast<float>(bTop ? P.Y : P.Z)); };

    const dl::TargetFace& F = Sh->Face;
    const dl::Vec3 Centre = F.CenterAt(Sh->Input.WorldTime + (R.ReachedFace ? R.FlightTime : 0.0));
    const double Reach = F.HalfSize * (bTop ? std::fabs(F.Right.Y) + std::fabs(F.Up.Y) : std::fabs(F.Right.Z) + std::fabs(F.Up.Z));
    const FVector2f FaceMid = UV(Centre);
    const FVector2f FaceA(FaceMid.X, FaceMid.Y - static_cast<float>(Reach));
    const FVector2f FaceB(FaceMid.X, FaceMid.Y + static_cast<float>(Reach));

    bool bPredicted = false;
    FVector2f PredictedAt = FVector2f::ZeroVector;
    if (R.ReachedFace && Sh->Marker)
    {
        const dl::Vec3 P = Centre + F.Right * Sh->Marker->Right + F.Up * Sh->Marker->Up;
        PredictedAt = UV(P);
        bPredicted = true;
    }
    const bool bFinished = Cur < 0.0 || Cur >= R.FlightTime - 1e-6;
    const bool bActual = R.ReachedFace && bFinished;

    FVector2f A(FLT_MAX, FLT_MAX), B(-FLT_MAX, -FLT_MAX);
    const auto Include = [&A, &B](const FVector2f& P)
    {
        A.X = FMath::Min(A.X, P.X); A.Y = FMath::Min(A.Y, P.Y);
        B.X = FMath::Max(B.X, P.X); B.Y = FMath::Max(B.Y, P.Y);
    };
    for (const dl::TrajectoryPoint& P : R.Path) Include(UV(P.Position));
    Include(FaceA);
    Include(FaceB);
    if (bPredicted) Include(PredictedAt);
    if (B.X - A.X < 10.f) B.X = A.X + 10.f;
    if (B.Y - A.Y < 1.f) { const float Mid = (A.Y + B.Y) * 0.5f; A.Y = Mid - 0.5f; B.Y = Mid + 0.5f; }
    const FVector2f Pad((B.X - A.X) * 0.04f, (B.Y - A.Y) * 0.12f);
    A -= Pad;
    B += Pad;

    const FVector2f Size = Geometry.GetLocalSize();
    const float M = 12.f;
    const FAxes Axes{A, B, FVector2f(M, M), FVector2f(Size.X - 2.f * M, Size.Y - 2.f * M)};
    Frame(Geometry, Out, Layer, Style, Axes);

    Seg(Geometry, Out, Layer, Axes(FaceA), Axes(FaceB), Tint(Style, Ink), 3.f);

    FPts Trace;
    const double Limit = bFinished ? R.FlightTime + 1.0 : Cur;
    for (const dl::TrajectoryPoint& P : R.Path)
    {
        if (P.Time > Limit) break;
        Trace.Add(Axes(UV(P.Position)));
    }
    if (!bFinished) Trace.Add(Axes(UV(DeadlineGraph::PathAt(*Sh, Cur))));
    Line(Geometry, Out, Layer, Trace, Tint(Style, Actual), 2.f);
    Disc(Geometry, Out, Layer, Axes(UV(R.Path.front().Position)), 3.f, Tint(Style, Ink));
    if (Cur >= 0.0 && !bFinished) Disc(Geometry, Out, Layer, Axes(UV(DeadlineGraph::PathAt(*Sh, Cur))), 5.f, Tint(Style, Actual));

    if (bPredicted) Mark(Geometry, Out, Layer, Style, Axes(PredictedAt), true);
    if (bActual) Mark(Geometry, Out, Layer, Style, Axes(UV(R.ImpactPosition)), false);
    return Layer;
}

int32 SDeadlineFace::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    const FDeadlineShot* Sh = Shot ? Shot() : nullptr;
    if (!Sh) return Layer;
    const dl::TargetFace& F = Sh->Face;
    const double H = FMath::Max(F.HalfSize, 1e-6);
    const bool bSquare = F.Shape == dl::TargetShape::Square;
    const bool bImpact = Sh->Result.ReachedFace;
    const FVector2f Impact(static_cast<float>(Sh->Result.Impact.Right / H), static_cast<float>(Sh->Result.Impact.Up / H));
    const bool bPredicted = bImpact && Sh->Marker.IsSet();
    const FVector2f Guess = bPredicted ? FVector2f(static_cast<float>(Sh->Marker->Right / H), static_cast<float>(Sh->Marker->Up / H)) : FVector2f::ZeroVector;

    float Extent = 1.25f;
    if (bImpact) Extent = FMath::Max(Extent, 1.2f * FMath::Max(FMath::Abs(Impact.X), FMath::Abs(Impact.Y)));
    if (bPredicted) Extent = FMath::Max(Extent, 1.2f * FMath::Max(FMath::Abs(Guess.X), FMath::Abs(Guess.Y)));
    Extent = FMath::Min(Extent, 8.f);

    const FVector2f Size = Geometry.GetLocalSize();
    const FVector2f C = Size * 0.5f;
    const float Unit = (FMath::Min(Size.X, Size.Y) * 0.5f - 12.f) / Extent;
    for (int32 K = 1; K <= 5; ++K)
    {
        const float R = K / 5.f * Unit;
        const bool bEdge = K == 5;
        const FLinearColor Col = Tint(Style, FLinearColor(1.f, 1.f, 1.f, bEdge ? 0.65f : 0.28f));
        Line(Geometry, Out, Layer, bSquare ? Square(C, R) : Ellipse(C, R), Col, bEdge ? 2.f : 1.f);
    }
    const FLinearColor Cross = Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.3f));
    Seg(Geometry, Out, Layer, C - FVector2f(5.f, 0.f), C + FVector2f(5.f, 0.f), Cross, 1.f);
    Seg(Geometry, Out, Layer, C - FVector2f(0.f, 5.f), C + FVector2f(0.f, 5.f), Cross, 1.f);

    const auto ToScreen = [&](const FVector2f& P) { return FVector2f(C.X + P.X * Unit, C.Y - P.Y * Unit); };
    if (bImpact && bPredicted)
        Seg(Geometry, Out, Layer, ToScreen(Guess), ToScreen(Impact), Tint(Style, FLinearColor(Predicted.R, Predicted.G, Predicted.B, 0.7f)), 1.f);
    if (bPredicted) Mark(Geometry, Out, Layer, Style, ToScreen(Guess), true);
    if (bImpact) Mark(Geometry, Out, Layer, Style, ToScreen(Impact), false);
    return Layer;
}

int32 SDeadlineBar::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    const FVector2f Size = Geometry.GetLocalSize();
    const float Mid = Size.Y * 0.5f;
    const float Limit = FMath::Max(Range.Get(), 1e-6f);
    const float V = Value.Get();
    const float Frac = FMath::IsFinite(V) ? FMath::Clamp(V / Limit, bSigned ? -1.f : 0.f, 1.f) : 0.f;
    FillRect(Geometry, Out, Layer, FVector2f(0.f, Mid - 2.f), FVector2f(Size.X, 4.f), Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.10f)));
    if (bSigned)
    {
        const float Half = Size.X * 0.5f;
        const float Width = FMath::Abs(Frac) * (Half - 2.f);
        FillRect(Geometry, Out, Layer, FVector2f(Frac >= 0.f ? Half : Half - Width, Mid - 5.f), FVector2f(Width, 10.f), Tint(Style, Ink));
        FillRect(Geometry, Out, Layer, FVector2f(Half - 1.f, 0.f), FVector2f(2.f, Size.Y), Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.55f)));
    }
    else
    {
        FillRect(Geometry, Out, Layer, FVector2f(0.f, Mid - 5.f), FVector2f(Frac * Size.X, 10.f), Tint(Style, Actual));
    }
    return Layer;
}

int32 SDeadlineWind::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    const FVector2f Size = Geometry.GetLocalSize();
    const FVector2f C = Size * 0.5f;
    const float R = FMath::Min(Size.X, Size.Y) * 0.46f;
    Line(Geometry, Out, Layer, Ellipse(C, R, 40), Tint(Style, FLinearColor(1.f, 1.f, 1.f, 0.4f)), 1.5f);
    // The tick marks straight ahead, so the arrow reads relative to where the shooter faces.
    Seg(Geometry, Out, Layer, C + FVector2f(0.f, -R), C + FVector2f(0.f, -R + 6.f), Tint(Style, Muted), 2.f);
    if (Calm.Get())
    {
        Disc(Geometry, Out, Layer, C, 3.f, Tint(Style, Ink));
        return Layer;
    }
    const float A = FMath::DegreesToRadians(Angle.Get());
    const FVector2f Dir(FMath::Sin(A), -FMath::Cos(A));
    const FVector2f Side(FMath::Cos(A), FMath::Sin(A));
    const FVector2f Tail = C - Dir * (R * 0.55f);
    const FVector2f Tip = C + Dir * (R * 0.72f);
    const float Head = R * 0.38f;
    const FLinearColor Col = Tint(Style, Ink);
    Seg(Geometry, Out, Layer, Tail, Tip, Col, 3.f);
    Seg(Geometry, Out, Layer, Tip, Tip - Dir * Head + Side * (Head * 0.6f), Col, 3.f);
    Seg(Geometry, Out, Layer, Tip, Tip - Dir * Head - Side * (Head * 0.6f), Col, 3.f);
    Disc(Geometry, Out, Layer, Tail, 3.f, Col);
    return Layer;
}

void SDeadlineScope::Construct(const FArguments& InArgs)
{
    if (InArgs._Mask) MaskBrush = FSlateImageBrush(InArgs._Mask, FVector2f(512.f, 512.f));
    Lens = InArgs._Lens;
    Sway = InArgs._Sway;
    Reticle = InArgs._Reticle;
}

int32 SDeadlineScope::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
    int32 Layer, const FWidgetStyle& Style, bool) const
{
    const float Lift = FMath::Clamp(Lens.Get(), 0.f, 1.f);
    if (Lift <= 0.002f || !MaskBrush.GetResourceObject()) return Layer;
    const float Ease = FMath::SmoothStep(0.f, 1.f, Lift);
    const FVector2f Size = Geometry.GetLocalSize();
    const FVector2f Mid = Size * 0.5f;
    const float View = FMath::Min(Size.X, Size.Y) * 0.47f;
    // The exit pupil starts wide and closes as the scope comes up to the eye.
    const float Opening = View * FMath::Lerp(1.7f, 1.f, Ease);
    // The mask turns fully opaque at 0.74 of its half width.
    const float Half = Opening / 0.74f;

    const FVector2f Drift = Sway.Get();
    const float Shift = View * 0.06f;
    const FVector2f Centre = Mid + FVector2f(FMath::Clamp(Drift.X * 40.f, -Shift, Shift), FMath::Clamp(-Drift.Y * 40.f, -Shift, Shift));

    const FLinearColor Black = Tint(Style, FLinearColor(0.f, 0.f, 0.f, Ease));
    FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(FVector2f(Half * 2.f, Half * 2.f), FSlateLayoutTransform(Centre - FVector2f(Half, Half))),
        &MaskBrush, ESlateDrawEffect::None, Tint(Style, FLinearColor(1.f, 1.f, 1.f, Ease)));
    FillRect(Geometry, Out, Layer, FVector2f(0.f, 0.f), FVector2f(Centre.X - Half, Size.Y), Black);
    FillRect(Geometry, Out, Layer, FVector2f(Centre.X + Half, 0.f), FVector2f(Size.X - Centre.X - Half, Size.Y), Black);
    FillRect(Geometry, Out, Layer, FVector2f(Centre.X - Half, 0.f), FVector2f(Half * 2.f, Centre.Y - Half), Black);
    FillRect(Geometry, Out, Layer, FVector2f(Centre.X - Half, Centre.Y + Half), FVector2f(Half * 2.f, Size.Y - Centre.Y - Half), Black);

    // The reticle is fixed to the glass, so it ignores the sway that moves the shadow.
    FLinearColor Col = Reticle.Get();
    Col.A = Ease * Style.GetColorAndOpacityTint().A;
    const FLinearColor Under(0.f, 0.f, 0.f, Col.A * 0.3f);
    const float Th = FMath::Max(1.f, Size.Y / 1080.f);
    const float Reach = Opening * 0.9f;
    const float Gap = 7.f * Th;
    const FVector2f Axes[4] = {FVector2f(1.f, 0.f), FVector2f(-1.f, 0.f), FVector2f(0.f, 1.f), FVector2f(0.f, -1.f)};
    for (const FVector2f& D : Axes)
    {
        Seg(Geometry, Out, Layer, Mid + D * Gap, Mid + D * Reach, Under, Th * 2.4f);
        Seg(Geometry, Out, Layer, Mid + D * Gap, Mid + D * Reach, Col, Th);
        const FVector2f Across(D.Y, D.X);
        for (int32 K = 1; K <= 6; ++K)
        {
            const FVector2f At = Mid + D * (Opening * 0.12f * K);
            const float Len = (K % 2 ? 3.5f : 6.f) * Th;
            Seg(Geometry, Out, Layer, At - Across * Len, At + Across * Len, FLinearColor(Col.R, Col.G, Col.B, Col.A * 0.75f), Th * 0.9f);
        }
    }
    Disc(Geometry, Out, Layer, Mid, 5.f * Th, FLinearColor(Col.R, Col.G, Col.B, Col.A * 0.22f));
    Disc(Geometry, Out, Layer, Mid, 2.f * Th, Col);
    return Layer;
}

UTexture2D* DeadlineGraph::MakeScopeMask()
{
    constexpr int32 N = 512;
    UTexture2D* Tex = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
    if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0) return nullptr;

    TArray<FColor> Pixels;
    Pixels.SetNumUninitialized(N * N);
    for (int32 Y = 0; Y < N; ++Y)
    {
        for (int32 X = 0; X < N; ++X)
        {
            const float Nx = (X + 0.5f) / N * 2.f - 1.f;
            const float Ny = (Y + 0.5f) / N * 2.f - 1.f;
            const float Rho = FMath::Sqrt(Nx * Nx + Ny * Ny);
            // Faint darkening toward the rim, then a soft shadow edge that closes to black.
            float Alpha = 0.f;
            if (Rho >= 0.74f) Alpha = 1.f;
            else if (Rho >= 0.62f) Alpha = FMath::Lerp(0.28f, 1.f, FMath::SmoothStep(0.f, 1.f, (Rho - 0.62f) / 0.12f));
            else if (Rho >= 0.44f) Alpha = 0.28f * FMath::SmoothStep(0.f, 1.f, (Rho - 0.44f) / 0.18f);
            // Slight cool fringe inside, warm outside: a hint of lens colour, no more.
            const float Cool = FMath::Exp(-FMath::Square((Rho - 0.64f) / 0.025f));
            const float Warm = FMath::Exp(-FMath::Square((Rho - 0.70f) / 0.020f));
            const float R = 0.05f * Warm + 0.01f * Cool;
            const float G = 0.03f * Warm + 0.03f * Cool;
            const float B = 0.01f * Warm + 0.07f * Cool;
            Pixels[Y * N + X] = FColor(
                static_cast<uint8>(FMath::Clamp(R, 0.f, 1.f) * 255.f), static_cast<uint8>(FMath::Clamp(G, 0.f, 1.f) * 255.f),
                static_cast<uint8>(FMath::Clamp(B, 0.f, 1.f) * 255.f), static_cast<uint8>(FMath::Clamp(Alpha, 0.f, 1.f) * 255.f));
        }
    }
    FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
    void* Dest = Mip.BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(Dest, Pixels.GetData(), static_cast<SIZE_T>(N) * N * sizeof(FColor));
    Mip.BulkData.Unlock();
    Tex->Filter = TF_Bilinear;
    Tex->AddressX = TA_Clamp;
    Tex->AddressY = TA_Clamp;
    Tex->NeverStream = true;
    Tex->UpdateResource();
    return Tex;
}
