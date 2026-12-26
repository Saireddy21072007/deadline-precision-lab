#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeadlineTypes.h"
#include "DeadlineEnvironment.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

class UNiagaraSystem;
class UInstancedStaticMeshComponent;

UCLASS()
class DEADLINE_API ADeadlineEnvironment : public AActor
{
    GENERATED_BODY()
public:
    ADeadlineEnvironment();
    void BeginPlay() override;
    void Present(double Time, double Hour, const dl::WeatherState& Weather, const dl::WindField& Wind);
    UPROPERTY(EditAnywhere, Category="Deadline") TSoftObjectPtr<UNiagaraSystem> WeatherOverride;
private:
    void UpdateLighting(double Hour, const dl::WeatherState& Weather);
    void UpdateStorm(double Time, const dl::WeatherState& Weather);
    void SpawnMasts();
    double LastTime = 0;
    double CapturedHour = -100;
    double CapturedCover = -1;
    double CaptureReadyAt = 0;
    float Flash = 0;
    FVector Drift = FVector::ZeroVector;
    void UpdateParticles(double Time, const dl::WeatherState& Weather, FVector Air);
    UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<class USkyLightComponent> Sky;
    UPROPERTY() TObjectPtr<class USkyAtmosphereComponent> Atmosphere;
    UPROPERTY() TObjectPtr<class UVolumetricCloudComponent> Clouds;
    UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Fog;
    UPROPERTY() TObjectPtr<class UPostProcessComponent> Exposure;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rain;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Dust;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Leaves;
    UPROPERTY(Transient) TObjectPtr<class UNiagaraComponent> OverrideFX;
    UPROPERTY(Transient) TObjectPtr<class UMaterialParameterCollection> WindCollection;
    UPROPERTY(Transient) TArray<TObjectPtr<class ADeadlineWindMast>> Masts;
};

UCLASS()
class DEADLINE_API ADeadlineWindMast : public AActor
{
    GENERATED_BODY()
public:
    ADeadlineWindMast();
    void Present(double Time, const dl::WindField& Wind);
private:
    double LastTime = 0;
    double CupAngle = 0;
    void BeginPlay() override;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Pole;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Flag;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Vane;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Cups;
    UPROPERTY() TObjectPtr<class UTextRenderComponent> Display;
};

