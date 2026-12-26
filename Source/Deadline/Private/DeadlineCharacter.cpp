#include "DeadlineCharacter.h"
#include "DeadlineAudio.h"
#include "DeadlineFlow.h"
#include "DeadlineInstrument.h"
#include "DeadlineSettings.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace DeadlineGait
{
    // uu per second and uu per footfall.
    constexpr float Walk = 200;
    constexpr float Run = 450;
    constexpr double WalkStep = 85;
    constexpr double RunStep = 120;
}

ADeadlineCharacter::ADeadlineCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(34, 90);
    RestEye = FVector(0, 0, 80);

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(GetCapsuleComponent());
    Camera->SetRelativeLocation(RestEye);
    Camera->SetFieldOfView(60);
    // The instrument writes the camera rotation so that sway and the launch ray stay identical.
    Camera->bUsePawnControlRotation = false;

    Instrument = CreateDefaultSubobject<UDeadlineInstrument>(TEXT("Instrument"));
    GetCharacterMovement()->MaxWalkSpeed = DeadlineGait::Walk;
}

void ADeadlineCharacter::BeginPlay()
{
    Super::BeginPlay();
    // Before content import there is no ground; hover instead of falling forever.
    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    const FVector From = GetActorLocation();
    if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(0, 0, 100000), ECC_Visibility, Params))
    {
        GetCharacterMovement()->GravityScale = 0;
        GetCharacterMovement()->SetMovementMode(MOVE_Flying);
    }
}

void ADeadlineCharacter::Move(FVector2D RightForward)
{
    const FRotationMatrix Yaw(FRotator(0, GetControlRotation().Yaw, 0));
    AddMovementInput(Yaw.GetUnitAxis(EAxis::X), RightForward.Y);
    AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), RightForward.X);
}

void ADeadlineCharacter::SetRunning(bool bRun)
{
    if (bRunning == bRun) return;
    bRunning = bRun;
    GetCharacterMovement()->MaxWalkSpeed = bRun ? DeadlineGait::Run : DeadlineGait::Walk;
}

void ADeadlineCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ADeadlineFlow* Flow = GetWorld()->GetAuthGameMode<ADeadlineFlow>();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    const bool bFrozen = Flow && (Flow->bPaused || Flow->Phase == EDeadlinePhase::Menu);
    if (bFrozen)
    {
        ConsumeMovementInputVector();
        Movement->StopMovementImmediately();
        return;
    }

    const double Speed = GetVelocity().Size2D();
    double Bob = 0;
    if (Movement->IsMovingOnGround() && Speed > 20)
    {
        const double Length = bRunning ? DeadlineGait::RunStep : DeadlineGait::WalkStep;
        const double Before = FMath::FloorToDouble(Stride);
        Stride += Speed * DeltaSeconds / Length;
        Bob = -FMath::Abs(FMath::Sin(Stride * UE_DOUBLE_PI)) * (bRunning ? 4.0 : 2.5);
        if (FMath::FloorToDouble(Stride) > Before && Flow && Flow->Audio)
        {
            const FHitResult& Floor = Movement->CurrentFloor.HitResult;
            const UPrimitiveComponent* Surface = Floor.GetComponent();
            const bool bRock = Floor.ImpactNormal.Z < 0.85 || (Surface && Surface->GetName().Contains(TEXT("Rock")));
            Flow->Audio->Play(bRock ? FName(TEXT("Step_Rock")) : FName(TEXT("Step_Grass")), EDeadlineBus::Gameplay, {}, 4);
        }
    }

    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    if (Settings && Settings->bReducedMotion) Bob = 0;
    FVector Eye = Camera->GetRelativeLocation();
    Eye.Z = FMath::FInterpTo(Eye.Z, RestEye.Z + Bob, static_cast<double>(DeltaSeconds), 14.0);
    Camera->SetRelativeLocation(Eye);
}
