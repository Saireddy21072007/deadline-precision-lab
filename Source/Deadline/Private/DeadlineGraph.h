#pragma once
#include "CoreMinimal.h"
#include "DeadlineTypes.h"
#include "Brushes/SlateImageBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

class UTexture2D;

// Plot data for a lesson run. Everything is in the lesson's own units.
struct FDeadlineGraphData
{
    TArray<FVector2f> Curve;
    TOptional<FVector2f> Actual;
    TOptional<FVector2f> Predicted;
    FVector2f Lo = FVector2f::ZeroVector;
    FVector2f Hi = FVector2f(1.f, 1.f);
    void Fit();
};

// Circle for what happened, diamond for what was predicted. Never colour alone.
class SDeadlineMark : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlineMark) : _bPredicted(false) {}
        SLATE_ARGUMENT(bool, bPredicted)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs) { bPredicted = InArgs._bPredicted; }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override;
private:
    bool bPredicted = false;
};

class SDeadlineCurve : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlineCurve) {}
        SLATE_ARGUMENT(TSharedPtr<FDeadlineGraphData>, Data)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs) { Data = InArgs._Data; }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(420.f, 260.f); }
private:
    TSharedPtr<FDeadlineGraphData> Data;
};

// Side or top view of the last shot. Axes autoscale separately, so the vertical axis of the side view is exaggerated.
class SDeadlinePath : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlinePath) : _bTop(false) {}
        SLATE_ARGUMENT(bool, bTop)
        SLATE_ARGUMENT(TFunction<const FDeadlineShot*()>, Shot)
        // Seconds into the flight; a negative value draws the whole path.
        SLATE_ARGUMENT(TFunction<double()>, Cursor)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs)
    {
        bTop = InArgs._bTop;
        Shot = InArgs._Shot;
        Cursor = InArgs._Cursor;
    }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(420.f, 180.f); }
private:
    bool bTop = false;
    TFunction<const FDeadlineShot*()> Shot;
    TFunction<double()> Cursor;
};

// Target face with its five rings and both marks, in face-relative coordinates.
class SDeadlineFace : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlineFace) {}
        SLATE_ARGUMENT(TFunction<const FDeadlineShot*()>, Shot)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs) { Shot = InArgs._Shot; }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(280.f, 280.f); }
private:
    TFunction<const FDeadlineShot*()> Shot;
};

// A bar either side of a centre line; the sign is also printed beside it by the caller.
class SDeadlineBar : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlineBar) : _Value(0.f), _Range(1.f), _bSigned(true) {}
        SLATE_ATTRIBUTE(float, Value)
        SLATE_ATTRIBUTE(float, Range)
        SLATE_ARGUMENT(bool, bSigned)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs)
    {
        Value = InArgs._Value;
        Range = InArgs._Range;
        bSigned = InArgs._bSigned;
    }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(240.f, 14.f); }
private:
    TAttribute<float> Value;
    TAttribute<float> Range;
    bool bSigned = true;
};

class SDeadlineWind : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlineWind) : _Angle(0.f), _Calm(false) {}
        // Degrees clockwise from straight ahead.
        SLATE_ATTRIBUTE(float, Angle)
        SLATE_ATTRIBUTE(bool, Calm)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs)
    {
        Angle = InArgs._Angle;
        Calm = InArgs._Calm;
    }
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(64.f, 64.f); }
private:
    TAttribute<float> Angle;
    TAttribute<bool> Calm;
};

// Rifle scope view: black surround with a soft exit-pupil shadow that drifts with sway, and a fine crosshair.
class SDeadlineScope : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeadlineScope) : _Mask(nullptr) {}
        SLATE_ARGUMENT(UTexture2D*, Mask)
        SLATE_ATTRIBUTE(float, Lens)
        // Yaw and pitch sway in degrees.
        SLATE_ATTRIBUTE(FVector2f, Sway)
        SLATE_ATTRIBUTE(FLinearColor, Reticle)
    SLATE_END_ARGS()
    void Construct(const FArguments& InArgs);
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f, 1.f); }
private:
    FSlateBrush MaskBrush;
    TAttribute<float> Lens;
    TAttribute<FVector2f> Sway;
    TAttribute<FLinearColor> Reticle;
};

namespace DeadlineGraph
{
// Soft-edged black mask, 512 square, clear in the middle. Returns null if the engine refuses the texture.
UTexture2D* MakeScopeMask();
// Position of the shot at a time into its flight, interpolated by the stored sample times.
dl::Vec3 PathAt(const FDeadlineShot& Shot, double Seconds);
}
