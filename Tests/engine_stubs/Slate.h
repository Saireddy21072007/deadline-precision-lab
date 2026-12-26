// Hand-written declarations of the Slate API that the interface uses. Included by UE.h; same limits apply.
#pragma once
template <class T> class TWeakPtr { public: TWeakPtr(); template <class U> TWeakPtr(const TSharedRef<U>&); template <class U> TWeakPtr(const TSharedPtr<U>&); TSharedPtr<T> Pin() const; bool IsValid() const; void Reset(); };
template <class T, class U> TSharedRef<T> StaticCastSharedRef(const TSharedRef<U>&);
template <class T, class... A> TSharedRef<T> MakeShared(A&&...);
template <class F> struct TFunction : std::function<F> { using std::function<F>::function; };
template <class F> using TFunctionRef = TFunction<F>;
template <class T> struct TAttribute
{
    TAttribute(); template <class U, class = std::enable_if_t<std::is_convertible_v<U, T>>> TAttribute(U&&);
    template <class F> static TAttribute CreateLambda(F&& Fn) { static_assert(std::is_convertible_v<decltype(Fn()), T>); return {}; }
    const T& Get() const; bool IsSet() const;
};
struct FVector2f { float X, Y; FVector2f(); FVector2f(float, float); explicit FVector2f(const FVector2D&); operator FVector2D() const; static const FVector2f ZeroVector; FVector2f operator+(const FVector2f&) const; FVector2f operator-(const FVector2f&) const; FVector2f operator*(float) const; FVector2f operator/(float) const; FVector2f& operator+=(const FVector2f&); FVector2f& operator-=(const FVector2f&); float Size() const; };
struct FMargin { FMargin(); FMargin(float); FMargin(float, float); FMargin(float, float, float, float); };
struct FSlateColor { FSlateColor(); FSlateColor(const FLinearColor&); };
struct FOptionalSize { FOptionalSize(); FOptionalSize(float); };
struct FSlateFontInfo { int32 Size; };
struct FSlateRect {}; struct FPaintGeometry {}; struct FPaintArgs {}; class FSlateWindowElementList {}; struct FSlateLayoutTransform { explicit FSlateLayoutTransform(const FVector2f&); FSlateLayoutTransform(float, const FVector2f&); };
struct FWidgetStyle { const FLinearColor& GetColorAndOpacityTint() const; };
struct FGeometry { FVector2f GetLocalSize() const; FPaintGeometry ToPaintGeometry() const; FPaintGeometry ToPaintGeometry(const FVector2f&, const FSlateLayoutTransform&) const; };
struct FSlateBrush { FSlateBrush(); UObject* GetResourceObject() const; FSlateColor TintColor; };
struct FSlateColorBrush : FSlateBrush { FSlateColorBrush(const FLinearColor&); }; struct FSlateNoResource : FSlateBrush { FSlateNoResource(); };
struct FSlateRoundedBoxBrush : FSlateBrush { FSlateRoundedBoxBrush(const FLinearColor&, float); FSlateRoundedBoxBrush(const FLinearColor&, float, const FVector2f&); FSlateRoundedBoxBrush(const FLinearColor&, float, const FLinearColor&, float); };
struct FSlateImageBrush : FSlateBrush { FSlateImageBrush(UObject*, const FVector2f&); };
struct FButtonStyle { FButtonStyle& SetNormal(const FSlateBrush&); FButtonStyle& SetHovered(const FSlateBrush&); FButtonStyle& SetPressed(const FSlateBrush&); FButtonStyle& SetDisabled(const FSlateBrush&); FButtonStyle& SetNormalPadding(const FMargin&); FButtonStyle& SetPressedPadding(const FMargin&); };
struct FSliderStyle { FSliderStyle& SetNormalBarImage(const FSlateBrush&); FSliderStyle& SetHoveredBarImage(const FSlateBrush&); FSliderStyle& SetDisabledBarImage(const FSlateBrush&); FSliderStyle& SetNormalThumbImage(const FSlateBrush&); FSliderStyle& SetHoveredThumbImage(const FSlateBrush&); FSliderStyle& SetDisabledThumbImage(const FSlateBrush&); FSliderStyle& SetBarThickness(float); };
struct FCoreStyle { static FSlateFontInfo GetDefaultFontStyle(FName, float); };
enum class EVisibilityTag {}; struct EVisibility { static const EVisibility Visible, Collapsed, Hidden, HitTestInvisible, SelfHitTestInvisible; bool operator==(const EVisibility&) const; };
enum EHorizontalAlignment { HAlign_Fill, HAlign_Left, HAlign_Center, HAlign_Right }; enum EVerticalAlignment { VAlign_Fill, VAlign_Top, VAlign_Center, VAlign_Bottom };
namespace ETextJustify { enum Type { Left, Center, Right }; } enum class ESlateDrawEffect : uint8 { None }; enum class EFocusCause : uint8 { SetDirectly }; enum EOrientation { Orient_Horizontal, Orient_Vertical };
enum EConsumeMouseWheel_ { X_ }; enum class EWidgetClipping : uint8 { Inherit, ClipToBounds };
template <class R, class... A> struct TSlateDelegate { TSlateDelegate(); template <class F> static TSlateDelegate CreateLambda(F&& Fn) { static_assert(std::is_invocable_r_v<R, F, A...>); return {}; } };
using FOnClicked = TSlateDelegate<FReply>; using FSimpleDelegate = TSlateDelegate<void>; using FOnFloatValueChanged = TSlateDelegate<void, float>;
struct FSlateDrawElement
{
    enum ERotationSpace { RelativeToElement, RelativeToWorld };
    static void MakeLines(FSlateWindowElementList&, uint32, const FPaintGeometry&, TArray<FVector2f>, ESlateDrawEffect, const FLinearColor&, bool, float);
    static void MakeBox(FSlateWindowElementList&, uint32, const FPaintGeometry&, const FSlateBrush*, ESlateDrawEffect, const FLinearColor&);
    static void MakeRotatedBox(FSlateWindowElementList&, uint32, const FPaintGeometry&, const FSlateBrush*, ESlateDrawEffect, float, TOptional<FVector2f>, ERotationSpace, const FLinearColor&);
};
class SWidget { public: virtual ~SWidget(); bool HasKeyboardFocus() const; bool HasFocusedDescendants() const; bool IsHovered() const; void SetVisibility(TAttribute<EVisibility>); void SetEnabled(const TAttribute<bool>&);
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const; virtual FVector2D ComputeDesiredSize(float) const; };
template <class Self> struct TArgs { Self& Visibility(TAttribute<EVisibility>); Self& IsEnabled(TAttribute<bool>); Self& RenderOpacity(float); Self& Clipping(EWidgetClipping); Self& ToolTipText(TAttribute<FText>); };
class SLeafWidget : public SWidget {};
#define ARG(Type, Name) FArguments& Name(Type);
#define CONTENT() FArguments& operator[](const TSharedRef<SWidget>&);
#define SLATE_BEGIN_ARGS(W) struct FArguments : TArgs<FArguments> { using WidgetArgsType = FArguments; FArguments()
#define SLATE_ARGUMENT(T, N) T _##N; FArguments& N(T V) { _##N = V; return *this; }
#define SLATE_ATTRIBUTE(T, N) TAttribute<T> _##N; FArguments& N(TAttribute<T> V) { _##N = V; return *this; }
#define SLATE_END_ARGS() };
template <class Self> struct TSlot { Self& HAlign(EHorizontalAlignment); Self& VAlign(EVerticalAlignment); Self& Padding(TAttribute<FMargin>); Self& Padding(float); Self& Padding(float, float); Self& Padding(float, float, float, float); Self& operator[](const TSharedRef<SWidget>&); };
#define PANEL(S) static S::FSlotArguments Slot(); S::FSlotArguments AddSlot(int32 = -1); void ClearChildren(); struct FArguments : TArgs<FArguments> { FArguments& operator+(const S::FSlotArguments&); };
struct FVSlot { struct FSlotArguments : TSlot<FSlotArguments> { FSlotArguments& AutoHeight(); FSlotArguments& FillHeight(TAttribute<float>); FSlotArguments& MaxHeight(TAttribute<float>); }; };
struct FHSlot { struct FSlotArguments : TSlot<FSlotArguments> { FSlotArguments& AutoWidth(); FSlotArguments& FillWidth(TAttribute<float>); FSlotArguments& MaxWidth(TAttribute<float>); }; };
struct FOSlot { struct FSlotArguments : TSlot<FSlotArguments> {}; };
class SVerticalBox : public SWidget { public: PANEL(FVSlot) }; class SHorizontalBox : public SWidget { public: PANEL(FHSlot) }; class SOverlay : public SWidget { public: PANEL(FOSlot) }; class SScrollBox : public SWidget { public: PANEL(FOSlot) };
class SBox : public SWidget { public: struct FArguments : TArgs<FArguments> { ARG(TAttribute<FOptionalSize>, WidthOverride) ARG(TAttribute<FOptionalSize>, HeightOverride) ARG(TAttribute<FOptionalSize>, MinDesiredWidth) ARG(TAttribute<FOptionalSize>, MinDesiredHeight) ARG(TAttribute<FOptionalSize>, MaxDesiredWidth) ARG(TAttribute<FOptionalSize>, MaxDesiredHeight) ARG(EHorizontalAlignment, HAlign) ARG(EVerticalAlignment, VAlign) ARG(TAttribute<FMargin>, Padding) CONTENT() }; void SetContent(const TSharedRef<SWidget>&); };
class SBorder : public SWidget { public: struct FArguments : TArgs<FArguments> { ARG(TAttribute<const FSlateBrush*>, BorderImage) ARG(TAttribute<FSlateColor>, BorderBackgroundColor) ARG(TAttribute<FLinearColor>, ColorAndOpacity) ARG(TAttribute<FMargin>, Padding) ARG(EHorizontalAlignment, HAlign) ARG(EVerticalAlignment, VAlign) CONTENT() }; };
class STextBlock : public SWidget { public: struct FArguments : TArgs<FArguments> { ARG(TAttribute<FText>, Text) ARG(TAttribute<FSlateFontInfo>, Font) ARG(TAttribute<FSlateColor>, ColorAndOpacity) ARG(TAttribute<bool>, AutoWrapText) ARG(TAttribute<ETextJustify::Type>, Justification) ARG(TAttribute<FVector2D>, ShadowOffset) ARG(TAttribute<FLinearColor>, ShadowColorAndOpacity) }; };
class SButton : public SBorder { public: struct FArguments : TArgs<FArguments> { ARG(const FButtonStyle*, ButtonStyle) ARG(TAttribute<FMargin>, ContentPadding) ARG(FOnClicked, OnClicked) ARG(FSimpleDelegate, OnHovered) ARG(EHorizontalAlignment, HAlign) ARG(EVerticalAlignment, VAlign) ARG(bool, IsFocusable) CONTENT() }; bool IsPressed() const; };
class SSlider : public SWidget { public: struct FArguments : TArgs<FArguments> { ARG(const FSliderStyle*, Style) ARG(bool, IsFocusable) ARG(TAttribute<float>, Value) ARG(FOnFloatValueChanged, OnValueChanged) ARG(float, StepSize) }; };
class SSpacer : public SWidget { public: struct FArguments : TArgs<FArguments> { ARG(TAttribute<FVector2D>, Size) }; };
class SImage : public SWidget { public: struct FArguments : TArgs<FArguments> { ARG(TAttribute<const FSlateBrush*>, Image) ARG(TAttribute<FSlateColor>, ColorAndOpacity) }; };
class SWrapBox : public SWidget { public: PANEL(FOSlot) }; struct SNullWidget { static const TSharedRef<SWidget> NullWidget; };
template <class T> struct TMaker { template <class A> TSharedRef<T> operator<<=(const A& Args) const { if constexpr (requires(T& W) { W.Construct(Args); }) { T* W = nullptr; W->Construct(Args); } static_assert(std::is_same_v<A, typename T::FArguments>); return Make(); } static TSharedRef<T> Make(); };
template <class T, class V> TMaker<T> AssignMaker(TSharedPtr<V>&);
#define SNew(W, ...) TMaker<W>() <<= typename W::FArguments()
#define SAssignNew(Var, W, ...) AssignMaker<W>(Var) <<= typename W::FArguments()
class FSlateApplication { public: static FSlateApplication& Get(); static bool IsInitialized(); bool SetKeyboardFocus(const TSharedPtr<SWidget>&, EFocusCause); };
struct FInputModeUIOnly : FInputModeDataBase { FInputModeUIOnly& SetLockMouseToViewportBehavior(EMouseLockMode); template <class T> FInputModeUIOnly& SetWidgetToFocus(T); };
enum EPixelFormat { PF_B8G8R8A8 }; enum TextureFilter { TF_Bilinear }; enum TextureAddress { TA_Clamp }; enum { LOCK_READ_WRITE = 3 }; using SIZE_T = size_t;
struct FMemory { static int32 Memcmp(const void*, const void*, SIZE_T); static void* Memcpy(void*, const void*, SIZE_T); }; struct FByteBulkData { void* Lock(uint32); void Unlock(); }; struct FTexture2DMipMap { FByteBulkData BulkData; }; struct FTexturePlatformData { TArray<FTexture2DMipMap> Mips; };
class UTexture2D : public UObject { public: static UTexture2D* CreateTransient(int32, int32, EPixelFormat); FTexturePlatformData* GetPlatformData() const; TextureFilter Filter; TextureAddress AddressX, AddressY; uint8 NeverStream : 1; void UpdateResource(); };
namespace EQuitPreference { enum Type { Quit, Background }; } struct UKismetSystemLibrary { static void QuitGame(const UObject*, APlayerController*, EQuitPreference::Type, bool); };
struct FTCHARToUTF8 { explicit FTCHARToUTF8(const TCHAR*); FTCHARToUTF8(const TCHAR*, int32); const char* Get() const; int32 Length() const; };
struct FUTF8ToTCHAR { FUTF8ToTCHAR(const char*, int32); const TCHAR* Get() const; int32 Length() const; };
