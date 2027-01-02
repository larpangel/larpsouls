#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "LSImpactCameraModifier.generated.h"

// A bounded cosmetic pulse applied after the camera's normal solve.
// Not a control-rotation modifier; never changes input scaling or hit geometry.
UCLASS(Transient)
class ULSImpactCameraModifier : public UCameraModifier
{
    GENERATED_BODY()
public:
    ULSImpactCameraModifier();
    void Trigger(float InStrength,float InDuration,bool bInSkill);
    void ResetPulse();
protected:
    virtual bool ModifyCamera(float DeltaTime,FMinimalViewInfo& InOutPOV) override;
private:
    double Elapsed=0.,Duration=0.,Strength=0.;
    bool bSkill=false;
};
