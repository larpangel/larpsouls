#include "LarpsoulsSettingsMenu.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/SpinBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"

namespace {
const FLinearColor Text(0.84f,0.88f,0.84f,1.f);
const FLinearColor Accent(0.53f,0.76f,0.38f,1.f);
const FLinearColor Muted(0.45f,0.54f,0.48f,1.f);
const TCHAR* ChargeName(ELSChargeInputMode Mode)
{
    switch(Mode)
    {
        case ELSChargeInputMode::HoldLMB:return TEXT("Hold LMB (default)");
        case ELSChargeInputMode::LegacyChord:return TEXT("Legacy RMB + LMB");
        default:return TEXT("Hold E (instant LMB)");
    }
}
UTextBlock* Label(UWidgetTree* Tree,const FString& Value,int32 Size,const FLinearColor& Color)
{
    auto* W=Tree->ConstructWidget<UTextBlock>();
    W->SetText(FText::FromString(Value));W->SetFont(FCoreStyle::GetDefaultFontStyle("Regular",Size));
    W->SetColorAndOpacity(FSlateColor(Color));W->SetAutoWrapText(true);
    return W;
}
USpinBox* Number(UWidgetTree* Tree,float Min,float Max,float Step)
{
    auto* W=Tree->ConstructWidget<USpinBox>();
    W->SetMinValue(Min);W->SetMaxValue(Max);W->SetMinSliderValue(Min);W->SetMaxSliderValue(Max);W->SetDelta(Step);
    return W;
}
void Add(UVerticalBox* Box,UWidget* Widget,float Bottom=12.f)
{
    Box->AddChildToVerticalBox(Widget)->SetPadding(FMargin(0,0,0,Bottom));
}
void AddRow(UWidgetTree* Tree,UVerticalBox* Box,const FString& Name,UWidget* Value)
{
    auto* Row=Tree->ConstructWidget<UHorizontalBox>();
    Row->AddChildToHorizontalBox(Label(Tree,Name,15,Text))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Row->AddChildToHorizontalBox(Value)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Add(Box,Row);
}
}

TSharedRef<SWidget> ULSSettingsMenu::RebuildWidget()
{
    if(!WidgetTree)WidgetTree=NewObject<UWidgetTree>(this,TEXT("SettingsLabWidgetTree"));
    if(WidgetTree && !WidgetTree->RootWidget)
    {
        auto* Surface=WidgetTree->ConstructWidget<UBorder>();
        Surface->SetBrushColor(FLinearColor(0.025f,0.037f,0.033f,0.94f));
        Surface->SetPadding(FMargin(28.f));
        WidgetTree->RootWidget=Surface;
        auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();
        Surface->AddChild(Scroll);
        auto* Box=WidgetTree->ConstructWidget<UVerticalBox>();Scroll->AddChild(Box);
        Add(Box,Label(WidgetTree,TEXT("L A R P S O U L S   /   O P T I O N S"),12,Accent));
        Add(Box,Label(WidgetTree,TEXT("Settings"),32,Text),20.f);
        Add(Box,Label(WidgetTree,TEXT("MOUSE & CAMERA"),13,Muted));
        SensSlider=WidgetTree->ConstructWidget<USlider>();SensSlider->SetMinValue(0.01f);SensSlider->SetMaxValue(10.f);SensSlider->SetStepSize(0.01f);
        SensSlider->SetSliderBarColor(FLinearColor(0.16f,0.22f,0.18f));SensSlider->SetSliderHandleColor(Accent);
        SensNumber=Number(WidgetTree,0.01f,25.f,0.01f);
        AddRow(WidgetTree,Box,TEXT("CS2 sensitivity"),SensNumber);
        Add(Box,SensSlider);
        RefDPI=Number(WidgetTree,100,32000,100);GameDPI=Number(WidgetTree,100,32000,100);
        AddRow(WidgetTree,Box,TEXT("CS2 reference DPI"),RefDPI);
        AddRow(WidgetTree,Box,TEXT("Larpsouls mouse DPI"),GameDPI);
        MatchReadout=Label(WidgetTree,TEXT(""),16,Accent);Add(Box,MatchReadout);
        Invert=WidgetTree->ConstructWidget<UCheckBox>();AddRow(WidgetTree,Box,TEXT("Invert vertical look"),Invert);
        FOVNumber=Number(WidgetTree,60,120,1);AddRow(WidgetTree,Box,TEXT("First-person FOV (draft)"),FOVNumber);
        Add(Box,Label(WidgetTree,TEXT("DISPLAY"),13,Muted));
        Graphics=WidgetTree->ConstructWidget<UComboBoxString>();Graphics->AddOption(TEXT("Laptop"));Graphics->AddOption(TEXT("Cinematic"));
        AddRow(WidgetTree,Box,TEXT("Requested graphics profile"),Graphics);
        FPSLimit=Number(WidgetTree,0.f,500.f,5.f);
        AddRow(WidgetTree,Box,TEXT("Maximum FPS (0 = uncapped)"),FPSLimit);
        Add(Box,Label(WidgetTree,TEXT("Default 60 for laptop battery and heat. Apply to change the live cap."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("COMBAT CONTROLS"),13,Muted));
        ChargeControls=WidgetTree->ConstructWidget<UComboBoxString>();
        ChargeControls->AddOption(ChargeName(ELSChargeInputMode::DedicatedKey));
        ChargeControls->AddOption(ChargeName(ELSChargeInputMode::HoldLMB));
        ChargeControls->AddOption(ChargeName(ELSChargeInputMode::LegacyChord));
        AddRow(WidgetTree,Box,TEXT("Sword skill input"),ChargeControls);
        Add(Box,Label(WidgetTree,TEXT("E: instant LMB attack, hold E to charge. LMB mode: tap to attack, hold to charge. Release to cast after minimum charge; RMB: timed parry, hold to block. Applies after closing Settings and releasing keys."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / PLAYTEST SPEED"),13,Muted));
        TimeScale=Number(WidgetTree,.25f,1.f,.05f);
        SlashSeconds=Number(WidgetTree,.7f,1.65f,.05f);
        AddRow(WidgetTree,Box,TEXT("World time scale (1 = normal)"),TimeScale);
        AddRow(WidgetTree,Box,TEXT("Normal slash duration (s)"),SlashSeconds);
        BacktrackMS=Number(WidgetTree,0.f,200.f,5.f);
        AddRow(WidgetTree,Box,TEXT("Blade clash backtrack (ms)"),BacktrackMS);
        Add(Box,Label(WidgetTree,TEXT("0 = strict current-frame contact. Higher values compare measured recent blade poses; body damage is never rewound."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("World slow motion is separate. Slash duration scales normal player and enemy animations; charged player skill unchanged."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / CLASH INITIATIVE"),13,Muted));
        ClashInitiative=WidgetTree->ConstructWidget<UCheckBox>();
        AddRow(WidgetTree,Box,TEXT("Momentum on direct clashes"),ClashInitiative);
        ClashPlayerMass=Number(WidgetTree,0.25f,4.0f,0.05f);
        AddRow(WidgetTree,Box,TEXT("Your effective mass"),ClashPlayerMass);
        ClashEnemyMass=Number(WidgetTree,0.25f,4.0f,0.05f);
        AddRow(WidgetTree,Box,TEXT("Enemy effective mass"),ClashEnemyMass);
        ClashMomentum=Number(WidgetTree,0.25f,2.0f,0.05f);
        AddRow(WidgetTree,Box,TEXT("Momentum weight"),ClashMomentum);
        ClashPhase=Number(WidgetTree,0.0f,0.5f,0.01f);
        AddRow(WidgetTree,Box,TEXT("Phase weight"),ClashPhase);
        ClashDead=Number(WidgetTree,0.0f,0.5f,0.01f);
        AddRow(WidgetTree,Box,TEXT("Neutral margin (0 to 0.5)"),ClashDead);
        ClashRecoil=Number(WidgetTree,0.0f,2.0f,0.05f);
        AddRow(WidgetTree,Box,TEXT("Recoil intensity"),ClashRecoil);
        ClashFastMS=Number(WidgetTree,100.0f,175.0f,5.0f);
        AddRow(WidgetTree,Box,TEXT("Winner recovery (ms)"),ClashFastMS);
        ClashNeutralMS=Number(WidgetTree,180.0f,300.0f,5.0f);
        AddRow(WidgetTree,Box,TEXT("Mutual recovery (ms)"),ClashNeutralMS);
        ClashSlowMS=Number(WidgetTree,310.0f,900.0f,10.0f);
        AddRow(WidgetTree,Box,TEXT("Loser recovery (ms)"),ClashSlowMS);
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / SWORD HITBOX"),13,Muted));
        SwordReach=Number(WidgetTree,.8f,1.6f,.05f);
        SwordRadius=Number(WidgetTree,3.f,15.f,.5f);
        AddRow(WidgetTree,Box,TEXT("Sword reach (1 = original)"),SwordReach);
        AddRow(WidgetTree,Box,TEXT("Sword hitbox radius (cm)"),SwordRadius);
        Add(Box,Label(WidgetTree,TEXT("Both player and armed enemies. Defaults 1.20 and 6.5 cm; originals 1.00 and 5 cm. Next swing."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / MOVEMENT"),13,Muted));
        MovementSpeed=Number(WidgetTree,.5f,2.f,.05f);
        SprintSpeed=Number(WidgetTree,1.f,2.5f,.05f);
        SprintCost=Number(WidgetTree,0.f,40.f,1.f);
        DashDistance=Number(WidgetTree,100.f,700.f,25.f);
        DashCost=Number(WidgetTree,0.f,40.f,1.f);
        AddRow(WidgetTree,Box,TEXT("Movement speed multiplier"),MovementSpeed);
        AddRow(WidgetTree,Box,TEXT("Sprint multiplier"),SprintSpeed);
        AddRow(WidgetTree,Box,TEXT("Sprint stamina / second"),SprintCost);
        AddRow(WidgetTree,Box,TEXT("Dash distance (cm)"),DashDistance);
        AddRow(WidgetTree,Box,TEXT("Dash stamina cost"),DashCost);
        Add(Box,Label(WidgetTree,TEXT("Defaults: walk 1x, sprint 1.5x, 10 stamina/s, dash 350 cm and 14 stamina. Applies next movement/dash; walls still block dashes."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / VITALS"),13,Muted));
        HealthRegen=Number(WidgetTree,0.f,2.f,.05f);
        HealthDelay=Number(WidgetTree,0.f,15.f,.5f);
        AddRow(WidgetTree,Box,TEXT("Player HP regeneration (HP/s)"),HealthRegen);
        AddRow(WidgetTree,Box,TEXT("Regeneration combat delay (s)"),HealthDelay);
        Add(Box,Label(WidgetTree,TEXT("Player only. Defaults .25 HP/s after 4 seconds without combat. Zero rate disables it."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / SWORD SKILL"),13,Muted));
        SkillMinCharge=Number(WidgetTree,160.f,600.f,10.f);
        SkillFullCharge=Number(WidgetTree,300.f,1600.f,25.f);
        AddRow(WidgetTree,Box,TEXT("Minimum charge to cast (ms)"),SkillMinCharge);
        AddRow(WidgetTree,Box,TEXT("Full charge (ms)"),SkillFullCharge);
        Add(Box,Label(WidgetTree,TEXT("Drag or enter timing. Defaults 250 / 750 ms. LMB tap remains <140 ms. Takes effect with neutral keys."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / PARRY"),13,Muted));
        ParryWindow=Number(WidgetTree,60.f,400.f,10.f);
        ParrySlider=WidgetTree->ConstructWidget<USlider>();ParrySlider->SetMinValue(60.f);ParrySlider->SetMaxValue(400.f);ParrySlider->SetStepSize(10.f);
        ParrySlider->SetSliderBarColor(FLinearColor(.16f,.22f,.18f));ParrySlider->SetSliderHandleColor(Accent);
        AddRow(WidgetTree,Box,TEXT("Perfect parry window (ms)"),ParryWindow);
        Add(Box,ParrySlider);
        ParryAssistRadius=Number(WidgetTree,0.f,120.f,5.f);
        AddRow(WidgetTree,Box,TEXT("Timed parry radius peak (cm)"),ParryAssistRadius);
        Add(Box,Label(WidgetTree,TEXT("Fresh perfect-parry press only: generous virtual guard radius fades smoothly to normal. 0 = no bonus."),13,Muted));
        ParryStun=Number(WidgetTree,200.f,2000.f,50.f);
        ParryFeedback=Number(WidgetTree,0.f,1.5f,.05f);
        AddRow(WidgetTree,Box,TEXT("Perfect parry enemy stun (ms)"),ParryStun);
        AddRow(WidgetTree,Box,TEXT("Parry feedback strength (0 = off)"),ParryFeedback);
        Add(Box,Label(WidgetTree,TEXT("60 = strict, 220 = default, 400 = forgiving. Applies next guard press. F10 toggles combat log; Tilde opens UE console."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / COMBAT FEEDBACK"),13,Muted));
        ImpactIntensity=Number(WidgetTree,0.f,2.f,.05f);
        ImpactDuration=Number(WidgetTree,60.f,250.f,10.f);
        ImpactSurfaces=WidgetTree->ConstructWidget<UCheckBox>();
        AddRow(WidgetTree,Box,TEXT("Impact shake strength (0 = off)"),ImpactIntensity);
        AddRow(WidgetTree,Box,TEXT("Impact shake duration (ms)"),ImpactDuration);
        AddRow(WidgetTree,Box,TEXT("Feedback on solid scenery"),ImpactSurfaces);
        HitReaction=Number(WidgetTree,60.f,600.f,20.f);
        AddRow(WidgetTree,Box,TEXT("Ordinary hit reaction duration (ms)"),HitReaction);
        Knockback=Number(WidgetTree,0.f,200.f,5.f);
        AddRow(WidgetTree,Box,TEXT("Enemy knockback distance (cm)"),Knockback);
        Add(Box,Label(WidgetTree,TEXT("Directional push on confirmed nonlethal sword hits. 65 cm default, 0 off; walls stop the push."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("Visual only; aim and damage are unchanged. Applies to the next strike."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / FIRST PERSON SWORD"),13,Muted));
        FPPSwordSize=Number(WidgetTree,.4f,1.f,.02f);FPPSwordMotion=Number(WidgetTree,0.f,1.f,.05f);
        FPPSwordRight=Number(WidgetTree,10.f,42.f,1.f);FPPSwordDown=Number(WidgetTree,10.f,42.f,1.f);
        AddRow(WidgetTree,Box,TEXT("Sword visual size"),FPPSwordSize);
        AddRow(WidgetTree,Box,TEXT("Authored motion amount"),FPPSwordMotion);
        AddRow(WidgetTree,Box,TEXT("Sword right offset (cm)"),FPPSwordRight);
        AddRow(WidgetTree,Box,TEXT("Sword down offset (cm)"),FPPSwordDown);
        Add(Box,Label(WidgetTree,TEXT("First-person presentation only. The real blade and hit geometry are unchanged."),13,Muted));
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / COMBAT AUDIO"),13,Muted));
        SwordSwingVolume=Number(WidgetTree,0.f,1.5f,.05f);SwordImpactVolume=Number(WidgetTree,0.f,1.5f,.05f);SwordChargeVolume=Number(WidgetTree,0.f,1.5f,.05f);
        AddRow(WidgetTree,Box,TEXT("Sword swing volume"),SwordSwingVolume);
        AddRow(WidgetTree,Box,TEXT("Impact sound volume"),SwordImpactVolume);
        AddRow(WidgetTree,Box,TEXT("Charge & release volume"),SwordChargeVolume);
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / HUD"),13,Muted));
        HudLength=Number(WidgetTree,.65f,1.6f,.05f);
        AddRow(WidgetTree,Box,TEXT("Player HP & stamina length (1 = default)"),HudLength);
        Add(Box,Label(WidgetTree,TEXT("Drag or enter a value. Changes width only; enemy bars remain unchanged."),13,Muted));
        Status=Label(WidgetTree,TEXT("Mouse, combat feedback, audio, HUD and first-person sword settings apply immediately. Charge controls require fresh press after closing. Graphics remains draft."),13,Muted);Add(Box,Status);
        auto* Actions=WidgetTree->ConstructWidget<UHorizontalBox>();
        auto* ResetButton=WidgetTree->ConstructWidget<UButton>();ResetButton->AddChild(Label(WidgetTree,TEXT("RESET DRAFT"),14,Text));Actions->AddChildToHorizontalBox(ResetButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* ApplyButton=WidgetTree->ConstructWidget<UButton>();ApplyButton->SetBackgroundColor(FLinearColor(.20f,.34f,.16f));ApplyButton->AddChild(Label(WidgetTree,TEXT("APPLY"),14,Text));Actions->AddChildToHorizontalBox(ApplyButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));Add(Box,Actions);
        auto* BackButton=WidgetTree->ConstructWidget<UButton>();BackButton->AddChild(Label(WidgetTree,TEXT("BACK / ESC"),14,Text));Add(Box,BackButton);BackButton->OnClicked.AddDynamic(this,&ULSSettingsMenu::CloseOptions);
        SensSlider->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SensChanged);
        SensNumber->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SensChanged);
        RefDPI->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::RefDPIChanged);
        GameDPI->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::GameDPIChanged);
        FOVNumber->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FOVChanged);
        Invert->OnCheckStateChanged.AddDynamic(this,&ULSSettingsMenu::InvertChanged);
        ImpactIntensity->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ImpactIntensityChanged);
        ImpactDuration->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ImpactDurationChanged);
        ImpactSurfaces->OnCheckStateChanged.AddDynamic(this,&ULSSettingsMenu::ImpactSurfacesChanged);
        FPPSwordSize->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FPPSwordSizeChanged);
        FPPSwordMotion->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FPPSwordMotionChanged);
        FPPSwordRight->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FPPSwordRightChanged);
        FPPSwordDown->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FPPSwordDownChanged);
        SwordSwingVolume->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SwordSwingVolumeChanged);
        SwordImpactVolume->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SwordImpactVolumeChanged);
        SwordChargeVolume->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SwordChargeVolumeChanged);
        HudLength->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::HudLengthChanged);
        ParryWindow->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ParryWindowChanged);
        ParrySlider->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ParryWindowChanged);
        ParryAssistRadius->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ParryAssistRadiusChanged);
        ParryStun->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ParryStunChanged);
        ParryFeedback->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ParryFeedbackChanged);
        SkillMinCharge->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SkillMinChargeChanged);
        SkillFullCharge->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SkillFullChargeChanged);
        FPSLimit->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FPSLimitChanged);
        TimeScale->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::TimeScaleChanged);
        SlashSeconds->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SlashSecondsChanged);
        ClashInitiative->OnCheckStateChanged.AddDynamic(this,&ULSSettingsMenu::ClashInitiativeChanged);
        ClashPlayerMass->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashPlayerMassChanged);
        ClashEnemyMass->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashEnemyMassChanged);
        ClashMomentum->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashMomentumChanged);
        ClashPhase->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashPhaseChanged);
        ClashDead->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashDeadChanged);
        ClashRecoil->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashRecoilChanged);
        ClashFastMS->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashFastMSChanged);
        ClashNeutralMS->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashNeutralMSChanged);
        ClashSlowMS->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ClashSlowMSChanged);
        BacktrackMS->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::BacktrackChanged);
        HitReaction->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::HitReactionChanged);
        Knockback->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::KnockbackChanged);
        DashDistance->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::DashDistanceChanged);
        DashCost->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::DashCostChanged);
        MovementSpeed->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::MovementSpeedChanged);
        SprintSpeed->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SprintSpeedChanged);
        SprintCost->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SprintCostChanged);
        SwordReach->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SwordReachChanged);
        SwordRadius->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SwordRadiusChanged);
        HealthRegen->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::HealthRegenChanged);
        HealthDelay->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::HealthDelayChanged);
        Graphics->OnSelectionChanged.AddDynamic(this,&ULSSettingsMenu::GraphicsChanged);
        ChargeControls->OnSelectionChanged.AddDynamic(this,&ULSSettingsMenu::ChargeControlsChanged);
        ResetButton->OnClicked.AddDynamic(this,&ULSSettingsMenu::ResetOptions);
        ApplyButton->OnClicked.AddDynamic(this,&ULSSettingsMenu::ApplyOptions);
    }
    return Super::RebuildWidget();
}
void ULSSettingsMenu::NativeConstruct()
{
    Super::NativeConstruct();Draft=ULSOptionsLibrary::LoadOptions();Refresh();
}
void ULSSettingsMenu::Refresh()
{
    if(!ClashInitiative||!ClashPlayerMass||!ClashEnemyMass||!ClashMomentum||!ClashPhase||!ClashDead||!ClashRecoil||!ClashFastMS||!ClashNeutralMS||!ClashSlowMS)return;
    if(!SensSlider||!SensNumber||!RefDPI||!GameDPI||!Invert||!FOVNumber||!Graphics||!ImpactIntensity||!ImpactDuration||!ImpactSurfaces||!FPPSwordSize||!FPPSwordMotion||!FPPSwordRight||!FPPSwordDown||!SwordSwingVolume||!SwordImpactVolume||!SwordChargeVolume||!ChargeControls||!HudLength||!ParryWindow||!ParrySlider||!ParryAssistRadius||!ParryStun||!ParryFeedback||!SkillMinCharge||!SkillFullCharge||!FPSLimit||!TimeScale||!SlashSeconds||!BacktrackMS||!HitReaction||!SwordReach||!SwordRadius||!HealthRegen||!HealthDelay||!DashDistance||!DashCost||!MovementSpeed||!SprintSpeed||!SprintCost||!Knockback)return;
    bRefreshing=true;
    SensSlider->SetValue(FMath::Min(10.f,Draft.CS2Sensitivity));SensNumber->SetValue(Draft.CS2Sensitivity);
    RefDPI->SetValue(Draft.ReferenceDPI);GameDPI->SetValue(Draft.ActualDPI);
    Invert->SetIsChecked(Draft.bInvertY);FOVNumber->SetValue(Draft.FOV);
    ImpactIntensity->SetValue(Draft.ImpactShakeIntensity);ImpactDuration->SetValue(Draft.ImpactShakeDurationMS);ImpactSurfaces->SetIsChecked(Draft.bImpactShakeOnSurfaces);
    FPPSwordSize->SetValue(Draft.FirstPersonSwordSize);FPPSwordMotion->SetValue(Draft.FirstPersonSwordMotion);
    FPPSwordRight->SetValue(Draft.FirstPersonSwordRightCM);FPPSwordDown->SetValue(Draft.FirstPersonSwordDownCM);
    SwordSwingVolume->SetValue(Draft.SwordSwingVolume);SwordImpactVolume->SetValue(Draft.SwordImpactVolume);SwordChargeVolume->SetValue(Draft.SwordChargeVolume);
    HudLength->SetValue(Draft.PlayerHudLength);
    ParryWindow->SetValue(Draft.ParryWindowMS);ParrySlider->SetValue(Draft.ParryWindowMS);
    ParryAssistRadius->SetValue(Draft.ParryAssistRadiusCM);
    ParryStun->SetValue(Draft.ParryStunMS);ParryFeedback->SetValue(Draft.ParryFeedbackIntensity);
    SkillMinCharge->SetValue(Draft.SkillMinimumChargeMS);SkillFullCharge->SetValue(Draft.SkillFullChargeMS);
    TimeScale->SetValue(Draft.ExperimentalTimeScale);
    SlashSeconds->SetValue(Draft.ExperimentalSlashSeconds);
    ClashInitiative->SetIsChecked(Draft.bClashInitiative);
    ClashPlayerMass->SetValue(Draft.ClashPlayerMass);
    ClashEnemyMass->SetValue(Draft.ClashEnemyMass);
    ClashMomentum->SetValue(Draft.ClashMomentum);
    ClashPhase->SetValue(Draft.ClashPhase);
    ClashDead->SetValue(Draft.ClashDead);
    ClashRecoil->SetValue(Draft.ClashRecoil);
    ClashFastMS->SetValue(Draft.ClashFastMS);
    ClashNeutralMS->SetValue(Draft.ClashNeutralMS);
    ClashSlowMS->SetValue(Draft.ClashSlowMS);
    BacktrackMS->SetValue(Draft.ExperimentalBacktrackMS);
    FPSLimit->SetValue(Draft.MaxFPS);HitReaction->SetValue(Draft.HitReactionMS);Knockback->SetValue(Draft.EnemyKnockbackCM);
    DashDistance->SetValue(Draft.DashDistanceCM);DashCost->SetValue(Draft.DashStaminaCost);
    MovementSpeed->SetValue(Draft.MovementSpeedMultiplier);SprintSpeed->SetValue(Draft.SprintMultiplier);SprintCost->SetValue(Draft.SprintStaminaPerSecond);
    SwordReach->SetValue(Draft.SwordReachMultiplier);SwordRadius->SetValue(Draft.SwordHitboxRadiusCM);
    HealthRegen->SetValue(Draft.HealthRegenPerSecond);HealthDelay->SetValue(Draft.HealthRegenDelaySeconds);
    Graphics->SetSelectedOption(Draft.GraphicsProfile==ELSGraphicsProfile::Laptop?TEXT("Laptop"):TEXT("Cinematic"));
    ChargeControls->SetSelectedOption(ChargeName(Draft.ChargeInputMode));
    bRefreshing=false;RefreshMatch();
}
void ULSSettingsMenu::RefreshMatch()
{
    float EDPI,CM,Yaw,Pitch;
    if(MatchReadout&&ULSOptionsLibrary::GetMouseMatch(Draft,EDPI,CM,Yaw,Pitch))
        MatchReadout->SetText(FText::FromString(FString::Printf(TEXT("%.2f cm / 360   |   %.0f eDPI"),CM,EDPI)));
}
void ULSSettingsMenu::SensChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.CS2Sensitivity=FMath::Clamp(V,.01f,25.f);bRefreshing=true;SensSlider->SetValue(FMath::Min(10.f,Draft.CS2Sensitivity));SensNumber->SetValue(Draft.CS2Sensitivity);bRefreshing=false;RefreshMatch();}}
void ULSSettingsMenu::RefDPIChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.ReferenceDPI=FMath::RoundToInt(FMath::Clamp(V,100.f,32000.f));RefreshMatch();}}
void ULSSettingsMenu::GameDPIChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.ActualDPI=FMath::RoundToInt(FMath::Clamp(V,100.f,32000.f));RefreshMatch();}}
void ULSSettingsMenu::FOVChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.FOV=FMath::Clamp(V,60.f,120.f);}
void ULSSettingsMenu::InvertChanged(bool V){if(!bRefreshing)Draft.bInvertY=V;}
void ULSSettingsMenu::ImpactIntensityChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ImpactShakeIntensity=FMath::Clamp(V,0.f,2.f);}
void ULSSettingsMenu::ImpactDurationChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ImpactShakeDurationMS=FMath::RoundToInt(FMath::Clamp(V,60.f,250.f));}
void ULSSettingsMenu::ImpactSurfacesChanged(bool V){if(!bRefreshing)Draft.bImpactShakeOnSurfaces=V;}
void ULSSettingsMenu::FPPSwordSizeChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.FirstPersonSwordSize=FMath::Clamp(V,.4f,1.f);}
void ULSSettingsMenu::FPPSwordMotionChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.FirstPersonSwordMotion=FMath::Clamp(V,0.f,1.f);}
void ULSSettingsMenu::FPPSwordRightChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.FirstPersonSwordRightCM=FMath::Clamp(V,10.f,42.f);}
void ULSSettingsMenu::FPPSwordDownChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.FirstPersonSwordDownCM=FMath::Clamp(V,10.f,42.f);}
void ULSSettingsMenu::SwordSwingVolumeChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.SwordSwingVolume=FMath::Clamp(V,0.f,1.5f);}
void ULSSettingsMenu::SwordImpactVolumeChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.SwordImpactVolume=FMath::Clamp(V,0.f,1.5f);}
void ULSSettingsMenu::SwordChargeVolumeChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.SwordChargeVolume=FMath::Clamp(V,0.f,1.5f);}
void ULSSettingsMenu::HudLengthChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.PlayerHudLength=FMath::Clamp(V,.65f,1.6f);}
void ULSSettingsMenu::ParryWindowChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.ParryWindowMS=FMath::RoundToInt(FMath::Clamp(V,60.f,400.f));bRefreshing=true;ParryWindow->SetValue(Draft.ParryWindowMS);ParrySlider->SetValue(Draft.ParryWindowMS);bRefreshing=false;}}
void ULSSettingsMenu::ParryAssistRadiusChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ParryAssistRadiusCM=FMath::Clamp(V,0.f,120.f);}
void ULSSettingsMenu::ParryStunChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ParryStunMS=FMath::RoundToInt(FMath::Clamp(V,200.f,2000.f));}
void ULSSettingsMenu::ParryFeedbackChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ParryFeedbackIntensity=FMath::Clamp(V,0.f,1.5f);}
void ULSSettingsMenu::KnockbackChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.EnemyKnockbackCM=FMath::Clamp(V,0.f,200.f);}
void ULSSettingsMenu::DashDistanceChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.DashDistanceCM=FMath::RoundToInt(FMath::Clamp(V,100.f,700.f));}
void ULSSettingsMenu::DashCostChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.DashStaminaCost=FMath::RoundToInt(FMath::Clamp(V,0.f,40.f));}
void ULSSettingsMenu::MovementSpeedChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.MovementSpeedMultiplier=FMath::Clamp(V,.5f,2.f);}
void ULSSettingsMenu::SprintSpeedChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.SprintMultiplier=FMath::Clamp(V,1.f,2.5f);}
void ULSSettingsMenu::SprintCostChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.SprintStaminaPerSecond=FMath::RoundToInt(FMath::Clamp(V,0.f,40.f));}
void ULSSettingsMenu::SkillMinChargeChanged(float V)
{
    if(bRefreshing||!FMath::IsFinite(V))return;
    Draft.SkillMinimumChargeMS=FMath::RoundToInt(FMath::Clamp(V,160.f,600.f));
    Draft.SkillFullChargeMS=FMath::Max(Draft.SkillFullChargeMS,Draft.SkillMinimumChargeMS+40);
    bRefreshing=true;SkillMinCharge->SetValue(Draft.SkillMinimumChargeMS);SkillFullCharge->SetValue(Draft.SkillFullChargeMS);bRefreshing=false;
}
void ULSSettingsMenu::SkillFullChargeChanged(float V)
{
    if(bRefreshing||!FMath::IsFinite(V))return;
    Draft.SkillFullChargeMS=FMath::Max(FMath::RoundToInt(FMath::Clamp(V,300.f,1600.f)),Draft.SkillMinimumChargeMS+40);
    bRefreshing=true;SkillFullCharge->SetValue(Draft.SkillFullChargeMS);bRefreshing=false;
}
void ULSSettingsMenu::FPSLimitChanged(float V)
{
    if(bRefreshing||!FMath::IsFinite(V))return;
    const int32 N=FMath::RoundToInt(FMath::Clamp(V,0.f,500.f));
    Draft.MaxFPS=N==0?0:FMath::Max(20,N);
    bRefreshing=true;FPSLimit->SetValue(Draft.MaxFPS);bRefreshing=false;
}
void ULSSettingsMenu::TimeScaleChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.ExperimentalTimeScale=FMath::Clamp(V,.25f,1.f);}
void ULSSettingsMenu::SlashSecondsChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.ExperimentalSlashSeconds=FMath::Clamp(V,.7f,1.65f);}
void ULSSettingsMenu::ClashInitiativeChanged(bool V){if(!bRefreshing)Draft.bClashInitiative=V;}
void ULSSettingsMenu::ClashPlayerMassChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashPlayerMass=FMath::Clamp(V,0.25f,4.0f);}
void ULSSettingsMenu::ClashEnemyMassChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashEnemyMass=FMath::Clamp(V,0.25f,4.0f);}
void ULSSettingsMenu::ClashMomentumChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashMomentum=FMath::Clamp(V,0.25f,2.0f);}
void ULSSettingsMenu::ClashPhaseChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashPhase=FMath::Clamp(V,0.0f,0.5f);}
void ULSSettingsMenu::ClashDeadChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashDead=FMath::Clamp(V,0.0f,0.5f);}
void ULSSettingsMenu::ClashRecoilChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashRecoil=FMath::Clamp(V,0.0f,2.0f);}
void ULSSettingsMenu::ClashFastMSChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashFastMS=FMath::Clamp(V,100.0f,175.0f);}
void ULSSettingsMenu::ClashNeutralMSChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashNeutralMS=FMath::Clamp(V,180.0f,300.0f);}
void ULSSettingsMenu::ClashSlowMSChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ClashSlowMS=FMath::Clamp(V,310.0f,900.0f);}
void ULSSettingsMenu::BacktrackChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.ExperimentalBacktrackMS=FMath::Clamp(V,0.f,200.f);}
void ULSSettingsMenu::HitReactionChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.HitReactionMS=FMath::RoundToInt(FMath::Clamp(V,60.f,600.f));}
void ULSSettingsMenu::SwordReachChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.SwordReachMultiplier=FMath::Clamp(V,.8f,1.6f);}
void ULSSettingsMenu::SwordRadiusChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.SwordHitboxRadiusCM=FMath::Clamp(V,3.f,15.f);}
void ULSSettingsMenu::HealthRegenChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.HealthRegenPerSecond=FMath::Clamp(V,0.f,2.f);}
void ULSSettingsMenu::HealthDelayChanged(float V)
{if(!bRefreshing&&FMath::IsFinite(V))Draft.HealthRegenDelaySeconds=FMath::Clamp(V,0.f,15.f);}
void ULSSettingsMenu::GraphicsChanged(FString Item,ESelectInfo::Type SelectionType){(void)SelectionType;if(!bRefreshing)Draft.GraphicsProfile=Item==TEXT("Cinematic")?ELSGraphicsProfile::Cinematic:ELSGraphicsProfile::Laptop;}
void ULSSettingsMenu::ChargeControlsChanged(FString Item,ESelectInfo::Type SelectionType)
{
    (void)SelectionType;if(bRefreshing)return;
    if(Item==ChargeName(ELSChargeInputMode::HoldLMB))Draft.ChargeInputMode=ELSChargeInputMode::HoldLMB;
    else if(Item==ChargeName(ELSChargeInputMode::LegacyChord))Draft.ChargeInputMode=ELSChargeInputMode::LegacyChord;
    else if(Item==ChargeName(ELSChargeInputMode::DedicatedKey))Draft.ChargeInputMode=ELSChargeInputMode::DedicatedKey;
}
void ULSSettingsMenu::ResetOptions(){Draft=FLSOptions{};Refresh();if(Status)Status->SetText(FText::FromString(TEXT("Defaults loaded into draft. Apply to save.")));}
void ULSSettingsMenu::ApplyOptions(){const bool OK=ULSOptionsLibrary::SaveOptions(Draft);if(Status)Status->SetText(FText::FromString(OK?TEXT("Settings saved. Charge controls apply on return to game after releasing keys. Graphics remains draft."):TEXT("Invalid settings; nothing saved.")));}

FReply ULSSettingsMenu::NativeOnPreviewKeyDown(const FGeometry& InGeometry,const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == EKeys::Escape) { CloseOptions(); return FReply::Handled(); }
    return Super::NativeOnPreviewKeyDown(InGeometry,InKeyEvent);
}
void ULSSettingsMenu::CloseOptions(){OnCloseRequested.Broadcast();}
