#include "DeadlineSave.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/UObjectGlobals.h"

namespace
{
const TCHAR* const SlotName = TEXT("Deadline_Profile");
constexpr int32 UserIndex = 0;
constexpr int32 MaxHistory = 100;
constexpr int32 MaxIdBytes = 128;
constexpr int32 MaxEntries = 1024;
constexpr int32 MaxStoredBytes = 1 << 20;
constexpr int32 MaxScore = 1000;
constexpr int32 MaxCount = 100000000;

bool ValidId(const std::string& Id)
{
    if (Id.empty() || Id.size() > static_cast<size_t>(MaxIdBytes)) return false;
    for (const char C : Id)
        if (static_cast<unsigned char>(C) < 0x20) return false;
    // UTF-8 that survives a round trip through TCHAR is well formed; overlong and truncated forms do not.
    const FUTF8ToTCHAR Wide(Id.data(), static_cast<int32>(Id.size()));
    const FTCHARToUTF8 Back(Wide.Get(), Wide.Length());
    return Back.Length() == static_cast<int32>(Id.size()) && FMemory::Memcmp(Back.Get(), Id.data(), Id.size()) == 0;
}

double Bounded(double Value, double Hi) { return std::isfinite(Value) ? FMath::Clamp(Value, 0.0, Hi) : 0.0; }
}

UDeadlineSave* UDeadlineSave::Load()
{
    UDeadlineSave* Out = nullptr;
    bool bUnusable = false;
    if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
    {
        UDeadlineSave* Loaded = Cast<UDeadlineSave>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex));
        dl::Progress Decoded;
        if (Loaded && Loaded->FormatVersion == 1 && Loaded->Decode(Decoded))
        {
            Loaded->Progress = MoveTemp(Decoded);
            Loaded->History.RemoveAll([](const FDeadlineHistory& H) { return H.Station.IsNone() || H.Score < 0 || H.Score > MaxScore * 100; });
            if (Loaded->History.Num() > MaxHistory) Loaded->History.RemoveAt(0, Loaded->History.Num() - MaxHistory);
            Out = Loaded;
        }
        else
        {
            // Unreadable, or written by a newer build. Play on with a blank profile but never write over it.
            bUnusable = true;
        }
    }
    if (!Out) Out = NewObject<UDeadlineSave>(GetTransientPackage());
    if (Out)
    {
        Out->bLocked = bUnusable;
        Out->bSaveFailed = bUnusable;
    }
    return Out;
}

bool UDeadlineSave::Store()
{
    if (bLocked)
    {
        bSaveFailed = true;
        return false;
    }
    if (History.Num() > MaxHistory) History.RemoveAt(0, History.Num() - MaxHistory);
    Encode();
    bSaveFailed = !UGameplayStatics::SaveGameToSlot(this, SlotName, UserIndex);
    return !bSaveFailed;
}

void UDeadlineSave::Encode()
{
    // Write only what Decode will accept, so a stored profile can never lock itself out on the next launch.
    int32 Shots = FMath::Clamp(Progress.Shots, 0, MaxCount);
    int32 Xp = FMath::Clamp(Progress.Xp, 0, MaxCount);
    int32 Hits = FMath::Clamp(Progress.Hits, 0, Shots);
    int32 Predictions = FMath::Clamp(Progress.Predictions, 0, Shots);
    double AccuracySum = Bounded(Progress.AccuracySum, 100.0 * Shots);
    double PredictionSum = Bounded(Progress.PredictionSum, 100.0 * Predictions);

    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    Writer << Xp << Shots << Hits << AccuracySum << Predictions << PredictionSum;

    const auto WriteId = [&Writer](const std::string& Id)
    {
        int32 Length = static_cast<int32>(Id.size());
        Writer << Length;
        Writer.Serialize(const_cast<char*>(Id.data()), Length);
    };

    TArray<std::pair<std::string, int32>> Bests;
    for (const auto& Entry : Progress.PersonalBest)
        if (ValidId(Entry.first) && Bests.Num() < MaxEntries) Bests.Add({Entry.first, FMath::Clamp(Entry.second, 0, MaxScore)});
    int32 Count = Bests.Num();
    Writer << Count;
    for (const auto& Entry : Bests)
    {
        WriteId(Entry.first);
        int32 Score = Entry.second;
        Writer << Score;
    }

    const auto WriteSet = [&Writer, &WriteId](const std::set<std::string>& Items)
    {
        TArray<const std::string*> Valid;
        for (const std::string& Id : Items)
            if (ValidId(Id) && Valid.Num() < MaxEntries) Valid.Add(&Id);
        int32 Number = Valid.Num();
        Writer << Number;
        for (const std::string* Id : Valid) WriteId(*Id);
    };
    WriteSet(Progress.Modules);
    WriteSet(Progress.Earned);

    ProgressBytes = MoveTemp(Bytes);
}

bool UDeadlineSave::Decode(dl::Progress& Out) const
{
    if (ProgressBytes.Num() == 0)
    {
        Out = dl::Progress();
        return true;
    }
    if (ProgressBytes.Num() > MaxStoredBytes) return false;

    FMemoryReader Reader(ProgressBytes, true);
    int32 Xp = 0, Shots = 0, Hits = 0, Predictions = 0;
    double AccuracySum = 0, PredictionSum = 0;
    Reader << Xp << Shots << Hits << AccuracySum << Predictions << PredictionSum;
    if (Reader.IsError()) return false;
    if (Xp < 0 || Xp > MaxCount || Shots < 0 || Shots > MaxCount || Hits < 0 || Hits > Shots || Predictions < 0 || Predictions > Shots) return false;
    if (!std::isfinite(AccuracySum) || AccuracySum < 0.0 || AccuracySum > 100.0 * Shots + 0.5) return false;
    if (!std::isfinite(PredictionSum) || PredictionSum < 0.0 || PredictionSum > 100.0 * Predictions + 0.5) return false;

    const auto ReadId = [&Reader](std::string& Id) -> bool
    {
        int32 Length = 0;
        Reader << Length;
        if (Reader.IsError() || Length <= 0 || Length > MaxIdBytes || Length > Reader.TotalSize() - Reader.Tell()) return false;
        TArray<uint8> Raw;
        Raw.SetNumUninitialized(Length);
        Reader.Serialize(Raw.GetData(), Length);
        if (Reader.IsError()) return false;
        Id.assign(reinterpret_cast<const char*>(Raw.GetData()), static_cast<size_t>(Length));
        return ValidId(Id);
    };

    dl::Progress Result;
    Result.Xp = Xp;
    Result.Shots = Shots;
    Result.Hits = Hits;
    Result.AccuracySum = AccuracySum;
    Result.Predictions = Predictions;
    Result.PredictionSum = PredictionSum;

    int32 Count = 0;
    Reader << Count;
    if (Reader.IsError() || Count < 0 || Count > MaxEntries) return false;
    for (int32 I = 0; I < Count; ++I)
    {
        std::string Id;
        int32 Score = 0;
        if (!ReadId(Id)) return false;
        Reader << Score;
        if (Reader.IsError() || Score < 0 || Score > MaxScore || !Result.PersonalBest.emplace(Id, Score).second) return false;
    }

    const auto ReadSet = [&Reader, &ReadId](std::set<std::string>& Items) -> bool
    {
        int32 Number = 0;
        Reader << Number;
        if (Reader.IsError() || Number < 0 || Number > MaxEntries) return false;
        for (int32 I = 0; I < Number; ++I)
        {
            std::string Id;
            if (!ReadId(Id) || !Items.insert(Id).second) return false;
        }
        return true;
    };
    if (!ReadSet(Result.Modules) || !ReadSet(Result.Earned)) return false;
    if (Reader.IsError() || !Reader.AtEnd()) return false;

    Out = MoveTemp(Result);
    return true;
}
