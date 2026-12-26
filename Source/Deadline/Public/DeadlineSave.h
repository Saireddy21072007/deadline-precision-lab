#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DeadlineTypes.h"
#include "DeadlineSave.generated.h"

UCLASS()
class DEADLINE_API UDeadlineSave : public USaveGame
{
    GENERATED_BODY()
public:
    static UDeadlineSave* Load();
    bool Store();
    dl::Progress Progress;
    UPROPERTY(SaveGame) TArray<FDeadlineHistory> History;
    bool bSaveFailed = false;
private:
    void Encode();
    bool Decode(dl::Progress& Out) const;
    UPROPERTY(SaveGame) int32 FormatVersion = 1;
    UPROPERTY(SaveGame) TArray<uint8> ProgressBytes;
    // Set when the slot on disk exists but cannot be read, or was written by a newer build.
    bool bLocked = false;
};
