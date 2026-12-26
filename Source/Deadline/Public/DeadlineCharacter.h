#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DeadlineCharacter.generated.h"
class UCameraComponent;
class UDeadlineInstrument;

UCLASS()
class DEADLINE_API ADeadlineCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ADeadlineCharacter();
    void Tick(float DeltaSeconds) override;
    void Move(FVector2D RightForward);
    void SetRunning(bool bRun);
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UDeadlineInstrument> Instrument;
private:
    FVector RestEye = FVector::ZeroVector;
    double Stride = 0;
    bool bRunning = false;
    void BeginPlay() override;
};
