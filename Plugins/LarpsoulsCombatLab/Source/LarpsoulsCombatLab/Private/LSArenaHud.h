#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/DeveloperSettings.h"
#include "LSArenaHud.generated.h"

class ACharacter;
class ULarpsoulsTechniqueComponent;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Larpsouls Arena HUD"))
class ULSArenaHudSettings final : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Layout") bool bEnabled = true;
    UPROPERTY(Config, EditAnywhere, Category="Layout") FVector2D Margin = FVector2D(24, 20);
    UPROPERTY(Config, EditAnywhere, Category="Layout", meta=(ClampMin="0.5",ClampMax="2")) float Scale = 1;
    UPROPERTY(Config, EditAnywhere, Category="Layout") FLinearColor Health = FLinearColor(.33f,.85f,.035f);
    UPROPERTY(Config, EditAnywhere, Category="Layout") FLinearColor Stamina = FLinearColor(.025f,.33f,1.f);
    UPROPERTY(Config, EditAnywhere, Category="Layout", meta=(ClampMin="0")) float Response = 15;
    UPROPERTY(Config, EditAnywhere, Category="Layout") FLinearColor HealthWarning = FLinearColor(1.f,.63f,.025f);
    UPROPERTY(Config, EditAnywhere, Category="Layout") FLinearColor HealthCritical = FLinearColor(.92f,.025f,.035f);
    UPROPERTY(Config, EditAnywhere, Category="Layout", meta=(ClampMin=".01",ClampMax=".50")) float CriticalFraction = .20f;
    UPROPERTY(Config, EditAnywhere, Category="Enemies") bool bShowEnemies = true;
    UPROPERTY(Config, EditAnywhere, Category="Enemies", meta=(ClampMin="0")) float RangeCm = 2200;
    UPROPERTY(Config, EditAnywhere, Category="Enemies", meta=(ClampMin="0")) float EngageCm = 600;
    UPROPERTY(Config, EditAnywhere, Category="Enemies", meta=(ClampMin="0")) float DamageSeconds = 4;
    UPROPERTY(Config, EditAnywhere, Category="Enemies") float HeadOffsetCm = 18;
    UPROPERTY(Config, EditAnywhere, Category="Enemies", meta=(ClampMin="0",ClampMax=".25")) float DistanceScaleVariation = .07f;
    UPROPERTY(Config, EditAnywhere, Category="Enemies", meta=(ClampMin="80",ClampMax="240")) float EnemyBarWidth = 144.f;
    UPROPERTY(Config, EditAnywhere, Category="Enemies", meta=(ClampMin="8",ClampMax="32")) float EnemyBarHeight = 15.f;
    UPROPERTY(Config, EditAnywhere, Category="Reticle") bool bReticle = true;
    UPROPERTY(Config, EditAnywhere, Category="Reticle") bool bDot = false;
    UPROPERTY(Config, EditAnywhere, Category="Reticle", meta=(ClampMin="1",ClampMax="16")) float DotDiameter = 4;
    UPROPERTY(Config, EditAnywhere, Category="Reticle", meta=(ClampMin="8",ClampMax="40")) float CrossDiameter = 16;
    UPROPERTY(Config, EditAnywhere, Category="Reticle", meta=(ClampMin="0",ClampMax="1")) float Opacity = .85f;
};

UCLASS()
class ULSArenaHud final : public UUserWidget
{
    GENERATED_BODY()
public:
    static void Sync(TWeakObjectPtr<ULSArenaHud>& SlotRef, APlayerController* PC,
        ACharacter* Player, ULarpsoulsTechniqueComponent* Pool, ACharacter* Target, float Dt);
    static void Stop(TWeakObjectPtr<ULSArenaHud>& SlotRef);
    void PulsePerfectParry(float Strength);
    void PulseSteel(bool bMutual,float Strength);
    void PushDebug(const FString& Text,FColor Color,bool bDefense=false);
    void PushCut(bool bIncoming,const FString& Grade,float Scale,float Damage);
    void ToggleDebug(){bDebugVisible=!bDebugVisible;}
    void ClearPerfectParry(){ParryAt=SteelAt=-100.;RecentCut[0].At=RecentCut[1].At=-100.;}
protected:
    virtual void NativeDestruct() override;
    virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&,
        FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
private:
    struct FEnemy
    {
        TWeakObjectPtr<ACharacter> Actor;
        float Last = -1, Fill = -1, Display = -1;
        double Until = -1;
    };
    struct FDebugLine{FString Text;FLinearColor Color;};
    struct FCutNotice{FString Text;FLinearColor Color;double At=-100.;};
    FCutNotice RecentCut[2];
    TArray<FDebugLine> DebugLines;
    FDebugLine LastDefense{TEXT("Parry: waiting for incoming sword contact"),FLinearColor(.7f,.8f,.85f,1.f)};
    bool bDebugVisible=true;
    TArray<FEnemy> Enemies;
    TMap<TWeakObjectPtr<UWidget>, ESlateVisibility> Hidden;
    float Hp = -1, Sp = -1;
    double NextScan = -1, ParryAt = -100.;
    float ParryStrength = 1.f;
    double SteelAt=-100.;
    float SteelStrength=0.f;
    bool bMutualSteel=false;
    void Restore();
    void Suppress(UWidget* Item);
    void Scan(ACharacter* Player);
};
