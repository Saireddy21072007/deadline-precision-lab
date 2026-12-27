#include "DeadlineEnvironment.h"
#include "DeadlineAssets.h"
#include "DeadlineAudio.h"
#include "DeadlineFlow.h"
#include "DeadlineLoad.h"
#include "DeadlineSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace DeadlineSky
{
    constexpr int32 RainCount = 1400;
    constexpr int32 DustCount = 150;
    constexpr int32 LeafCount = 80;
    constexpr double StormSlot = 11;  // seconds

    static double Wrap(double Value, double Size)
    {
        const double R = FMath::Fmod(Value, Size);
        return R < 0 ? R + Size : R;
    }

    // Pooled particles in a box that follows the camera. Positions wrap in world space,
    // so walking does not drag them along.
    static void Scatter(UInstancedStaticMeshComponent* Pool, int32 Total, int32 Active, uint32 Seed, double Time,
        const FVector& Eye, const FVector& Box, const FVector& Travel, const FVector& Scale, double Tumble, const FQuat& Lean)
    {
        if (!Pool || Pool->GetInstanceCount() != Total) return;
        Pool->SetVisibility(Active > 0);
        if (Active <= 0) return;
        TArray<FTransform> Transforms;
        Transforms.Reserve(Total);
        for (int32 Index = 0; Index < Total; ++Index)
        {
            const FVector Home(dl::HashUnit(Index, Seed) * Box.X, dl::HashUnit(Index, Seed + 1) * Box.Y, dl::HashUnit(Index, Seed + 2) * Box.Z);
            const FVector Moved = Home + Travel - Eye;
            const FVector At = Eye + FVector(Wrap(Moved.X, Box.X), Wrap(Moved.Y, Box.Y), Wrap(Moved.Z, Box.Z)) - Box * 0.5;
            FQuat Turn = Lean;
            if (Tumble > 0) Turn = FQuat(FVector(1, 1, 0.3).GetSafeNormal(), Time * Tumble + Index) * Lean;
            Transforms.Emplace(Turn, At, Index < Active ? Scale : FVector::ZeroVector);
        }
        Pool->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
    }
}

ADeadlineEnvironment::ADeadlineEnvironment()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(RootComponent);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->bAtmosphereSunLight = true;
    Sun->ContactShadowLength = 0.03f;  // grounds stones, stands and grass

    Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
    Sky->SetupAttachment(RootComponent);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->bLowerHemisphereIsBlack = true;  // replaced by light bounced off the meadow
    Sky->LowerHemisphereColor = FLinearColor(0.16f, 0.17f, 0.10f);

    Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
    Atmosphere->SetupAttachment(RootComponent);
    Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
    Clouds->SetupAttachment(RootComponent);
    Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
    Fog->SetupAttachment(RootComponent);

    Exposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure"));
    Exposure->SetupAttachment(RootComponent);
    Exposure->bUnbound = true;
    FPostProcessSettings& Post = Exposure->Settings;
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = AEM_Histogram;
    Post.bOverride_AutoExposureMinBrightness = true;
    Post.AutoExposureMinBrightness = 0.5f;
    Post.bOverride_AutoExposureMaxBrightness = true;
    Post.AutoExposureMaxBrightness = 1.6f;
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = 0.1f;  // keeps sunlit stone and grass below white
    Post.bOverride_ColorSaturation = true;
    Post.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1);
    Post.bOverride_ColorContrast = true;
    Post.ColorContrast = FVector4(1.02, 1.02, 1.02, 1);
    Post.bOverride_BloomIntensity = true;
    Post.BloomIntensity = 0.45f;
    Post.bOverride_VignetteIntensity = true;
    Post.VignetteIntensity = 0.25f;
    Post.bOverride_AmbientOcclusionIntensity = true;
    Post.AmbientOcclusionIntensity = 0.7f;
    Post.bOverride_AmbientOcclusionRadius = true;
    Post.AmbientOcclusionRadius = 140;
    Post.bOverride_MotionBlurAmount = true;
    Post.MotionBlurAmount = 0;

    Rain = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rain"));
    Dust = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Dust"));
    Leaves = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Leaves"));
    for (UInstancedStaticMeshComponent* Pool : {Rain.Get(), Dust.Get(), Leaves.Get()})
    {
        Pool->SetupAttachment(RootComponent);
        Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Pool->SetCastShadow(false);
        Pool->SetVisibility(false);
    }
}

void ADeadlineEnvironment::BeginPlay()
{
    Super::BeginPlay();
    if (UMaterialInterface* CloudMaterial = DeadlinePrivate::LoadOptional<UMaterialInterface>(
        TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
    {
        Clouds->SetMaterial(CloudMaterial);
    }
    WindCollection = DeadlinePrivate::LoadOptional<UMaterialParameterCollection>(DeadlineAssets::MPC_Wind);

    auto Fill = [](UInstancedStaticMeshComponent* Pool, const TCHAR* Path, int32 Count)
    {
        UStaticMesh* Mesh = DeadlinePrivate::LoadOptional<UStaticMesh>(Path);
        if (!Mesh) return;
        Pool->SetStaticMesh(Mesh);
        for (int32 Index = 0; Index < Count; ++Index) Pool->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    };
    Fill(Rain, DeadlineAssets::SM_RainStreak, DeadlineSky::RainCount);
    Fill(Dust, DeadlinePrivate::EngineSphere, DeadlineSky::DustCount);
    Fill(Leaves, DeadlineAssets::SM_Leaf, DeadlineSky::LeafCount);

    if (!WeatherOverride.IsNull())
    {
        if (UNiagaraSystem* System = WeatherOverride.LoadSynchronous())
        {
            OverrideFX = NewObject<UNiagaraComponent>(this);
            OverrideFX->SetAsset(System);
            OverrideFX->SetupAttachment(RootComponent);
            OverrideFX->RegisterComponent();
            OverrideFX->Activate();
        }
    }
    SpawnMasts();
}

void ADeadlineEnvironment::SpawnMasts()
{
    UWorld* World = GetWorld();
    Masts.Reset();
    for (TActorIterator<ADeadlineWindMast> It(World); It; ++It) Masts.Add(*It);
    if (Masts.Num() > 0) return;

    // Matches the wind mast props written by make_terrain.py (metres).
    const FVector2D Spots[] = {{9, 8}, {150, 34}, {300, -30}, {480, 26}};
    for (const FVector2D& Spot : Spots)
    {
        FVector At(Spot.X * 100, Spot.Y * 100, 0);
        FHitResult Hit;
        if (World->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 100000), At - FVector(0, 0, 100000), ECC_Visibility))
        {
            At = Hit.ImpactPoint;
        }
        if (ADeadlineWindMast* Mast = World->SpawnActor<ADeadlineWindMast>(At, FRotator::ZeroRotator)) Masts.Add(Mast);
    }
}

void ADeadlineEnvironment::Present(double Time, double Hour, const dl::WeatherState& Weather, const dl::WindField& Wind)
{
    UpdateStorm(Time, Weather);
    UpdateLighting(Hour, Weather);

    FVector Eye = FVector::ZeroVector;
    const APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (Player && Player->PlayerCameraManager) Eye = Player->PlayerCameraManager->GetCameraLocation();
    const dl::Vec3 Air = Wind.Sample(Deadline::Spans(Eye), Time);
    const FVector AirVelocity(Air.X, Air.Y, Air.Z);

    if (WindCollection)
    {
        UKismetMaterialLibrary::SetVectorParameterValue(this, WindCollection, TEXT("WindVector"), FLinearColor(Air.X, Air.Y, Air.Z, 0));
        UKismetMaterialLibrary::SetScalarParameterValue(this, WindCollection, TEXT("SimTime"), static_cast<float>(Time));
    }
    UpdateParticles(Time, Weather, AirVelocity);
    for (ADeadlineWindMast* Mast : Masts)
    {
        if (IsValid(Mast)) Mast->Present(Time, Wind);
    }
    LastTime = Time;
}

void ADeadlineEnvironment::UpdateStorm(double Time, const dl::WeatherState& Weather)
{
    Flash = 0;
    if (Weather.Rain < 0.7 || Time < 0) return;
    const int64 Slot = static_cast<int64>(Time / DeadlineSky::StormSlot);
    if (dl::HashUnit(Slot, 71) > 0.6) return;
    const double Strike = Slot * DeadlineSky::StormSlot + 1 + dl::HashUnit(Slot, 72) * 8;
    const double Age = Time - Strike;
    // Two quick pulses.
    if (Age >= 0 && Age < 0.3) Flash = static_cast<float>(Age < 0.08 || Age > 0.16 ? 1 - Age / 0.3 : 0.2);

    if (LastTime < Strike && Time >= Strike && Time - LastTime < 0.5)
    {
        ADeadlineFlow* Game = GetWorld()->GetAuthGameMode<ADeadlineFlow>();
        const APlayerController* Player = GetWorld()->GetFirstPlayerController();
        if (!Game || !Game->Audio || !Player || !Player->PlayerCameraManager) return;
        const double Angle = dl::HashUnit(Slot, 73) * 2 * dl::Pi;
        const double Range = (400 + dl::HashUnit(Slot, 74) * 900) * 100;
        const FVector At = Player->PlayerCameraManager->GetCameraLocation()
            + FVector(FMath::Cos(Angle) * Range, FMath::Sin(Angle) * Range, 3000);
        Game->Audio->Play(TEXT("Thunder"), EDeadlineBus::Environment, At, 2);
    }
}

void ADeadlineEnvironment::UpdateLighting(double Hour, const dl::WeatherState& Weather)
{
    const double Elevation = FMath::Sin((Hour - 5.5) / 13.5 * dl::Pi) * 62;  // sunrise 5:30, sunset 19:00
    const bool bDay = Elevation > 0;
    const float Cover = static_cast<float>(FMath::Clamp(Weather.CloudCover, 0.0, 1.0));
    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    const float Pulse = Flash * (Settings && Settings->bReducedMotion ? 0.25f : 1.f);

    // The range faces away from the sun, as real ranges do, so the shooter sees lit target faces.
    // Keep the light slightly above the horizon so shadows stay stable at dawn and dusk.
    const double Pitch = bDay ? -FMath::Max(Elevation, 2.0) : -35.0;
    Sun->SetWorldRotation(FRotator(Pitch, bDay ? -95 + (Hour - 6) * 14 : 38, 0));
    const float Daylight = static_cast<float>(FMath::Clamp(Elevation / 12, 0.0, 1.0));
    const float Warmth = static_cast<float>(FMath::Clamp(Elevation / 28, 0.0, 1.0));
    const FLinearColor Colour = bDay
        ? FMath::Lerp(FLinearColor(1.f, 0.70f, 0.48f), FLinearColor(1.f, 0.96f, 0.9f), Warmth)
        : FLinearColor(0.45f, 0.58f, 0.95f);
    const float Base = bDay ? FMath::Lerp(4.f, 6.f, Daylight) : 2.2f;
    Sun->SetLightColor(Colour);
    Sun->SetIntensity(Base * (1.f - 0.75f * Cover) + Pulse * 12.f);
    Sky->SetIntensity((bDay ? FMath::Lerp(2.4f, 1.1f, Warmth) : 3.f) + Pulse * 3.f);

    // Light haze in clear air; the squared term thickens real fog without greying out the valley otherwise.
    const float Density = static_cast<float>(FMath::Clamp(
        2.0 / FMath::Max(Weather.Visibility, 1.0) + 0.1 * Weather.FogDensity * Weather.FogDensity, 0.0008, 0.12));
    Fog->SetFogDensity(Density);
    Fog->SetFogHeightFalloff(0.03f);
    const float Grey = bDay ? FMath::Lerp(0.08f, 0.45f, Daylight) : 0.03f;
    Fog->SetFogInscatteringColor(FLinearColor(Grey * 0.85f, Grey * 0.95f, Grey * 1.1f));
    Fog->SetVolumetricFog(Weather.FogDensity > 0.25);
    Clouds->SetVisibility(Cover > 0.02f);

    // Sky capture is expensive: only after a visible change, and at most twice a second.
    const double Now = GetWorld()->GetRealTimeSeconds();
    if (Now >= CaptureReadyAt && (FMath::Abs(Hour - CapturedHour) > 0.25 || FMath::Abs(Cover - CapturedCover) > 0.1))
    {
        CapturedHour = Hour;
        CapturedCover = Cover;
        CaptureReadyAt = Now + 0.5;
        Sky->SetLowerHemisphereColor(FLinearColor(0.16f, 0.17f, 0.10f) * Colour * FMath::Lerp(bDay ? 0.35f : 0.06f, 1.f, Daylight) * (1.f - 0.6f * Cover));
        Sky->RecaptureSky();
    }
}

void ADeadlineEnvironment::UpdateParticles(double Time, const dl::WeatherState& Weather, FVector Air)
{
    // Integrate drift so changing wind bends paths without teleporting particles.
    Drift += Air * 100 * FMath::Clamp(Time - LastTime, -0.5, 0.5);

    FVector Eye = FVector::ZeroVector;
    const APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (Player && Player->PlayerCameraManager) Eye = Player->PlayerCameraManager->GetCameraLocation();

    if (OverrideFX)
    {
        OverrideFX->SetWorldLocation(Eye);
        Rain->SetVisibility(false);
        Dust->SetVisibility(false);
        Leaves->SetVisibility(false);
        return;
    }

    const double Speed = Air.Size();
    const double Wet = FMath::Clamp(Weather.Rain, 0.0, 1.0);
    const FVector Fall(0, 0, -1400);
    const FVector Velocity = Air * 100 + Fall;
    DeadlineSky::Scatter(Rain, DeadlineSky::RainCount, FMath::RoundToInt(static_cast<float>(Wet * DeadlineSky::RainCount)), 101, Time,
        Eye, FVector(1500, 1500, 1000), Drift + Fall * Time, FVector(1.6, 1.6, 1.3), 0,
        FQuat::FindBetweenNormals(FVector::UpVector, -Velocity.GetSafeNormal()));

    const double Dusty = FMath::Clamp((Speed - 2.5) / 5, 0.0, 1.0) * (1 - Wet);
    DeadlineSky::Scatter(Dust, DeadlineSky::DustCount, FMath::RoundToInt(static_cast<float>(Dusty * DeadlineSky::DustCount)), 201, Time,
        Eye, FVector(2200, 2200, 500), Drift, FVector(0.012), 0, FQuat::Identity);

    const double Blown = FMath::Clamp((Speed - 1.5) / 7, 0.0, 1.0) * (1 - 0.5 * Wet);
    DeadlineSky::Scatter(Leaves, DeadlineSky::LeafCount, FMath::RoundToInt(static_cast<float>(Blown * DeadlineSky::LeafCount)), 301, Time,
        Eye, FVector(3000, 3000, 700), Drift + FVector(0, 0, -70) * Time, FVector(0.35), 2.5, FQuat::Identity);
}

ADeadlineWindMast::ADeadlineWindMast()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Pole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pole"));
    Flag = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flag"));
    Vane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Vane"));
    Cups = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cups"));
    for (UStaticMeshComponent* Part : {Pole.Get(), Flag.Get(), Vane.Get(), Cups.Get()})
    {
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    // uu relative to the foot of the 5 m mast.
    Flag->SetRelativeLocation(FVector(0, 0, 395));
    Vane->SetRelativeLocation(FVector(0, -42, 472));
    Cups->SetRelativeLocation(FVector(0, 42, 472));

    Display = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Display"));
    Display->SetupAttachment(RootComponent);
    Display->SetRelativeLocationAndRotation(FVector(-10, 0, 185), FRotator(0, 180, 0));
    Display->SetHorizontalAlignment(EHTA_Center);
    Display->SetWorldSize(16);
    Display->SetTextRenderColor(FColor(90, 230, 255));
}

void ADeadlineWindMast::BeginPlay()
{
    Super::BeginPlay();
    Pole->SetStaticMesh(DeadlinePrivate::LoadOptional<UStaticMesh>(DeadlineAssets::SM_WindMast));
    Flag->SetStaticMesh(DeadlinePrivate::LoadOptional<UStaticMesh>(DeadlineAssets::SM_Flag));
    Vane->SetStaticMesh(DeadlinePrivate::LoadOptional<UStaticMesh>(DeadlineAssets::SM_WindVane));
    Cups->SetStaticMesh(DeadlinePrivate::LoadOptional<UStaticMesh>(DeadlineAssets::SM_AnemometerCups));
}

void ADeadlineWindMast::Present(double Time, const dl::WindField& Wind)
{
    const dl::Vec3 Air = Wind.Sample(Deadline::Spans(GetActorLocation()) + dl::Vec3{0, 0, 4.5}, Time);
    const double Speed = FMath::Sqrt(Air.X * Air.X + Air.Y * Air.Y);
    const double Heading = FMath::RadiansToDegrees(FMath::Atan2(Air.Y, Air.X));

    CupAngle = FMath::Fmod(CupAngle + Speed * 110 * FMath::Clamp(Time - LastTime, -0.5, 0.5), 360.0);
    LastTime = Time;

    Vane->SetWorldRotation(FRotator(0, Heading, 0));
    Cups->SetWorldRotation(FRotator(0, CupAngle, 0));
    // The flag hangs in still air and lifts toward level as the wind rises, with a small ripple.
    const double Lift = FMath::Clamp(Speed / 8, 0.0, 1.0);
    const double Ripple = FMath::Sin(Time * (3 + Speed)) * 5 * Lift;
    Flag->SetWorldRotation(FRotator(-75 * (1 - Lift) + Ripple * 0.5, Heading + Ripple, 0));
    Display->SetText(FText::FromString(FString::Printf(TEXT("%.1f m/s"), Speed)));
}
