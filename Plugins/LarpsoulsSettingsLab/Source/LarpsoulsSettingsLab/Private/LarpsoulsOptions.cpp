#include "LarpsoulsOptions.h"
#include "LarpsoulsMouseMath.h"
#include "Modules/ModuleManager.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl,LarpsoulsSettingsLab)
namespace {
    larpsouls::settings::MouseProfile ToProfile(const FLSOptions& O)
    {
        return {O.CS2Sensitivity,static_cast<double>(O.ReferenceDPI),static_cast<double>(O.ActualDPI),
            O.CS2Yaw,O.CS2Pitch,O.bInvertY};
    }
}

FLSOptions ULSOptionsLibrary::LoadOptions()
{
    const FLSOptions& O=GetDefault<ULSOptionsStore>()->Options;
    return IsValidOptions(O)?O:FLSOptions{};
}
bool ULSOptionsLibrary::IsValidOptions(const FLSOptions& O)
{
    return larpsouls::settings::valid(ToProfile(O)) && FMath::IsFinite(O.FOV) &&
        O.FOV>=60.0f && O.FOV<=120.0f &&
        (O.MaxFPS==0||(O.MaxFPS>=20&&O.MaxFPS<=500))&&
        FMath::IsFinite(O.ExperimentalTimeScale)&&O.ExperimentalTimeScale>=.25f&&O.ExperimentalTimeScale<=1.f&&
        FMath::IsFinite(O.ExperimentalSlashSeconds)&&O.ExperimentalSlashSeconds>=.7f&&O.ExperimentalSlashSeconds<=1.65f&&
        FMath::IsFinite(O.ClashPlayerMass)&&O.ClashPlayerMass>=0.25f&&O.ClashPlayerMass<=4.0f&&
        FMath::IsFinite(O.ClashEnemyMass)&&O.ClashEnemyMass>=0.25f&&O.ClashEnemyMass<=4.0f&&
        FMath::IsFinite(O.ClashMomentum)&&O.ClashMomentum>=0.25f&&O.ClashMomentum<=2.0f&&
        FMath::IsFinite(O.ClashPhase)&&O.ClashPhase>=0.0f&&O.ClashPhase<=0.5f&&
        FMath::IsFinite(O.ClashDead)&&O.ClashDead>=0.0f&&O.ClashDead<=0.5f&&
        FMath::IsFinite(O.ClashRecoil)&&O.ClashRecoil>=0.0f&&O.ClashRecoil<=2.0f&&
        FMath::IsFinite(O.ClashFastMS)&&O.ClashFastMS>=100.0f&&O.ClashFastMS<=175.0f&&
        FMath::IsFinite(O.ClashNeutralMS)&&O.ClashNeutralMS>=180.0f&&O.ClashNeutralMS<=300.0f&&
        FMath::IsFinite(O.ClashSlowMS)&&O.ClashSlowMS>=310.0f&&O.ClashSlowMS<=900.0f&&
        FMath::IsFinite(O.ExperimentalBacktrackMS)&&O.ExperimentalBacktrackMS>=0.f&&O.ExperimentalBacktrackMS<=200.f&&
        O.HitReactionMS>=60&&O.HitReactionMS<=600&&
        O.DashDistanceCM>=100&&O.DashDistanceCM<=700&&
        O.DashStaminaCost>=0&&O.DashStaminaCost<=40&&
        FMath::IsFinite(O.MovementSpeedMultiplier)&&O.MovementSpeedMultiplier>=.5f&&O.MovementSpeedMultiplier<=2.f&&
        FMath::IsFinite(O.SprintMultiplier)&&O.SprintMultiplier>=1.f&&O.SprintMultiplier<=2.5f&&
        O.SprintStaminaPerSecond>=0&&O.SprintStaminaPerSecond<=40&&
        FMath::IsFinite(O.SwordReachMultiplier)&&O.SwordReachMultiplier>=.8f&&O.SwordReachMultiplier<=1.6f&&
        FMath::IsFinite(O.SwordHitboxRadiusCM)&&O.SwordHitboxRadiusCM>=3.f&&O.SwordHitboxRadiusCM<=15.f&&
        FMath::IsFinite(O.EnemyKnockbackCM)&&O.EnemyKnockbackCM>=0.f&&O.EnemyKnockbackCM<=200.f&&
        FMath::IsFinite(O.HealthRegenPerSecond)&&O.HealthRegenPerSecond>=0.f&&O.HealthRegenPerSecond<=2.f&&
        FMath::IsFinite(O.HealthRegenDelaySeconds)&&O.HealthRegenDelaySeconds>=0.f&&O.HealthRegenDelaySeconds<=15.f&&
        FMath::IsFinite(O.ImpactShakeIntensity) && O.ImpactShakeIntensity>=0.f && O.ImpactShakeIntensity<=2.f &&
        O.ImpactShakeDurationMS>=60 && O.ImpactShakeDurationMS<=250 &&
        FMath::IsFinite(O.FirstPersonSwordSize) && O.FirstPersonSwordSize>=.4f && O.FirstPersonSwordSize<=1.f &&
        FMath::IsFinite(O.FirstPersonSwordMotion) && O.FirstPersonSwordMotion>=0.f && O.FirstPersonSwordMotion<=1.f &&
        FMath::IsFinite(O.FirstPersonSwordRightCM) && O.FirstPersonSwordRightCM>=10.f && O.FirstPersonSwordRightCM<=42.f &&
        FMath::IsFinite(O.FirstPersonSwordDownCM) && O.FirstPersonSwordDownCM>=10.f && O.FirstPersonSwordDownCM<=42.f &&
        FMath::IsFinite(O.SwordSwingVolume)&&O.SwordSwingVolume>=0.f&&O.SwordSwingVolume<=1.5f&&
        FMath::IsFinite(O.SwordImpactVolume)&&O.SwordImpactVolume>=0.f&&O.SwordImpactVolume<=1.5f&&
        FMath::IsFinite(O.SwordChargeVolume)&&O.SwordChargeVolume>=0.f&&O.SwordChargeVolume<=1.5f&&
        FMath::IsFinite(O.PlayerHudLength)&&O.PlayerHudLength>=.65f&&O.PlayerHudLength<=1.6f&&
        O.ParryWindowMS>=60&&O.ParryWindowMS<=400&&
        FMath::IsFinite(O.ParryAssistRadiusCM)&&O.ParryAssistRadiusCM>=0.f&&O.ParryAssistRadiusCM<=120.f&&
        O.ParryStunMS>=200&&O.ParryStunMS<=2000&&
        O.SkillMinimumChargeMS>=160&&O.SkillMinimumChargeMS<=600&&
        O.SkillFullChargeMS>=300&&O.SkillFullChargeMS<=1600&&O.SkillFullChargeMS>=O.SkillMinimumChargeMS+40&&
        FMath::IsFinite(O.ParryFeedbackIntensity)&&O.ParryFeedbackIntensity>=0.f&&O.ParryFeedbackIntensity<=1.5f&&
        (O.ChargeInputMode==ELSChargeInputMode::DedicatedKey||O.ChargeInputMode==ELSChargeInputMode::HoldLMB||O.ChargeInputMode==ELSChargeInputMode::LegacyChord)&&
        (O.GraphicsProfile==ELSGraphicsProfile::Laptop||O.GraphicsProfile==ELSGraphicsProfile::Cinematic);
}
bool ULSOptionsLibrary::SaveOptions(const FLSOptions& O)
{
    if(!IsValidOptions(O))return false;
    ULSOptionsStore* Store=GetMutableDefault<ULSOptionsStore>();
    Store->Options=O;
    Store->SaveConfig();
    ApplyFrameRateLimit(O.MaxFPS);
    if(auto* Slash=IConsoleManager::Get().FindConsoleVariable(TEXT("ls.SlashSpeed")))
        Slash->SetWithCurrentPriority(0.f,NAME_None,ECVF_SetByConsole,ECVF_SetByGameSetting);
    return true;
}
bool ULSOptionsLibrary::ApplyFrameRateLimit(int32 Limit)
{
    if(Limit!=0&&(Limit<20||Limit>500))return false;
    if(GEngine)
        if(auto* Settings=GEngine->GetGameUserSettings())Settings->SetFrameRateLimit(float(Limit));
    auto* Cap=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
    if(!Cap)return false;
    // A deliberate setting change overrides the old local playtest console cap,
    // without applying unrelated graphics presets or changing VSync.
    Cap->SetWithCurrentPriority(float(Limit),NAME_None,ECVF_SetByConsole,ECVF_SetByGameSetting);
    const bool Applied=FMath::IsNearlyEqual(Cap->GetFloat(),float(Limit));
    UE_LOG(LogTemp,Log,TEXT("LSDisplay: MaxFPS requested=%d effective=%.0f applied=%d"),Limit,Cap->GetFloat(),Applied?1:0);
    return Applied;
}
bool ULSOptionsLibrary::GetMouseMatch(const FLSOptions& O,float& EDPI,float& CM,float& Yaw,float& Pitch)
{
    EDPI=CM=Yaw=Pitch=0.0f;
    const auto Match=larpsouls::settings::match(ToProfile(O));
    if(!Match)return false;
    EDPI=Match->edpi;CM=Match->cm_per_turn;Yaw=Match->yaw_deg_per_count;Pitch=Match->pitch_deg_per_count;
    return true;
}
bool ULSOptionsLibrary::MapRawMouseCounts(const FLSOptions& O,FVector2D Counts,FVector2D& Degrees)
{
    Degrees=FVector2D::ZeroVector;
    const auto D=larpsouls::settings::raw_rotation(ToProfile(O),Counts.X,Counts.Y);
    if(!D)return false;
    Degrees=FVector2D(D->yaw,D->pitch);
    return true;
}
bool ULSOptionsLibrary::CalculateInputMultipliers(const FLSOptions& O,float BaseYaw,float BasePitch,FVector2D& Multipliers)
{
    Multipliers=FVector2D::ZeroVector;
    const auto M=larpsouls::settings::multiplier(ToProfile(O),{BaseYaw,BasePitch});
    if(!M)return false;
    Multipliers=FVector2D(M->yaw,M->pitch);
    return true;
}
