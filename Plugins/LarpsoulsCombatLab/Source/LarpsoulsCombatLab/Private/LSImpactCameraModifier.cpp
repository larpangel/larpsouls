#include "LSImpactCameraModifier.h"
#include "Camera/CameraTypes.h"
#include "larpsouls/impact_feedback.hpp"

ULSImpactCameraModifier::ULSImpactCameraModifier(){Priority=200;bExclusive=false;}
void ULSImpactCameraModifier::Trigger(float InStrength,float InDuration,bool bInSkill)
{
    ResetPulse();
    if(!FMath::IsFinite(InStrength)||!FMath::IsFinite(InDuration)||InStrength<=0.f)return;
    Strength=FMath::Clamp(static_cast<double>(InStrength),0.,2.);
    Duration=FMath::Clamp(static_cast<double>(InDuration),.06,.25);
    Elapsed=0.;bSkill=bInSkill;
}
void ULSImpactCameraModifier::ResetPulse(){Elapsed=Duration=Strength=0.;bSkill=false;}
bool ULSImpactCameraModifier::ModifyCamera(float DeltaTime,FMinimalViewInfo& InOutPOV)
{
    if(Strength<=0.||Duration<=0.)return false;
    if(!FMath::IsFinite(DeltaTime)||DeltaTime<0.f){ResetPulse();return false;}
    Elapsed+=DeltaTime;
    if(Elapsed>=Duration){ResetPulse();return false;}
    const auto Offset=larpsouls::combat::impact::sample(Elapsed,Duration,Strength,bSkill);
    InOutPOV.Location+=InOutPOV.Rotation.RotateVector(FVector(0.,Offset.right_cm,Offset.up_cm));
    InOutPOV.Rotation.Roll+=Offset.roll_deg;
    return false; // allow the remaining camera modifiers
}
