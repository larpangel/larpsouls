#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "LSSwordAnimInstance.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;
class FLSSwordPoseProxy;

// Native, original sword locomotion graph; no dependency on the template boxing graph.
UCLASS(Transient)
class LARPSOULSCOMBATLAB_API ULSSwordAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    static bool Preflight(USkeletalMeshComponent* Mesh);
    static const FName SwordSlot;
    bool IsAuthored() const { return Sequences.Num()==13; }
    bool IsReady() const { return IsAuthored()||Sequences.Num()==29; }
    UAnimSequence* AttackClip(bool bSkill) const;
    void SetCombatVisualState(bool bSprint,bool bCharge,bool bAttack);
    virtual void NativeInitializeAnimation() override;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
private:
    friend class FLSSwordPoseProxy;
    UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Sequences;
    bool bSprintVisual=false,bChargeVisual=false,bAttackVisual=false;
};
