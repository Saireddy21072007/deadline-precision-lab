#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeadlineTypes.h"
#include "DeadlineAudio.generated.h"

class UAudioComponent;
class USoundWave;
class USoundAttenuation;

UCLASS()
class DEADLINE_API ADeadlineAudio : public AActor
{
    GENERATED_BODY()
public:
    ADeadlineAudio();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    void Play(FName Cue, EDeadlineBus Bus, TOptional<FVector> Source = {}, int32 Variants = 1, float Later = 0);
    void Mix(const dl::WeatherState& Weather, double WindSpeed, bool bMenu);
    void ResetSession();
private:
    USoundWave* Resolve(FName Cue);
    TMap<FName, int32> LastVariant;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<USoundWave>> Waves;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<UAudioComponent>> LayerVoices;
    TArray<FTimerHandle> Pending;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Attenuation;
    float BirdWait = 6;
};

