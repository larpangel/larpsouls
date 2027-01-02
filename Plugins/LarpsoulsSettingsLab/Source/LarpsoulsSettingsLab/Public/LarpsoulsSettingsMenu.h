#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "LarpsoulsOptions.h"
#include "LarpsoulsSettingsMenu.generated.h"

class USlider;
class USpinBox;
class UTextBlock;
class UCheckBox;
class UComboBoxString;

UCLASS()
class LARPSOULSSETTINGSLAB_API ULSSettingsMenu : public UUserWidget
{
    GENERATED_BODY()
public:
    FSimpleMulticastDelegate OnCloseRequested;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry,const FKeyEvent& InKeyEvent) override;
private:
    void Refresh();
    void RefreshMatch();
    bool bRefreshing=false;
    FLSOptions Draft;
    UPROPERTY(Transient) TObjectPtr<USlider> SensSlider;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SensNumber;
    UPROPERTY(Transient) TObjectPtr<USpinBox> RefDPI;
    UPROPERTY(Transient) TObjectPtr<USpinBox> GameDPI;
    UPROPERTY(Transient) TObjectPtr<USpinBox> FOVNumber;
    UPROPERTY(Transient) TObjectPtr<UCheckBox> Invert;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> Graphics;
    UPROPERTY(Transient) TObjectPtr<USpinBox> FPSLimit;
    UPROPERTY(Transient) TObjectPtr<USpinBox> TimeScale;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SlashSeconds;
    UPROPERTY(Transient) TObjectPtr<UCheckBox> ClashInitiative;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashPlayerMass;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashEnemyMass;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashMomentum;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashPhase;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashDead;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashRecoil;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashFastMS;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashNeutralMS;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ClashSlowMS;
    UPROPERTY(Transient) TObjectPtr<USpinBox> BacktrackMS;
    UPROPERTY(Transient) TObjectPtr<USpinBox> HitReaction;
    UPROPERTY(Transient) TObjectPtr<USpinBox> Knockback;
    UPROPERTY(Transient) TObjectPtr<USpinBox> DashDistance;
    UPROPERTY(Transient) TObjectPtr<USpinBox> DashCost;
    UPROPERTY(Transient) TObjectPtr<USpinBox> MovementSpeed;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SprintSpeed;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SprintCost;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SwordReach;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SwordRadius;
    UPROPERTY(Transient) TObjectPtr<USpinBox> HealthRegen;
    UPROPERTY(Transient) TObjectPtr<USpinBox> HealthDelay;
    UPROPERTY(Transient) TObjectPtr<UComboBoxString> ChargeControls;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ImpactIntensity;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ImpactDuration;
    UPROPERTY(Transient) TObjectPtr<UCheckBox> ImpactSurfaces;
    UPROPERTY(Transient) TObjectPtr<USpinBox> FPPSwordSize;
    UPROPERTY(Transient) TObjectPtr<USpinBox> FPPSwordMotion;
    UPROPERTY(Transient) TObjectPtr<USpinBox> FPPSwordRight;
    UPROPERTY(Transient) TObjectPtr<USpinBox> FPPSwordDown;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SwordSwingVolume;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SwordImpactVolume;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SwordChargeVolume;
    UPROPERTY(Transient) TObjectPtr<USpinBox> HudLength;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ParryWindow;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ParryAssistRadius;
    UPROPERTY(Transient) TObjectPtr<USlider> ParrySlider;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ParryStun;
    UPROPERTY(Transient) TObjectPtr<USpinBox> ParryFeedback;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SkillMinCharge;
    UPROPERTY(Transient) TObjectPtr<USpinBox> SkillFullCharge;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> MatchReadout;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
    UFUNCTION() void SensChanged(float V);
    UFUNCTION() void RefDPIChanged(float V);
    UFUNCTION() void GameDPIChanged(float V);
    UFUNCTION() void FOVChanged(float V);
    UFUNCTION() void InvertChanged(bool V);
    UFUNCTION() void ImpactIntensityChanged(float V);
    UFUNCTION() void ImpactDurationChanged(float V);
    UFUNCTION() void ImpactSurfacesChanged(bool V);
    UFUNCTION() void FPPSwordSizeChanged(float V);
    UFUNCTION() void FPPSwordMotionChanged(float V);
    UFUNCTION() void FPPSwordRightChanged(float V);
    UFUNCTION() void FPPSwordDownChanged(float V);
    UFUNCTION() void SwordSwingVolumeChanged(float V);
    UFUNCTION() void SwordImpactVolumeChanged(float V);
    UFUNCTION() void SwordChargeVolumeChanged(float V);
    UFUNCTION() void HudLengthChanged(float V);
    UFUNCTION() void ParryWindowChanged(float V);
    UFUNCTION() void ParryAssistRadiusChanged(float V);
    UFUNCTION() void ParryStunChanged(float V);
    UFUNCTION() void ParryFeedbackChanged(float V);
    UFUNCTION() void SkillMinChargeChanged(float V);
    UFUNCTION() void SkillFullChargeChanged(float V);
    UFUNCTION() void FPSLimitChanged(float V);
    UFUNCTION() void TimeScaleChanged(float V);
    UFUNCTION() void SlashSecondsChanged(float V);
    UFUNCTION() void ClashInitiativeChanged(bool V);
    UFUNCTION() void ClashPlayerMassChanged(float V);
    UFUNCTION() void ClashEnemyMassChanged(float V);
    UFUNCTION() void ClashMomentumChanged(float V);
    UFUNCTION() void ClashPhaseChanged(float V);
    UFUNCTION() void ClashDeadChanged(float V);
    UFUNCTION() void ClashRecoilChanged(float V);
    UFUNCTION() void ClashFastMSChanged(float V);
    UFUNCTION() void ClashNeutralMSChanged(float V);
    UFUNCTION() void ClashSlowMSChanged(float V);
    UFUNCTION() void BacktrackChanged(float V);
    UFUNCTION() void HitReactionChanged(float V);
    UFUNCTION() void KnockbackChanged(float V);
    UFUNCTION() void DashDistanceChanged(float V);
    UFUNCTION() void DashCostChanged(float V);
    UFUNCTION() void MovementSpeedChanged(float V);
    UFUNCTION() void SprintSpeedChanged(float V);
    UFUNCTION() void SprintCostChanged(float V);
    UFUNCTION() void SwordReachChanged(float V);
    UFUNCTION() void SwordRadiusChanged(float V);
    UFUNCTION() void HealthRegenChanged(float V);
    UFUNCTION() void HealthDelayChanged(float V);
    UFUNCTION() void GraphicsChanged(FString Item,ESelectInfo::Type SelectionType);
    UFUNCTION() void ChargeControlsChanged(FString Item,ESelectInfo::Type SelectionType);
    UFUNCTION() void ApplyOptions();
    UFUNCTION() void ResetOptions();
    UFUNCTION() void CloseOptions();
};

