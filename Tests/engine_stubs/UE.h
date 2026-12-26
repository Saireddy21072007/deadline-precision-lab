// Hand-written declarations of the small part of the Unreal API that DEADLINE's gameplay code uses.
// They let Scripts/Validation/typecheck.py find typos, wrong types and header mismatches without the engine.
// They are NOT the engine: passing this check does not prove that a real Unreal build succeeds.
#pragma once
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <type_traits>
#include <utility>

using uint8 = std::uint8_t; using int32 = std::int32_t; using uint32 = std::uint32_t;
using int64 = std::int64_t; using uint64 = std::uint64_t; using TCHAR = wchar_t; using ANSICHAR = char; using UTF8CHAR = char;
#define TEXT(x) L##x
#define UE_LOG(Category, Level, Format, ...) ((void)0)
#define ensure(x) (!!(x))
#define checkf(x, ...) ((void)(x))
#define check(x) ((void)(x))
#define FORCEINLINE inline
#define UE_ARRAY_COUNT(a) ((int32)(sizeof(a) / sizeof(a[0])))
#define INDEX_NONE (-1)
#define KINDA_SMALL_NUMBER 1e-4f
#define UE_KINDA_SMALL_NUMBER 1e-4f
#define NAME_None FName()
#define UE_PI 3.1415927f
#define UE_DOUBLE_PI 3.141592653589793
#define TCHAR_TO_UTF8(x) ((const char*)(x))
#define UTF8_TO_TCHAR(x) ((const TCHAR*)(x))
#define DEADLINE_API
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define UMETA(...)
#define IMPLEMENT_MODULE(...)
#define IMPLEMENT_PRIMARY_GAME_MODULE(...)
template <class T> std::remove_reference_t<T>&& MoveTemp(T&& V) { return static_cast<std::remove_reference_t<T>&&>(V); }
class UClass; class UWorld; class AActor; class APawn; class AController; class APlayerController; class UPrimitiveComponent;
class UMaterialInterface; class ULocalPlayer; class SWidget; class UObject; class USoundBase; class USoundAttenuation; class UStaticMesh;

struct FChar { static bool IsUpper(TCHAR); static bool IsLower(TCHAR); static bool IsDigit(TCHAR); };
struct FCString { static int32 Strcmp(const TCHAR*, const TCHAR*); };
namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }
template <class T> struct TArray;
struct FString
{
    FString(); FString(const TCHAR*); static FString Join(const TArray<FString>&, const TCHAR*); void Reset(); FString Left(int32) const; FString Replace(const TCHAR*, const TCHAR*) const;
    const TCHAR* operator*() const;
    bool Split(const FString&, FString*, FString*) const;
    bool StartsWith(const FString&) const; bool EndsWith(const FString&) const; bool Contains(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase) const;
    bool IsEmpty() const; int32 Len() const; FString& AppendChar(TCHAR); FString ToLower() const; FString ToUpper() const; TCHAR operator[](int32) const;
    template <class... A> static FString Printf(const TCHAR*, A...);
    static FString FromInt(int32);
    FString operator+(const FString&) const; FString operator+(const TCHAR*) const;
    FString& operator+=(const FString&); FString& operator+=(const TCHAR*);
    bool operator<(const FString&) const; bool operator==(const FString&) const; bool Equals(const FString&, ESearchCase::Type) const; int32 Compare(const FString&, ESearchCase::Type = ESearchCase::CaseSensitive) const; bool StartsWith(const FString&, ESearchCase::Type) const; bool RemoveFromEnd(const FString&); bool RemoveFromEnd(const TCHAR*, ESearchCase::Type); bool operator==(const TCHAR*) const;
};
FString operator+(const TCHAR*, const FString&);
struct FName { FName(); FName(const TCHAR*); FName(const char*); FString ToString() const; bool IsNone() const; bool operator==(const FName&) const; bool operator!=(const FName&) const; };
uint32 GetTypeHash(const FName&);
struct FText { static FText FromString(const FString&); static FText FromName(FName); static FText GetEmpty(); FString ToString() const; template <class... A> static FText Format(const FText&, A...); static FText AsNumber(double, const void* = nullptr); static FText AsDate(const struct FDateTime&); bool IsEmpty() const; };
#define LOCTEXT(Key, Text) FText()
#define NSLOCTEXT(Space, Key, Text) FText()
#define INVTEXT(Text) FText()

template <class T> struct TObjectPtr
{
    TObjectPtr() = default; TObjectPtr(T* P) : Value(P) {} TObjectPtr(std::nullptr_t) {}
    T* Get() const { return Value; } operator T*() const { return Value; } T* operator->() const { return Value; } T& operator*() const { return *Value; }
    T* Value = nullptr;
};
template <class T> struct TWeakObjectPtr { TWeakObjectPtr(); TWeakObjectPtr(T*); T* Get() const; bool IsValid() const; T* operator->() const; };
template <class T> struct TSoftObjectPtr { bool IsNull() const; T* LoadSynchronous() const; T* Get() const; };
template <class T> struct TSubclassOf { TSubclassOf(); TSubclassOf(UClass*); };
template <class T> struct TOptional
{
    TOptional(); TOptional(const T&); TOptional(T&&);
    explicit operator bool() const; bool IsSet() const; T& GetValue(); const T& GetValue() const; void Reset(); T* operator->(); const T* operator->() const; T& operator*(); const T& operator*() const;
};
template <class T> struct TArray
{
    TArray(); TArray(std::initializer_list<T>);
    int32 Num() const; int32 Add(const T&); template <class... A> int32 Emplace(A&&...); template <class... A> T& Emplace_GetRef(A&&...); void Reset(int32 = 0); void Empty(int32 = 0); void Reserve(int32); void SetNum(int32); void SetNumUninitialized(int32);
    void RemoveAt(int32); template <class F> int32 RemoveAll(F Fn) { return Fn((*this)[0]) ? 1 : 0; } void RemoveAt(int32, int32); bool IsValidIndex(int32) const; T& operator[](int32); const T& operator[](int32) const; T* GetData(); const T* GetData() const; void Append(const T*, int32); void Append(const TArray&); T& Last(); const T& Last() const;
    T* begin(); T* end(); const T* begin() const; const T* end() const; bool IsEmpty() const; bool Contains(const T&) const; template <class F> int32 IndexOfByPredicate(F Fn) const { return Fn((*this)[0]) ? 0 : -1; } template <class F> const T* FindByPredicate(F Fn) const { return Fn((*this)[0]) ? begin() : nullptr; } template <class F> T* FindByPredicate(F Fn) { return Fn((*this)[0]) ? begin() : nullptr; } template <class F> void Sort(F Fn) { (void)static_cast<bool>(Fn((*this)[0], (*this)[0])); } void Insert(const T&, int32); int32 AddUnique(const T&);
};
template <class T> struct TSet { bool IsEmpty() const; int32 Remove(const T&); void Reset(); const T* begin() const; const T* end() const; bool Contains(const T&) const; bool Contains(const TCHAR*) const; void Add(const T&); };
template <class K, class V> struct TPair { K Key; V Value; };
template <class K, class V> struct TMap
{
    V& Add(const K&, const V&); V* Find(const K&); const V* Find(const K&) const; bool Contains(const K&) const; int32 GetKeys(TArray<K>&) const; int32 Remove(const K&); void Reset(); void Empty(); int32 Num() const; struct TIterator { explicit operator bool() const; TIterator& operator++(); const K& Key() const; V& Value() const; void RemoveCurrent(); }; TIterator CreateIterator(); V& operator[](const K&); const V& operator[](const K&) const;
    TPair<K, V>* begin(); TPair<K, V>* end(); const TPair<K, V>* begin() const; const TPair<K, V>* end() const;
};

struct FMath
{
    template <class T> static T Abs(T); template <class A, class B> static std::common_type_t<A, B> Max(A, B); template <class A, class B> static std::common_type_t<A, B> Min(A, B);
    template <class T> static T Clamp(T, std::type_identity_t<T>, std::type_identity_t<T>); template <class T, class U> static T Lerp(const T&, const T&, const U&);
    static float SmoothStep(float, float, float); static double SmoothStep(double, double, double);
    static float FInterpTo(float, float, float, float); static double FInterpTo(double, double, double, double);
    static float FInterpConstantTo(float, float, float, float);
    template <class T> static T Sin(T); template <class T> static T Cos(T); template <class T> static T Tan(T); template <class T> static T Exp(T); template <class T> static T Sqrt(T); template <class T> static T Square(T); template <class T> static T Loge(T);
    template <class T> static T Fmod(T, std::type_identity_t<T>); template <class T> static T Atan2(T, std::type_identity_t<T>); template <class T> static T DegreesToRadians(T); template <class T> static T RadiansToDegrees(T);
    static double FloorToDouble(double); static int32 FloorToInt(double); static int32 CeilToInt(float); static int32 RoundToInt(float); static int32 RoundToInt(double);
    static int32 RandRange(int32, int32); static float FRandRange(float, float); static bool IsNearlyEqual(double, double, double = 1e-8); static bool IsNearlyZero(double, double = 1e-8); template <class T> static bool IsFinite(T); static float GridSnap(float, float); static double GridSnap(double, double);
};
struct FQuat; struct FRotator; struct FTransform;
struct FVector2D { double X, Y; FVector2D(); FVector2D(double, double); FVector2D operator*(double) const; FVector2D operator+(const FVector2D&) const; FVector2D operator-(const FVector2D&) const; double Size() const; static const FVector2D ZeroVector; };
struct FVector
{
    double X, Y, Z; FVector(); explicit FVector(double); FVector(double, double, double);
    static const FVector ZeroVector, OneVector, UpVector;
    double Size() const; double Size2D() const; double Length() const; FVector GetSafeNormal() const; FRotator Rotation() const; static double Dist(const FVector&, const FVector&); static double Dist2D(const FVector&, const FVector&);
    FVector operator+(const FVector&) const; FVector operator-(const FVector&) const; FVector operator*(double) const; FVector operator*(const FVector&) const; FVector operator/(double) const; FVector operator-() const; FVector& operator+=(const FVector&); FVector& operator-=(const FVector&);
};
FVector operator*(double, const FVector&);
struct FRotator { double Pitch, Yaw, Roll; FRotator(); FRotator(double, double, double); static const FRotator ZeroRotator; FQuat Quaternion() const; FVector RotateVector(const FVector&) const; static double NormalizeAxis(double); FRotator operator+(const FRotator&) const; FRotator operator*(double) const; FVector Vector() const; };
struct FQuat { FQuat(); FQuat(const FVector&, double); static const FQuat Identity; static FQuat FindBetweenNormals(const FVector&, const FVector&); FQuat operator*(const FQuat&) const; FRotator Rotator() const; };
struct FTransform { FTransform(); FTransform(const FQuat&, const FVector&, const FVector& = FVector::OneVector); FTransform(const FRotator&, const FVector&, const FVector& = FVector::OneVector); };
namespace EAxis { enum Type { None, X, Y, Z }; }
struct FRotationMatrix { explicit FRotationMatrix(const FRotator&); FVector GetUnitAxis(EAxis::Type) const; };
struct FColor { FColor(uint8, uint8, uint8, uint8 = 255); };
struct FLinearColor { float R, G, B, A; FLinearColor(); FLinearColor(float, float, float, float = 1); static const FLinearColor White, Black, Transparent; bool Equals(const FLinearColor&, float = 1e-4f) const; FLinearColor operator*(float) const; bool operator==(const FLinearColor&) const; FLinearColor CopyWithNewOpacity(float) const; };
struct FDateTime { static FDateTime UtcNow(); static FDateTime Now(); FString ToString(const TCHAR*) const; FString ToString() const; };

enum class ENetMode { X }; enum ELevelTick { LEVELTICK_All }; enum ETickingGroup { TG_PrePhysics, TG_PostPhysics, TG_PostUpdateWork };
enum ECollisionChannel { ECC_Visibility }; namespace ECollisionEnabled { enum Type { NoCollision, QueryOnly, QueryAndPhysics }; } namespace EComponentMobility { enum Type { Static, Stationary, Movable }; }
enum EMovementMode { MOVE_Walking, MOVE_Flying }; enum ELoadFlags { LOAD_NoWarn = 1, LOAD_Quiet = 2 };
struct FApp { static double GetDeltaTime(); static bool HasFocus(); static bool CanEverRender(); };

class UObject { public: virtual ~UObject(); virtual UWorld* GetWorld() const; FString GetName() const; virtual bool Modify(bool = true); template <class T> bool IsA() const; virtual void PostInitProperties(); virtual void BeginDestroy();
    static UClass* StaticClass(); protected: template <class T> T* CreateDefaultSubobject(FName); template <class T> T* CreateDefaultSubobject(const TCHAR*); };
class UClass : public UObject {};
bool IsValid(const UObject*);
template <class T> T* Cast(UObject*); template <class T> const T* Cast(const UObject*); template <class T, class U> T* Cast(const TObjectPtr<U>&);
template <class T> T* NewObject(UObject* = nullptr); template <class T> T* LoadObject(UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = 0); template <class T> const T* GetDefault(); template <class T> T* GetMutableDefault();
struct FActorTickFunction { bool bCanEverTick, bStartWithTickEnabled; ETickingGroup TickGroup; }; struct FActorComponentTickFunction : FActorTickFunction {};
class UActorComponent : public UObject { public: AActor* GetOwner() const; void RegisterComponent(); void DestroyComponent(bool = false); FActorComponentTickFunction PrimaryComponentTick; virtual void TickComponent(float, ELevelTick, FActorComponentTickFunction*); void Activate(bool = false); bool bAutoActivate; void AddTickPrerequisiteActor(AActor*); void AddTickPrerequisiteComponent(UActorComponent*); protected: virtual void BeginPlay(); };
class USceneComponent : public UActorComponent { public:
    void SetupAttachment(USceneComponent*, FName = FName()); void SetRelativeLocation(FVector); void SetRelativeRotation(FRotator); void SetRelativeLocationAndRotation(FVector, FRotator); void SetRelativeLocationAndRotation(FVector, const FQuat&); void SetRelativeScale3D(FVector);
    void SetWorldLocation(FVector); void SetWorldRotation(FRotator); void SetWorldRotation(const FQuat&); void SetWorldScale3D(FVector); void SetVisibility(bool, bool = false); bool IsVisible() const; void SetMobility(EComponentMobility::Type);
    void SetUsingAbsoluteLocation(bool); void SetUsingAbsoluteRotation(bool); void SetUsingAbsoluteScale(bool); FVector GetRelativeLocation() const; FVector GetComponentLocation() const; FRotator GetComponentRotation() const; FVector GetForwardVector() const; FVector GetUpVector() const; FVector GetRightVector() const; };
class UMaterialInstanceDynamic; 
class UMaterialInterface : public UObject {};
class UMaterialInstanceDynamic : public UMaterialInterface { public: static UMaterialInstanceDynamic* Create(UMaterialInterface*, UObject*); void SetVectorParameterValue(FName, FLinearColor); void SetScalarParameterValue(FName, float); };
class UPrimitiveComponent : public USceneComponent { public: void SetCollisionEnabled(ECollisionEnabled::Type); void SetCollisionProfileName(FName); void SetCastShadow(bool); virtual void SetMaterial(int32, UMaterialInterface*); void SetCullDistance(float); };
class UStaticMesh : public UObject {};
class UStaticMeshComponent : public UPrimitiveComponent { public: virtual bool SetStaticMesh(UStaticMesh*); };
class UInstancedStaticMeshComponent : public UStaticMeshComponent { public: int32 AddInstance(const FTransform&, bool = false); TArray<int32> AddInstances(const TArray<FTransform>&, bool, bool = false, bool = true); void ClearInstances(); int32 GetInstanceCount() const; bool BatchUpdateInstancesTransforms(int32, const TArray<FTransform>&, bool = false, bool = false, bool = false); void SetCullDistances(int32, int32); };
class UHierarchicalInstancedStaticMeshComponent : public UInstancedStaticMeshComponent { public: uint8 bEnableDensityScaling : 1; };
class ULightComponent : public USceneComponent { public: void SetIntensity(float); void SetLightColor(FLinearColor, bool = true); void SetCastShadows(bool); void SetVolumetricScatteringIntensity(float); };
class UPointLightComponent : public ULightComponent { public: void SetAttenuationRadius(float); };
class UDirectionalLightComponent : public ULightComponent { public: uint32 bAtmosphereSunLight : 1; void SetAtmosphereSunLight(bool); float DynamicShadowDistanceMovableLight; int32 DynamicShadowCascades; };
class USkyLightComponent : public USceneComponent { public: void SetIntensity(float); void RecaptureSky(); bool bRealTimeCapture; uint32 bLowerHemisphereIsBlack : 1; };
class USkyAtmosphereComponent : public USceneComponent {}; class UVolumetricCloudComponent : public USceneComponent { public: void SetMaterial(UMaterialInterface*); };
class UExponentialHeightFogComponent : public USceneComponent { public: void SetFogDensity(float); void SetFogHeightFalloff(float); void SetFogInscatteringColor(FLinearColor); void SetVolumetricFog(bool); void SetFogMaxOpacity(float); void SetStartDistance(float); };
enum EAutoExposureMethod { AEM_Histogram, AEM_Basic, AEM_Manual };
struct FPostProcessSettings { uint8 bOverride_AutoExposureMethod : 1, bOverride_AutoExposureMinBrightness : 1, bOverride_AutoExposureMaxBrightness : 1, bOverride_MotionBlurAmount : 1, bOverride_AutoExposureBias : 1; EAutoExposureMethod AutoExposureMethod; float AutoExposureMinBrightness, AutoExposureMaxBrightness, MotionBlurAmount, AutoExposureBias; };
class UPostProcessComponent : public USceneComponent { public: uint8 bUnbound : 1; FPostProcessSettings Settings; };
enum EHorizTextAligment { EHTA_Left, EHTA_Center }; class UTextRenderComponent : public UPrimitiveComponent { public: void SetText(const FText&); void SetHorizontalAlignment(EHorizTextAligment); void SetWorldSize(float); void SetTextRenderColor(FColor); };
class UCameraComponent : public USceneComponent { public: float FieldOfView; void SetFieldOfView(float); uint8 bUsePawnControlRotation : 1; FPostProcessSettings PostProcessSettings; };
class UCapsuleComponent : public UPrimitiveComponent { public: void InitCapsuleSize(float, float); };
class UNiagaraSystem : public UObject {}; class UNiagaraComponent : public UPrimitiveComponent { public: void SetAsset(UNiagaraSystem*, bool = true); };
class UMaterialParameterCollection : public UObject {}; struct UKismetMaterialLibrary { static void SetVectorParameterValue(UObject*, UMaterialParameterCollection*, FName, const FLinearColor&); static void SetScalarParameterValue(UObject*, UMaterialParameterCollection*, FName, float); };

class USoundBase : public UObject {}; class USoundWave : public USoundBase { public: uint8 bLooping : 1; float Duration; };
enum class EAttenuationDistanceModel : uint8 { Linear, Logarithmic, Inverse, LogReverse, NaturalSound, Custom }; namespace EAttenuationShape { enum Type { Sphere, Capsule }; }
struct FSoundAttenuationSettings { uint8 bAttenuate : 1, bSpatialize : 1; EAttenuationDistanceModel DistanceAlgorithm; EAttenuationShape::Type AttenuationShape; FVector AttenuationShapeExtents; float FalloffDistance; };
class USoundAttenuation : public UObject { public: FSoundAttenuationSettings Attenuation; };
class UAudioComponent : public USceneComponent { public: uint8 bAutoDestroy : 1, bAllowSpatialization : 1; float VolumeMultiplier; void SetSound(USoundBase*); void SetVolumeMultiplier(float); bool IsPlaying() const; void Play(float = 0); void Stop(); };
class USaveGame : public UObject {}; UObject* GetTransientPackage();
struct UGameplayStatics { static bool DoesSaveGameExist(const FString&, int32); static USaveGame* LoadGameFromSlot(const FString&, int32); static bool SaveGameToSlot(USaveGame*, const FString&, int32); static void PlaySound2D(const UObject*, USoundBase*, float = 1, float = 1); static void PlaySoundAtLocation(const UObject*, USoundBase*, FVector, FRotator, float = 1, float = 1, float = 0, USoundAttenuation* = nullptr); };

struct FTimerHandle { bool IsValid() const; }; struct FTimerDelegate { template <class F> static FTimerDelegate CreateWeakLambda(UObject*, F) { return {}; } };
class FTimerManager { public: void SetTimer(FTimerHandle&, const FTimerDelegate&, float, bool); bool TimerExists(FTimerHandle) const; void PauseTimer(FTimerHandle); void UnPauseTimer(FTimerHandle); void ClearTimer(FTimerHandle&); };
struct FCollisionQueryParams { void AddIgnoredActor(const AActor*); static const FCollisionQueryParams DefaultQueryParam; }; struct FHitResult { FVector ImpactPoint, ImpactNormal; UPrimitiveComponent* GetComponent() const; bool bBlockingHit; };
class UWorld : public UObject { public: template <class T> T* SpawnActor(); template <class T> T* SpawnActor(const FVector&, const FRotator&); template <class T> T* GetAuthGameMode() const; APlayerController* GetFirstPlayerController() const; bool LineTraceSingleByChannel(FHitResult&, const FVector&, const FVector&, ECollisionChannel, const FCollisionQueryParams& = FCollisionQueryParams::DefaultQueryParam) const; FTimerManager& GetTimerManager() const; float GetDeltaSeconds() const; double GetRealTimeSeconds() const; double GetTimeSeconds() const; };
template <class T> struct TActorIterator { explicit TActorIterator(const UWorld*); explicit operator bool() const; TActorIterator& operator++(); T* operator*() const; T* operator->() const; };
class AActor : public UObject { public: AActor(); virtual void Tick(float); void SetActorHiddenInGame(bool); bool Destroy(); bool SetActorLocation(const FVector&); bool SetActorLocationAndRotation(FVector, FRotator); FVector GetActorLocation() const; FRotator GetActorRotation() const; FVector GetVelocity() const; bool TeleportTo(const FVector&, const FRotator&, bool = false, bool = false); FActorTickFunction PrimaryActorTick; template <class T> T* FindComponentByClass() const; void SetActorTickEnabled(bool); void SetTickGroup(ETickingGroup); bool SetRootComponent(USceneComponent*); protected: virtual void BeginPlay(); TObjectPtr<USceneComponent> RootComponent; };
class APlayerStart : public AActor {}; class UInputComponent : public UActorComponent {};
class AController : public AActor { public: APawn* GetPawn() const; FRotator GetControlRotation() const; virtual void SetControlRotation(const FRotator&); };
class APawn : public AActor { public: AController* GetController() const; FRotator GetControlRotation() const; void AddMovementInput(FVector, float = 1, bool = false); FVector ConsumeMovementInputVector(); };
struct FFindFloorResult { FHitResult HitResult; }; class UCharacterMovementComponent : public UActorComponent { public: float MaxWalkSpeed, GravityScale; FFindFloorResult CurrentFloor; void SetMovementMode(EMovementMode, uint8 = 0); void StopMovementImmediately(); bool IsMovingOnGround() const; };
class ACharacter : public APawn { public: UCapsuleComponent* GetCapsuleComponent() const; UCharacterMovementComponent* GetCharacterMovement() const; };
class APlayerCameraManager : public AActor { public: FVector GetCameraLocation() const; FRotator GetCameraRotation() const; };
struct FInputModeDataBase {}; struct FInputModeGameOnly : FInputModeDataBase {}; template <class T> class TSharedRef; enum class EMouseLockMode : uint8 { DoNotLock, LockOnCapture, LockAlways, LockInFullscreen }; struct FInputModeGameAndUI : FInputModeDataBase { FInputModeGameAndUI& SetLockMouseToViewportBehavior(EMouseLockMode); template <class T> FInputModeGameAndUI& SetWidgetToFocus(T); FInputModeGameAndUI& SetHideCursorDuringCapture(bool); };
class APlayerController : public AController { public: virtual void PlayerTick(float); virtual void SetupInputComponent(); bool IsLocalController() const; void GetPlayerViewPoint(FVector&, FRotator&) const; ULocalPlayer* GetLocalPlayer() const; void SetInputMode(const FInputModeDataBase&); uint32 bShowMouseCursor : 1; TObjectPtr<APlayerCameraManager> PlayerCameraManager; TObjectPtr<UInputComponent> InputComponent; bool SetPause(bool); void ConsoleCommand(const FString&); };
class AGameModeBase : public AActor { public: TSubclassOf<APawn> DefaultPawnClass; TSubclassOf<APlayerController> PlayerControllerClass; virtual AActor* FindPlayerStart(AController*, const FString& = FString()); };
class ULocalPlayer : public UObject { public: template <class T> T* GetSubsystem() const; };

struct FKey { FKey(); bool IsValid() const; bool IsGamepadKey() const; bool IsAxis1D() const; bool IsAxis2D() const; bool IsAxis3D() const; bool IsMouseButton() const; FName GetFName() const; FText GetDisplayName(bool = true) const; bool operator==(const FKey&) const; bool operator!=(const FKey&) const; };
struct EKeys { static const FKey W, S, A, D, Q, E, F, R, Tab, Escape, SpaceBar, Enter, LeftShift, Mouse2D, LeftMouseButton, RightMouseButton, MouseScrollUp, MouseScrollDown, Invalid, Gamepad_Left2D, Gamepad_Right2D, Gamepad_LeftThumbstick, Gamepad_LeftTrigger, Gamepad_RightTrigger, Gamepad_DPad_Up, Gamepad_DPad_Down, Gamepad_DPad_Left, Gamepad_DPad_Right, Gamepad_LeftShoulder, Gamepad_RightShoulder, Gamepad_FaceButton_Left, Gamepad_FaceButton_Right, Gamepad_FaceButton_Top, Gamepad_FaceButton_Bottom, Gamepad_Special_Left, Gamepad_Special_Right; };
enum class EInputActionValueType : uint8 { Boolean, Axis1D, Axis2D, Axis3D }; enum class ETriggerEvent : uint8 { None, Triggered, Started, Ongoing, Canceled, Completed };
struct FInputActionValue { template <class T> T Get() const; }; class UInputAction : public UObject { public: EInputActionValueType ValueType; bool bTriggerWhenPaused; };
class UInputModifier : public UObject {}; class UInputModifierDeadZone : public UInputModifier {}; class UInputModifierNegate : public UInputModifier {}; struct FEnhancedActionKeyMapping { TArray<TObjectPtr<UInputModifier>> Modifiers; };
class UInputMappingContext : public UObject { public: FEnhancedActionKeyMapping& MapKey(const UInputAction*, FKey); };
class UEnhancedInputLocalPlayerSubsystem : public UObject { public: void AddMappingContext(const UInputMappingContext*, int32); void RemoveMappingContext(const UInputMappingContext*); };
class UEnhancedInputComponent : public UInputComponent { public: template <class U, class... V> void BindAction(const UInputAction*, ETriggerEvent, U*, void (U::*)(const FInputActionValue&, V...), std::type_identity_t<V>...); };

template <class T> class TSharedRef { public: T* operator->() const; T& operator*() const; T& Get() const; template <class U> operator TSharedRef<U>() const; };
template <class T> class TSharedPtr { public: TSharedPtr(); TSharedPtr(std::nullptr_t); template <class U> TSharedPtr(const TSharedPtr<U>&); TSharedRef<T> ToSharedRef() const; T& operator*() const; explicit operator bool() const; template <class U> TSharedPtr(const TSharedRef<U>&); T* operator->() const; bool IsValid() const; void Reset(); T* Get() const; };
struct FGeometry; struct FKeyEvent { FKey GetKey() const; bool IsRepeat() const; }; struct FReply { static FReply Handled(); static FReply Unhandled(); };
class UUserWidget : public UObject { public: TSharedRef<SWidget> TakeWidget(); void AddToViewport(int32 = 0); bool IsFocusable() const; void SetIsFocusable(bool); APlayerController* GetOwningPlayer() const; APawn* GetOwningPlayerPawn() const; protected: virtual TSharedRef<SWidget> RebuildWidget(); virtual void ReleaseSlateResources(bool); virtual void NativeTick(const FGeometry&, float); virtual FReply NativeOnKeyDown(const FGeometry&, const FKeyEvent&); virtual void NativeConstruct(); virtual FReply NativeOnPreviewKeyDown(const FGeometry&, const FKeyEvent&); };
template <class T> T* CreateWidget(APlayerController*, UClass*);
class UGameUserSettings : public UObject { public: static UGameUserSettings* GetGameUserSettings(); virtual void SetToDefaults(); virtual void ApplySettings(bool); virtual void SaveSettings(); virtual void LoadSettings(bool = false); void SetOverallScalabilityLevel(int32); int32 GetOverallScalabilityLevel() const; void SetResolutionScaleValueEx(float); void GetResolutionScaleInformationEx(float&, float&, float&, float&) const; void SetFrameRateLimit(float); float GetFrameRateLimit() const; };
class UEngine : public UObject { public: UGameUserSettings* GetGameUserSettings(); }; extern UEngine* GEngine;
struct FArchive { bool IsError() const; int64 TotalSize(); int64 Tell(); bool AtEnd(); void Serialize(void*, int64); FArchive& operator<<(int32&); FArchive& operator<<(double&); }; struct FMemoryWriter : FArchive { FMemoryWriter(TArray<uint8>&, bool = false); }; struct FMemoryReader : FArchive { explicit FMemoryReader(const TArray<uint8>&, bool = false); };
#include "Slate.h"
