#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DeadlineInstrument.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

UCLASS(ClassGroup=Deadline)
class DEADLINE_API UDeadlineInstrument : public UActorComponent
{
    GENERATED_BODY()
public:
    UDeadlineInstrument();
    void BeginPlay() override;
    void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    void SetOptical(bool bEnabled);
    void AdjustZoom(float Steps);
    void AdjustFocus(float Steps);
    void PlaceMarker();
    bool Launch();
    float LensAlpha = 0;
    float Magnification = 3;
    float FocusSp = 100;
    FRotator Sway = FRotator::ZeroRotator;
private:
    bool bOptical = false;
    float ShownZoom = 3;
    float Kick = 0;
    float KickSpeed = 0;
    // Seconds since the last shot; drives the bolt cycle and muzzle flash.
    float SinceShot = 10;
    double SwayTime = 0;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bolt;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FlashBall;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> FlashLight;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
};

