#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "LSSwordAnimInstance.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;
class FLSSwordPoseProxy;
struct FLSGuardPoseCandidate { FTransform Hand=FTransform::Identity; FVector EnemyBase=FVector::ZeroVector,EnemyTip=FVector::ZeroVector; bool bWide=false,bHighDiagonal=false; FVector VisualDir=FVector::ZeroVector,VisualUp=FVector::ZeroVector;
    FVector NextBase=FVector::ZeroVector,NextTip=FVector::ZeroVector;
    double ForecastPhase=-1.;
};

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
    UAnimSequence* AttackClip(bool bSkill,bool bAlternate=false) const;
    bool HasAlternateAttack() const { return IsAuthored()&&AlternateAttack!=nullptr; }
    void SetCombatVisualState(bool bSprint,bool bCharge,bool bAttack);
    bool HasDefensePose() const { return DefensePose!=nullptr; }
    void SetDefenseVisualState(bool bHeld,float SuccessAge);
    const UAnimSequence* SteelClip() const { return SteelSource.Get(); }
    void SetSteelSource(UAnimSequence* Clip);
    // HandWorld is the right hand bone at the instant of steel contact.
    void BeginSteelContact(const FTransform& HandWorld,const FVector& OutwardWorld,float HoldSeconds,float RetreatCM,double Phase,bool bBind=false,bool bHighGuard=false,const FTransform* HighGuardVisual=nullptr,float RecoverySeconds=0.f);
    bool IsSteelBindPoseActive() const { return bSteelBind&&SteelAge<SteelHold; }
    bool HoldsGuardContactPose() const { return SteelPhase<0.&&SteelAge<SteelHold+.16f; }
    void SetSteelBindOffset(const FVector& Offset);
    bool GetGuardReferenceHand(FTransform& OutWorld) const;
    void SetGuardPoseCandidates(const TArray<FLSGuardPoseCandidate>& Candidates,const FTransform& Attachment);
    void SetAdaptiveGuardTarget(const FTransform& HandWorld,float Dt);
    bool CanPlanClashBias() const;
    void SetClashBias(const FVector& WorldOffset,double ETA);
    void ClearAdaptiveGuardTarget(){bAdaptiveGuard=false;}
    void EndSteelBind(const FVector& OutwardWorld,float RetreatCM);
    void DrawSteelError() const;
    FVector SteelTarget() const;
    void CancelSteelContact(){SteelAge=100.f;SteelHold=0.f;bSteelBind=false;bSteelHighGuard=false;bSteelHasGuardVisual=false;SteelBindOffset=FVector::ZeroVector;}
    virtual void NativeInitializeAnimation() override;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
private:
    friend class FLSSwordPoseProxy;
    UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Sequences;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> AlternateAttack;
    UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> JumpClips;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> DefensePose;
    bool bDefenseVisual=false;
    float DefenseSuccessAge=100.f;
    bool bSprintVisual=false,bChargeVisual=false,bAttackVisual=false;
    FTransform SteelWorld=FTransform::Identity,SteelGrip=FTransform::Identity;
    FVector SteelOut=FVector::ZeroVector,SteelBindOffset=FVector::ZeroVector;
    bool bSteelBind=false,bAdaptiveGuard=false,bSteelHighGuard=false,bSteelHasGuardVisual=false;
    FTransform SteelGuardVisualWorld=FTransform::Identity;
    FTransform AdaptiveGuardLocal=FTransform::Identity,GuardCandidateAttachment=FTransform::Identity;
    TArray<FLSGuardPoseCandidate> GuardCandidates;
    uint32 GuardCandidateRevision=0;
    FVector ClashBiasLocal=FVector::ZeroVector;
    double ClashBiasAge=100.,ClashBiasETA=0.;
    bool bClashBiasPlanned=false;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> SteelSource;
    double SteelPhase=-1.,SteelPitch=0.;
    float SteelAge=1.f,SteelHold=0.f,SteelTravel=0.f,SteelFade=.16f;
    bool bSteelTwoHands=false;
};
