#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "DeadlineController.generated.h"
class UDeadlineUI;
class UInputMappingContext;
class UInputAction;

UCLASS()
class DEADLINE_API ADeadlineController : public APlayerController
{
    GENERATED_BODY()
public:
    void BeginPlay() override;
    void SetupInputComponent() override;
    void PlayerTick(float DeltaTime) override;
    void RebuildMappings();
    bool Remap(FName Slot, FKey Key);
    static const TMap<FName, FKey>& DefaultBindings();
    UPROPERTY(Transient) TObjectPtr<UDeadlineUI> UI;
    bool bUsingGamepad = false;
private:
    void HandleInput(const FInputActionValue& Value, FName Slot, bool bReleased);
    void ReleaseHeld();
    FKey BoundKey(FName Slot) const;
    int32 CursorState = -1;
    // Slots currently held, so releasing the keyboard key does not cancel a held trigger.
    TSet<FName> Held;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Context;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<UInputAction>> Actions;
};
