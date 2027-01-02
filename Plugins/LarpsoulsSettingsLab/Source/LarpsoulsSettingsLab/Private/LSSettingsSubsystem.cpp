#include "LSSettingsSubsystem.h"
#include "LarpsoulsSettingsMenu.h"
#include "LarpsoulsOptions.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

bool ULSSettingsSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE || Type == EWorldType::GamePreview;
}
TStatId ULSSettingsSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULSSettingsSubsystem, STATGROUP_Tickables);
}
void ULSSettingsSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UWorld* W = GetWorld();
    if (!W || W->GetNetMode() != NM_Standalone) return;
    APlayerController* PC = W->GetFirstPlayerController();
    if(!bAppliedDisplay&&IsValid(PC)&&PC->IsLocalController())
    {bAppliedDisplay=true;const auto O=ULSOptionsLibrary::LoadOptions();ULSOptionsLibrary::ApplyFrameRateLimit(O.MaxFPS);
     UGameplayStatics::SetGlobalTimeDilation(W,O.ExperimentalTimeScale);
     UE_LOG(LogTemp,Log,TEXT("LSDisplay: test world time scale %.2f"),UGameplayStatics::GetGlobalTimeDilation(W));}
    if (Menu)
    {
        if (!IsValid(PC) || Owner.Get() != PC) Close();
        return;
    }
    if (IsValid(PC) && PC->IsLocalController() && !PC->IsPaused() &&
        PC->WasInputKeyJustPressed(EKeys::Escape)) Open(PC);
}
void ULSSettingsSubsystem::Open(APlayerController* PC)
{
    if (!IsValid(PC) || Menu || !PC->SetPause(true)) return;
    bPausedByUs = true;
    Owner = PC;
    bPreviousCursor = PC->bShowMouseCursor;
    Menu = CreateWidget<ULSSettingsMenu>(PC, ULSSettingsMenu::StaticClass());
    if (!Menu) { Close(); return; }
    Menu->SetIsFocusable(true);
    Menu->OnCloseRequested.AddUObject(this, &ULSSettingsSubsystem::Close);
    Menu->AddToViewport(100);
    FInputModeGameAndUI Mode;
    Mode.SetWidgetToFocus(Menu->TakeWidget());
    Mode.SetHideCursorDuringCapture(false);
    PC->SetInputMode(Mode);
    PC->bShowMouseCursor = true;
    PC->FlushPressedKeys();
    Menu->SetKeyboardFocus();
}
void ULSSettingsSubsystem::Close()
{
    if (Menu) { Menu->OnCloseRequested.RemoveAll(this); Menu->RemoveFromParent(); Menu = nullptr; }
    if (APlayerController* PC = Owner.Get())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = bPreviousCursor;
        PC->FlushPressedKeys();
        if (bPausedByUs) PC->SetPause(false);
        if(auto* W=GetWorld();W&&W->GetNetMode()==NM_Standalone)
        {UGameplayStatics::SetGlobalTimeDilation(W,ULSOptionsLibrary::LoadOptions().ExperimentalTimeScale);
         UE_LOG(LogTemp,Log,TEXT("LSDisplay: test world time scale %.2f"),UGameplayStatics::GetGlobalTimeDilation(W));}
    }
    Owner.Reset();
    bPausedByUs = false;
}
void ULSSettingsSubsystem::Deinitialize()
{
    Close();
    Super::Deinitialize();
}

