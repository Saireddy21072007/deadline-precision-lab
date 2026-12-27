#include "DeadlineController.h"
#include "DeadlineCharacter.h"
#include "DeadlineFlow.h"
#include "DeadlineInstrument.h"
#include "DeadlineSettings.h"
#include "DeadlineUI.h"
#include "Camera/CameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Misc/App.h"

namespace DeadlineInput
{
    static FString Verb(FName Slot)
    {
        FString Name = Slot.ToString();
        FString Left, Right;
        return Name.Split(TEXT("."), &Left, &Right) ? Left : Name;
    }

    static bool IsStick(FName Slot)
    {
        const FString Name = Verb(Slot);
        return Name == TEXT("Move") || Name == TEXT("Look");
    }
}

const TMap<FName, FKey>& ADeadlineController::DefaultBindings()
{
    static const TMap<FName, FKey> Defaults = []
    {
        TMap<FName, FKey> Map;
        auto Add = [&Map](const TCHAR* Slot, const FKey& Key) { Map.Add(FName(Slot), Key); };
        Add(TEXT("MoveForward.Keyboard"), EKeys::W);
        Add(TEXT("MoveBack.Keyboard"), EKeys::S);
        Add(TEXT("MoveLeft.Keyboard"), EKeys::A);
        Add(TEXT("MoveRight.Keyboard"), EKeys::D);
        Add(TEXT("Move.Gamepad"), EKeys::Gamepad_Left2D);
        Add(TEXT("Look.Keyboard"), EKeys::Mouse2D);
        Add(TEXT("Look.Gamepad"), EKeys::Gamepad_Right2D);
        Add(TEXT("Run.Keyboard"), EKeys::LeftShift);
        Add(TEXT("Run.Gamepad"), EKeys::Gamepad_LeftThumbstick);
        Add(TEXT("Optic.Keyboard"), EKeys::RightMouseButton);
        Add(TEXT("Optic.Gamepad"), EKeys::Gamepad_LeftTrigger);
        Add(TEXT("Launch.Keyboard"), EKeys::LeftMouseButton);
        Add(TEXT("Launch.Gamepad"), EKeys::Gamepad_RightTrigger);
        Add(TEXT("ZoomIn.Keyboard"), EKeys::MouseScrollUp);
        Add(TEXT("ZoomOut.Keyboard"), EKeys::MouseScrollDown);
        Add(TEXT("ZoomIn.Gamepad"), EKeys::Gamepad_DPad_Up);
        Add(TEXT("ZoomOut.Gamepad"), EKeys::Gamepad_DPad_Down);
        Add(TEXT("FocusNear.Keyboard"), EKeys::Q);
        Add(TEXT("FocusFar.Keyboard"), EKeys::E);
        Add(TEXT("FocusNear.Gamepad"), EKeys::Gamepad_LeftShoulder);
        Add(TEXT("FocusFar.Gamepad"), EKeys::Gamepad_RightShoulder);
        Add(TEXT("Marker.Keyboard"), EKeys::F);
        Add(TEXT("Marker.Gamepad"), EKeys::Gamepad_FaceButton_Left);
        Add(TEXT("Weather.Keyboard"), EKeys::Tab);
        Add(TEXT("Weather.Gamepad"), EKeys::Gamepad_Special_Left);
        Add(TEXT("Pause.Keyboard"), EKeys::Escape);
        Add(TEXT("Pause.Gamepad"), EKeys::Gamepad_Special_Right);
        Add(TEXT("Continue.Keyboard"), EKeys::SpaceBar);
        Add(TEXT("Continue.Gamepad"), EKeys::Gamepad_FaceButton_Bottom);
        Add(TEXT("Replay.Keyboard"), EKeys::R);
        Add(TEXT("Replay.Gamepad"), EKeys::Gamepad_FaceButton_Top);
        return Map;
    }();
    return Defaults;
}

void ADeadlineController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    if (!UI)
    {
        UI = CreateWidget<UDeadlineUI>(this, UDeadlineUI::StaticClass());
        if (UI) UI->AddToViewport();
    }
    RebuildMappings();
}

void ADeadlineController::SetupInputComponent()
{
    Super::SetupInputComponent();
    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Input)
    {
        UE_LOG(LogTemp, Error, TEXT("Deadline requires EnhancedInputComponent as the default input component."));
        return;
    }
    Actions.Reset();
    for (const TPair<FName, FKey>& Binding : DefaultBindings())
    {
        const FName Slot = Binding.Key;
        const FString Verb = DeadlineInput::Verb(Slot);
        UInputAction* Action = NewObject<UInputAction>(this);
        Action->ValueType = DeadlineInput::IsStick(Slot) ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
        Action->bTriggerWhenPaused = true;
        Actions.Add(Slot, Action);

        const bool bContinuous = DeadlineInput::IsStick(Slot) || Verb.StartsWith(TEXT("Move")) || Verb.StartsWith(TEXT("Focus"));
        Input->BindAction(Action, bContinuous ? ETriggerEvent::Triggered : ETriggerEvent::Started, this,
            &ADeadlineController::HandleInput, Slot, false);
        if (Verb == TEXT("Run") || Verb == TEXT("Optic"))
        {
            Input->BindAction(Action, ETriggerEvent::Completed, this, &ADeadlineController::HandleInput, Slot, true);
            Input->BindAction(Action, ETriggerEvent::Canceled, this, &ADeadlineController::HandleInput, Slot, true);
        }
    }
    RebuildMappings();
}

FKey ADeadlineController::BoundKey(FName Slot) const
{
    if (const UDeadlineSettings* Settings = UDeadlineSettings::Get())
    {
        const FKey* Override = Settings->Bindings.Find(Slot);
        if (Override && Override->IsValid()) return *Override;
    }
    const FKey* Default = DefaultBindings().Find(Slot);
    return Default ? *Default : EKeys::Invalid;
}

void ADeadlineController::RebuildMappings()
{
    ULocalPlayer* Local = GetLocalPlayer();
    UEnhancedInputLocalPlayerSubsystem* Subsystem = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Subsystem) return;
    if (Context) Subsystem->RemoveMappingContext(Context);
    Context = NewObject<UInputMappingContext>(this);
    for (const TPair<FName, TObjectPtr<UInputAction>>& Entry : Actions)
    {
        const FKey Key = BoundKey(Entry.Key);
        if (!Entry.Value || !Key.IsValid()) continue;
        FEnhancedActionKeyMapping& Mapping = Context->MapKey(Entry.Value, Key);
        if (DeadlineInput::IsStick(Entry.Key) && Key.IsGamepadKey())
        {
            Mapping.Modifiers.Add(NewObject<UInputModifierDeadZone>(Context));
        }
    }
    Subsystem->AddMappingContext(Context, 0);
}

bool ADeadlineController::Remap(FName Slot, FKey Key)
{
    UDeadlineSettings* Settings = UDeadlineSettings::Get();
    if (!Settings || !DefaultBindings().Contains(Slot) || !Key.IsValid()) return false;

    const bool bGamepadSlot = Slot.ToString().EndsWith(TEXT(".Gamepad"));
    if (Key.IsGamepadKey() != bGamepadSlot) return false;
    if (DeadlineInput::IsStick(Slot) ? !Key.IsAxis2D() : (Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D())) return false;

    for (const TPair<FName, FKey>& Other : DefaultBindings())
    {
        if (Other.Key != Slot && BoundKey(Other.Key) == Key) return false;
    }
    if (DefaultBindings()[Slot] == Key) Settings->Bindings.Remove(Slot);
    else Settings->Bindings.Add(Slot, Key);
    Settings->SaveSettings();
    RebuildMappings();
    return true;
}

void ADeadlineController::ReleaseHeld()
{
    Held.Reset();
    ADeadlineCharacter* Body = Cast<ADeadlineCharacter>(GetPawn());
    if (!Body) return;
    Body->SetRunning(false);
    if (Body->Instrument) Body->Instrument->SetOptical(false);
}

void ADeadlineController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (!UI) return;

    const bool bHud = UI->Screen() == EDeadlineScreen::Hud;
    ADeadlineFlow* Flow = GetWorld()->GetAuthGameMode<ADeadlineFlow>();
    if (bHud && Flow && !Flow->bPaused && !FApp::HasFocus()
        && (Flow->Phase == EDeadlinePhase::Ready || Flow->Phase == EDeadlinePhase::Flight))
    {
        ReleaseHeld();
        Flow->SetPaused(true);
        UI->Show(EDeadlineScreen::Pause);
        return;
    }
    if (!bHud || !FApp::HasFocus() || (Flow && Flow->bPaused)) ReleaseHeld();

    const int32 Wanted = bHud ? 0 : 1;
    if (Wanted == CursorState) return;
    CursorState = Wanted;
    bShowMouseCursor = !bHud;
    if (bHud)
    {
        SetInputMode(FInputModeGameOnly());
    }
    else
    {
        FInputModeGameAndUI Mode;
        Mode.SetWidgetToFocus(UI->TakeWidget());
        Mode.SetHideCursorDuringCapture(false);
        SetInputMode(Mode);
    }
}

void ADeadlineController::HandleInput(const FInputActionValue& Value, FName Slot, bool bReleased)
{
    ADeadlineFlow* Flow = GetWorld() ? GetWorld()->GetAuthGameMode<ADeadlineFlow>() : nullptr;
    if (!Flow) return;
    ADeadlineCharacter* Body = Cast<ADeadlineCharacter>(GetPawn());
    UDeadlineInstrument* Instrument = Body ? Body->Instrument.Get() : nullptr;
    const FString Verb = DeadlineInput::Verb(Slot);
    const EDeadlineScreen Screen = UI ? UI->Screen() : EDeadlineScreen::Hud;
    const bool bHud = Screen == EDeadlineScreen::Hud;
    const bool bPad = Slot.ToString().EndsWith(TEXT(".Gamepad"));
    if (bPad != bUsingGamepad)
    {
        bUsingGamepad = bPad;
        if (UI) UI->RefreshPrompts();
    }

    if (bReleased)
    {
        Held.Remove(Slot);
        for (const FName& Other : Held)
        {
            if (DeadlineInput::Verb(Other) == Verb) return;
        }
        if (Verb == TEXT("Run") && Body) Body->SetRunning(false);
        else if (Verb == TEXT("Optic") && Instrument) Instrument->SetOptical(false);
        return;
    }

    if (Verb == TEXT("Pause"))
    {
        if (!UI) return;
        if (bHud)
        {
            Flow->SetPaused(true);
            UI->Show(EDeadlineScreen::Pause);
        }
        else
        {
            UI->Back();
        }
        return;
    }
    if (Verb == TEXT("Weather"))
    {
        if (UI && (bHud || Screen == EDeadlineScreen::Weather)) UI->ToggleWeather();
        return;
    }
    if (Flow->bPaused) return;

    if (Verb == TEXT("Continue"))
    {
        if (Screen != EDeadlineScreen::Results && Screen != EDeadlineScreen::Replay && !bHud) return;
        if (Flow->Phase == EDeadlinePhase::Replay)
        {
            Flow->EndReplay();
            if (UI) UI->Show(EDeadlineScreen::Results);
        }
        else if (Flow->Phase == EDeadlinePhase::Results)
        {
            Flow->ContinueSession();
            if (UI) UI->Show(Flow->Phase == EDeadlinePhase::Menu ? EDeadlineScreen::MainMenu : EDeadlineScreen::Hud);
        }
        return;
    }
    if (Verb == TEXT("Replay"))
    {
        if (Screen != EDeadlineScreen::Results && Screen != EDeadlineScreen::Replay && !bHud) return;
        if (Flow->Phase == EDeadlinePhase::Results)
        {
            Flow->BeginReplay();
            if (UI) UI->Show(EDeadlineScreen::Replay);
        }
        else if (Flow->Phase == EDeadlinePhase::Replay)
        {
            Flow->EndReplay();
            if (UI) UI->Show(EDeadlineScreen::Results);
        }
        return;
    }

    const bool bLive = Flow->Phase == EDeadlinePhase::Ready || Flow->Phase == EDeadlinePhase::Flight;
    if (Verb == TEXT("Look"))
    {
        const bool bReview = Flow->Phase == EDeadlinePhase::Results || Flow->Phase == EDeadlinePhase::Replay;
        if (!(bHud && bLive) && !bReview) return;
        const UDeadlineSettings* Settings = UDeadlineSettings::Get();
        const FVector2D Axis = Value.Get<FVector2D>();
        // Narrower views turn proportionally slower so aim stays controllable under magnification.
        const float Fov = Body && Body->Camera ? Body->Camera->FieldOfView : 60.f;
        double Scale = FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(30.f));
        Scale *= Settings ? Settings->Sensitivity : 1.f;
        Scale *= Slot == FName(TEXT("Look.Gamepad")) ? 120.0 * FApp::GetDeltaTime() : 2.0;
        const double Invert = Settings && Settings->bInvertY ? -1 : 1;
        FRotator Rotation = GetControlRotation();
        Rotation.Yaw += Axis.X * Scale;
        Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + Axis.Y * Scale * Invert, -80.0, 80.0);
        SetControlRotation(Rotation);
        return;
    }

    if (!bHud || !bLive || !Body) return;
    if (Verb == TEXT("Move"))
    {
        const FVector2D Axis = Value.Get<FVector2D>();
        Body->Move(FVector2D(Axis.X, Axis.Y));
    }
    else if (Verb == TEXT("MoveForward")) Body->Move(FVector2D(0, 1));
    else if (Verb == TEXT("MoveBack")) Body->Move(FVector2D(0, -1));
    else if (Verb == TEXT("MoveLeft")) Body->Move(FVector2D(-1, 0));
    else if (Verb == TEXT("MoveRight")) Body->Move(FVector2D(1, 0));
    else if (Verb == TEXT("Run"))
    {
        Held.Add(Slot);
        Body->SetRunning(true);
    }
    else if (!Instrument) return;
    else if (Verb == TEXT("Optic"))
    {
        Held.Add(Slot);
        Instrument->SetOptical(true);
    }
    else if (Verb == TEXT("Launch")) Instrument->Launch();
    else if (Verb == TEXT("Marker")) Instrument->PlaceMarker();
    else if (Verb == TEXT("ZoomIn")) Instrument->AdjustZoom(1);
    else if (Verb == TEXT("ZoomOut")) Instrument->AdjustZoom(-1);
    else if (Verb == TEXT("FocusNear")) Instrument->AdjustFocus(-12 * FApp::GetDeltaTime());
    else if (Verb == TEXT("FocusFar")) Instrument->AdjustFocus(12 * FApp::GetDeltaTime());
}
