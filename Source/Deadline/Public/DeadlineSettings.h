#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "DeadlineTypes.h"
#include "DeadlineSettings.generated.h"

UCLASS(Config=GameUserSettings)
class DEADLINE_API UDeadlineSettings : public UGameUserSettings
{
    GENERATED_BODY()
public:
    static UDeadlineSettings* Get();
    void SetToDefaults() override;
    void ApplySettings(bool bCheckForCommandLineOverrides) override;
    float Gain(EDeadlineBus Bus) const;
    UPROPERTY(Config) float Master = 1;
    UPROPERTY(Config) float Environment = 0.8f;
    UPROPERTY(Config) float Gameplay = 1;
    UPROPERTY(Config) float Music = 0.4f;
    UPROPERTY(Config) float Interface = 0.8f;
    UPROPERTY(Config) float Sensitivity = 1;
    UPROPERTY(Config) bool bInvertY = false;
    UPROPERTY(Config) bool bReducedMotion = false;
    UPROPERTY(Config) bool bArcAssist = true;
    UPROPERTY(Config) float TextScale = 1;
    UPROPERTY(Config) FLinearColor ReticleColour = FLinearColor::White;
    UPROPERTY(Config) EDeadlineHud HudMode = EDeadlineHud::Full;
    UPROPERTY(Config) TMap<FName, FKey> Bindings;
protected:
    // Pulls every stored value back into its legal range; config files can be edited by hand.
    void Sanitise();
};
