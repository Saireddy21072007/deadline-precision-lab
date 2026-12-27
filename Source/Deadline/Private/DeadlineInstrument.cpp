#include "DeadlineInstrument.h"
#include "DeadlineAssets.h"
#include "DeadlineAudio.h"
#include "DeadlineCharacter.h"
#include "DeadlineFlow.h"
#include "DeadlineLoad.h"
#include "DeadlineSettings.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"

namespace DeadlineRifle
{
    // Seconds. Bolt: wait, lift, draw back, close, turn down.
    constexpr float Lift = 0.15f;
    constexpr float Draw = 0.35f;
    constexpr float Close = 0.60f;
    constexpr float Lock = 0.85f;
    constexpr float Ready = 1.10f;
    constexpr float FlashTime = 0.05f;
    // uu in body space.
    static const FVector BoltHome(-2, 0, 5.5);
    static const FVector Muzzle(81, 0, 5.5);
}

UDeadlineInstrument::UDeadlineInstrument()
{
    PrimaryComponentTick.bCanEverTick = true;
    // After input and movement, before the camera manager reads the view.
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UDeadlineInstrument::BeginPlay()
{
    Super::BeginPlay();
    ADeadlineCharacter* Owner = Cast<ADeadlineCharacter>(GetOwner());
    if (!Owner || !Owner->Camera) return;
    Body = DeadlinePrivate::AddMesh(Owner, Owner->Camera, DeadlineAssets::SM_Instrument_Body);
    Bolt = DeadlinePrivate::AddMesh(Owner, Body, DeadlineAssets::SM_Instrument_Bolt);
    UStaticMeshComponent* Lens = DeadlinePrivate::AddMesh(Owner, Body, DeadlineAssets::SM_Instrument_Lens);
    for (UStaticMeshComponent* Part : {Body.Get(), Bolt.Get(), Lens})
    {
        if (!Part) continue;
        Part->SetCastShadow(false);
        Parts.Add(Part);
    }
    if (!Body) return;

    FlashLight = NewObject<UPointLightComponent>(Owner);
    FlashLight->SetupAttachment(Body);
    FlashLight->SetRelativeLocation(DeadlineRifle::Muzzle);
    FlashLight->SetIntensity(4000);
    FlashLight->SetAttenuationRadius(600);
    FlashLight->SetLightColor(FLinearColor(1.f, 0.6f, 0.25f));
    FlashLight->SetCastShadows(false);
    FlashLight->SetVisibility(false);
    FlashLight->RegisterComponent();

    UMaterialInterface* Glow = DeadlinePrivate::LoadOptional<UMaterialInterface>(DeadlineAssets::M_Glint);
    FlashBall = Glow ? DeadlinePrivate::AddMesh(Owner, Body, DeadlinePrivate::EngineSphere) : nullptr;
    if (FlashBall)
    {
        UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Glow, this);
        Instance->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 0.55f, 0.18f));
        Instance->SetScalarParameterValue(TEXT("Intensity"), 30);
        FlashBall->SetMaterial(0, Instance);
        FlashBall->SetRelativeLocation(DeadlineRifle::Muzzle + FVector(3, 0, 0));
        FlashBall->SetRelativeScale3D(FVector(0.14, 0.05, 0.05));
        FlashBall->SetCastShadow(false);
        FlashBall->SetVisibility(false);
    }
}

void UDeadlineInstrument::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    ADeadlineCharacter* Owner = Cast<ADeadlineCharacter>(GetOwner());
    if (!Owner || !Owner->Camera) return;
    const ADeadlineFlow* Flow = GetWorld()->GetAuthGameMode<ADeadlineFlow>();
    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    const bool bPaused = Flow && Flow->bPaused;
    const float Step = bPaused ? 0.f : FMath::Min(DeltaTime, 0.05f);

    LensAlpha = FMath::FInterpConstantTo(LensAlpha, bOptical ? 1.f : 0.f, Step, 5.f);
    ShownZoom = FMath::FInterpTo(ShownZoom, Magnification, Step, 12.f);
    const float Blend = FMath::SmoothStep(0.f, 1.f, LensAlpha);
    Owner->Camera->SetFieldOfView(FMath::Lerp(60.f, static_cast<float>(dl::lab::ViewAngle(ShownZoom)), Blend));

    // Slightly under-damped spring: a sharp rise, then a short settle.
    KickSpeed += (-220.f * Kick - 22.f * KickSpeed) * Step;
    Kick += KickSpeed * Step;
    SinceShot = FMath::Min(SinceShot + Step, 10.f);

    const bool bStill = Settings && Settings->bReducedMotion;
    SwayTime += Step;
    Sway = FRotator::ZeroRotator;
    if (!bStill)
    {
        double Amount = 0.18;
        if (Owner->GetVelocity().Size2D() < 10) Amount *= 0.45;
        if (bOptical) Amount *= 0.35;
        Sway.Pitch = dl::Noise1(SwayTime * 0.8, 11) * Amount;
        Sway.Yaw = dl::Noise1(SwayTime * 0.6, 23) * Amount;
    }
    if (const AController* Controller = Owner->GetController())
    {
        FRotator View = Controller->GetControlRotation() + Sway;
        // The view lifts briefly with the muzzle and returns, so the aim is not lost.
        if (!bStill) View.Pitch += Kick * 0.12f;
        Owner->Camera->SetWorldRotation(View);
    }

    if (!Body) return;
    const bool bShown = (!Flow || Flow->Phase != EDeadlinePhase::Menu) && LensAlpha < 0.2f;  // a zoomed view would blow it up
    for (UStaticMeshComponent* Part : Parts)
    {
        if (Part) Part->SetVisibility(bShown);
    }
    // uu in camera space. The scope axis sits 12.5 above the body origin.
    FVector Location = FMath::Lerp(FVector(48, 20, -26), FVector(40, 0, -12.5), static_cast<double>(Blend));
    Location.X -= Kick;
    FRotator Rotation = FMath::Lerp(FRotator(1, -3, 0), FRotator::ZeroRotator, Blend);
    Rotation.Pitch += Kick * 0.6f;
    Body->SetRelativeLocationAndRotation(Location, Rotation);

    if (Bolt)
    {
        using namespace DeadlineRifle;
        const float Turn = FMath::SmoothStep(Lift, Draw, SinceShot) - FMath::SmoothStep(Lock, Ready, SinceShot);
        const float Travel = FMath::SmoothStep(Draw, Close, SinceShot) - FMath::SmoothStep(Close, Lock, SinceShot);
        // Negative roll raises a handle on the right-hand side.
        Bolt->SetRelativeLocationAndRotation(BoltHome - FVector(10 * Travel, 0, 0), FRotator(0, 0, -60 * Turn));
    }
    const bool bFlash = SinceShot < DeadlineRifle::FlashTime && bShown;
    if (FlashLight) FlashLight->SetVisibility(SinceShot < DeadlineRifle::FlashTime && !bStill);
    if (FlashBall) FlashBall->SetVisibility(bFlash);
}

void UDeadlineInstrument::SetOptical(bool bEnabled)
{
    if (bOptical == bEnabled) return;
    bOptical = bEnabled;
    ADeadlineFlow* Flow = GetWorld() ? GetWorld()->GetAuthGameMode<ADeadlineFlow>() : nullptr;
    if (Flow && Flow->Audio)
    {
        Flow->Audio->Play(bEnabled ? FName(TEXT("OpticIn")) : FName(TEXT("OpticOut")), EDeadlineBus::Gameplay);
        if (bEnabled) Flow->Audio->Play(TEXT("Cloth"), EDeadlineBus::Gameplay, {}, 2);
    }
}

void UDeadlineInstrument::AdjustZoom(float Steps)
{
    const float Next = FMath::Clamp(Magnification + Steps, 1.f, 16.f);
    if (Next == Magnification) return;
    Magnification = Next;
    ADeadlineFlow* Flow = GetWorld() ? GetWorld()->GetAuthGameMode<ADeadlineFlow>() : nullptr;
    if (Flow && Flow->Audio) Flow->Audio->Play(TEXT("ZoomTick"), EDeadlineBus::Gameplay);
}

void UDeadlineInstrument::AdjustFocus(float Steps)
{
    // Proportional steps cover near and far ranges equally well.
    FocusSp = FMath::Clamp(FocusSp * FMath::Exp(Steps * 0.04f), 20.f, 1000.f);
}

void UDeadlineInstrument::PlaceMarker()
{
    ADeadlineFlow* Flow = GetWorld() ? GetWorld()->GetAuthGameMode<ADeadlineFlow>() : nullptr;
    const ADeadlineCharacter* Owner = Cast<ADeadlineCharacter>(GetOwner());
    if (!Flow || Flow->bPaused || Flow->Phase != EDeadlinePhase::Ready || !Owner || !Owner->Camera) return;

    const dl::Vec3 Eye = Deadline::Spans(Owner->Camera->GetComponentLocation());
    const FVector Forward = Owner->Camera->GetForwardVector();
    const dl::Vec3 Sight{Forward.X, Forward.Y, Forward.Z};
    const dl::TargetFace& Face = Flow->ActiveTarget().Face;
    const dl::Vec3 Normal = Face.Normal();
    const dl::Vec3 Centre = Face.CenterAt(Flow->Clock);
    const double Approach = Sight.Dot(Normal);
    if (FMath::Abs(Approach) < 1e-6) return;
    const double Distance = (Centre - Eye).Dot(Normal) / Approach;
    if (Distance <= 0) return;
    const dl::Vec3 Relative = Eye + Sight * Distance - Centre;
    Flow->Marker = dl::FacePoint{Relative.Dot(Face.Right), Relative.Dot(Face.Up)};
    if (Flow->Audio) Flow->Audio->Play(TEXT("UI_Click"), EDeadlineBus::Interface);
}

bool UDeadlineInstrument::Launch()
{
    ADeadlineFlow* Flow = GetWorld() ? GetWorld()->GetAuthGameMode<ADeadlineFlow>() : nullptr;
    const ADeadlineCharacter* Owner = Cast<ADeadlineCharacter>(GetOwner());
    if (!Flow || Flow->bPaused || Flow->Phase != EDeadlinePhase::Ready || !Owner || !Owner->Camera) return false;
    if (SinceShot < DeadlineRifle::Ready) return false;  // the bolt is still cycling

    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    const FVector Forward = Owner->Camera->GetForwardVector();
    if (!Flow->Launch(Deadline::Spans(Owner->Camera->GetComponentLocation()), {Forward.X, Forward.Y, Forward.Z},
        FocusSp, Settings && Settings->bArcAssist))
    {
        // Arc Assist could not reach the focused distance.
        if (Flow->Audio) Flow->Audio->Play(TEXT("UI_Back"), EDeadlineBus::Interface);
        return false;
    }
    if (Flow->Audio) Flow->Audio->Play(TEXT("Bolt"), EDeadlineBus::Gameplay, {}, 2);
    KickSpeed += (Settings && Settings->bReducedMotion) ? 40.f : 160.f;
    SinceShot = 0;
    return true;
}
