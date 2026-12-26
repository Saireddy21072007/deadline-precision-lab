#include "DeadlineAudio.h"
#include "DeadlineAssets.h"
#include "DeadlineFlow.h"
#include "DeadlineLoad.h"
#include "DeadlineSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace DeadlineSound
{
    static FVector Listener(const UWorld* World)
    {
        const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
        return Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
    }
}

ADeadlineAudio::ADeadlineAudio()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADeadlineAudio::BeginPlay()
{
    Super::BeginPlay();
    Attenuation = NewObject<USoundAttenuation>(this);
    FSoundAttenuationSettings& Settings = Attenuation->Attenuation;
    Settings.bAttenuate = true;
    Settings.bSpatialize = true;
    Settings.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
    Settings.AttenuationShape = EAttenuationShape::Sphere;
    Settings.AttenuationShapeExtents = FVector(800, 0, 0);
    Settings.FalloffDistance = 150000;
}

USoundWave* ADeadlineAudio::Resolve(FName Cue)
{
    if (const TObjectPtr<USoundWave>* Found = Waves.Find(Cue)) return *Found;
    const FString Asset = TEXT("S_") + Cue.ToString();
    const FString Path = FString(DeadlineAssets::AudioRoot) + Asset + TEXT(".") + Asset;
    USoundWave* Wave = DeadlinePrivate::LoadOptional<USoundWave>(*Path);
    Waves.Add(Cue, Wave);
    return Wave;
}

void ADeadlineAudio::Play(FName Cue, EDeadlineBus Bus, TOptional<FVector> Source, int32 Variants, float Later)
{
    UWorld* World = GetWorld();
    if (!World) return;
    FName Name = Cue;
    if (Variants > 1)
    {
        const int32* Last = LastVariant.Find(Cue);
        int32 Pick = FMath::RandRange(1, Last ? Variants - 1 : Variants);
        if (Last && Pick >= *Last) ++Pick;
        LastVariant.Add(Cue, Pick);
        Name = FName(*FString::Printf(TEXT("%s_%d"), *Cue.ToString(), Pick));
    }
    USoundWave* Wave = Resolve(Name);
    if (!Wave) return;
    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    const float Volume = Settings ? Settings->Gain(Bus) : 1.f;
    if (Volume <= 0) return;

    if (!Source.IsSet())
    {
        UGameplayStatics::PlaySound2D(this, Wave, Volume);
        return;
    }
    const FVector At = Source.GetValue();
    const float Delay = static_cast<float>(FVector::Dist(At, DeadlineSound::Listener(World)) / 100.0 / DeadlinePrivate::SoundSpeed) + Later;
    if (Delay < 0.02f)
    {
        UGameplayStatics::PlaySoundAtLocation(this, Wave, At, FRotator::ZeroRotator, Volume, 1.f, 0.f, Attenuation);
        return;
    }
    TWeakObjectPtr<USoundWave> Weak = Wave;
    FTimerHandle Handle;
    World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Weak, At, Volume]
    {
        if (USoundWave* Ready = Weak.Get())
        {
            UGameplayStatics::PlaySoundAtLocation(this, Ready, At, FRotator::ZeroRotator, Volume, 1.f, 0.f, Attenuation);
        }
    }), Delay, false);
    Pending.Add(Handle);
}

void ADeadlineAudio::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UWorld* World = GetWorld();
    const ADeadlineFlow* Flow = World->GetAuthGameMode<ADeadlineFlow>();
    const bool bPaused = Flow && Flow->bPaused;
    FTimerManager& Timers = World->GetTimerManager();
    for (int32 Index = Pending.Num() - 1; Index >= 0; --Index)
    {
        const FTimerHandle& Handle = Pending[Index];
        if (!Timers.TimerExists(Handle)) Pending.RemoveAt(Index);
        else if (bPaused) Timers.PauseTimer(Handle);
        else Timers.UnPauseTimer(Handle);
    }

    if (!Flow || bPaused) return;
    BirdWait -= DeltaSeconds;
    if (BirdWait > 0) return;
    BirdWait = FMath::FRandRange(4.f, 14.f);
    const bool bFair = Flow->Weather.Rain < 0.05 && Flow->Weather.FogDensity < 0.4;
    if (bFair && Flow->Station.Hour > 5.5 && Flow->Station.Hour < 19)
    {
        const double Angle = FMath::FRandRange(0.f, 2.f * UE_PI);
        const double Range = FMath::FRandRange(1000.f, 3000.f);
        const FVector At = DeadlineSound::Listener(World)
            + FVector(FMath::Cos(Angle) * Range, FMath::Sin(Angle) * Range, FMath::FRandRange(100.f, 600.f));
        Play(TEXT("Bird"), EDeadlineBus::Environment, At, 4);
    }
}

void ADeadlineAudio::Mix(const dl::WeatherState& Weather, double WindSpeed, bool bMenu)
{
    UWorld* World = GetWorld();
    const UDeadlineSettings* Settings = UDeadlineSettings::Get();
    const ADeadlineFlow* Flow = World ? World->GetAuthGameMode<ADeadlineFlow>() : nullptr;
    if (!World) return;
    const double Hour = Flow ? Flow->Station.Hour : 10;
    const float Ambience = (Settings ? Settings->Gain(EDeadlineBus::Environment) : 1.f) * (bMenu ? 0.5f : 1.f);
    const float Music = Settings ? Settings->Gain(EDeadlineBus::Music) : 1.f;
    const double Strong = FMath::Clamp((WindSpeed - 3) / 6, 0.0, 1.0);
    const double Rain = FMath::Clamp(Weather.Rain, 0.0, 1.0);
    const double Night = Hour < 5.5 || Hour > 19 ? 1.0 : 0.25;
    // The stream runs along negative Y; louder as the player nears it.
    const double Stream = FMath::Clamp(1 - FMath::Abs(DeadlineSound::Listener(World).Y + 7800) / 12000, 0.0, 1.0);

    auto Layer = [this, World](FName Cue, double Target)
    {
        TObjectPtr<UAudioComponent>* Found = LayerVoices.Find(Cue);
        UAudioComponent* Component = Found ? Found->Get() : nullptr;
        if (!Component)
        {
            if (Target < 0.005) return;
            USoundWave* Wave = Resolve(Cue);
            if (!Wave) return;
            Wave->bLooping = true;
            Component = NewObject<UAudioComponent>(this);
            Component->bAutoActivate = false;
            Component->bAutoDestroy = false;
            Component->bAllowSpatialization = false;
            Component->SetSound(Wave);
            Component->SetupAttachment(RootComponent);
            Component->RegisterComponent();
            Component->SetVolumeMultiplier(0.001f);
            LayerVoices.Add(Cue, Component);
        }
        const float Volume = FMath::FInterpTo(Component->VolumeMultiplier, static_cast<float>(Target), World->GetDeltaSeconds(), 1.5f);
        // Silent layers are stopped so they do not hold a voice.
        if (Volume < 0.005f && Target < 0.005)
        {
            Component->SetVolumeMultiplier(0.001f);
            if (Component->IsPlaying()) Component->Stop();
            return;
        }
        Component->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
        if (!Component->IsPlaying()) Component->Play();
    };

    Layer(TEXT("WindLow"), Ambience * FMath::Clamp(0.15 + WindSpeed / 9, 0.0, 1.0));
    Layer(TEXT("WindHigh"), Ambience * Strong);
    Layer(TEXT("Leaves"), Ambience * FMath::Clamp(WindSpeed / 10, 0.0, 0.8));
    Layer(TEXT("RainLight"), Ambience * FMath::Clamp(Rain * 2.5, 0.0, 1.0) * (1 - 0.6 * Rain));
    Layer(TEXT("RainHeavy"), Ambience * FMath::Clamp((Rain - 0.35) / 0.65, 0.0, 1.0));
    Layer(TEXT("Stream"), Ambience * Stream * 0.6);
    Layer(TEXT("Insects"), Ambience * Night * FMath::Clamp(1 - Rain * 4, 0.0, 1.0) * 0.5);
    Layer(TEXT("MusicMenu"), bMenu ? Music : 0.0);
}

void ADeadlineAudio::ResetSession()
{
    if (UWorld* World = GetWorld())
    {
        for (FTimerHandle& Handle : Pending) World->GetTimerManager().ClearTimer(Handle);
    }
    Pending.Reset();
}
