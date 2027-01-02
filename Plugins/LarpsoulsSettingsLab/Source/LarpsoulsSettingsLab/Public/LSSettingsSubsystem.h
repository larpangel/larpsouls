#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LSSettingsSubsystem.generated.h"
class ULSSettingsMenu;
class APlayerController;

// Opt-in only with Settings Lab enabled. Owns the placeholder pause menu, not gameplay.
UCLASS()
class LARPSOULSSETTINGSLAB_API ULSSettingsSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual void Deinitialize() override;
private:
    void Open(APlayerController* PC);
    void Close();
    UPROPERTY(Transient) TObjectPtr<ULSSettingsMenu> Menu;
    TWeakObjectPtr<APlayerController> Owner;
    bool bPreviousCursor = false;
    bool bAppliedDisplay = false;
    bool bPausedByUs = false;
};

