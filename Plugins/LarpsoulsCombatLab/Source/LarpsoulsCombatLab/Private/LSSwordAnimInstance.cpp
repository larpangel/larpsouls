#include "LSSwordAnimInstance.h"
#include "LSWeaponVisualSettings.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

const FName ULSSwordAnimInstance::SwordSlot(TEXT("SwordUpper"));
namespace
{
constexpr int32 Idle=0,Draw=1,Charge=2,Slash=3,Skill=4,FirstGait=5;
const FName ReactionSlot(TEXT("DefaultSlot"));
const TCHAR* Gaits[]={TEXT("Walk"),TEXT("Run"),TEXT("Sprint")};
const TCHAR* Directions[]={TEXT("F"),TEXT("FR"),TEXT("R"),TEXT("BR"),TEXT("B"),TEXT("BL"),TEXT("L"),TEXT("FL")};
const double Strides[]={96.,130.,148.};
// Measured planted-foot displacement per normalized clip cycle, on the retargeted rig.
const double AuthoredStrides[2][4]={{376.,550.,388.,409.},{773.,774.,754.,771.}};
const TCHAR* Cardinal[]={TEXT("Fwd"),TEXT("Right"),TEXT("Bwd"),TEXT("Left")};
bool LoadAuthoredClips(USkeleton* Skeleton,TArray<TObjectPtr<UAnimSequence>>& Out)
{
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    if(!S->bPreferAuthoredSword)return false;
    TArray<FString> Names={S->AuthoredIdle,S->AuthoredCharge,S->AuthoredCharge,S->AuthoredNormal,S->AuthoredSkill};
    for(auto* G:{TEXT("Jog"),TEXT("TravelMode")})for(auto* D:Cardinal)
        Names.Add(FString::Printf(TEXT("GS_%s_%s"),G,D));
    // First resolve all clips, then switch atomically. An absent local pack is normal.
    for(const auto& Name:Names)
    {
        const FString Path=FString::Printf(TEXT("/Game/Larpsouls/Animations/AuthoredLocal/%s.%s"),*Name,*Name);
        auto* Clip=LoadObject<UAnimSequence>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        if(!Clip||Clip->GetSkeleton()!=Skeleton||Clip->IsValidAdditive()||Clip->HasRootMotion()||Clip->GetPlayLength()<=0.f)
        {Out.Reset();return false;}
        Out.Add(Clip);
    }
    return Out.Num()==13;
}
UAnimSequence* LoadOptionalAuthored(USkeleton* Skeleton,const FString& Name)
{
    const FString Path=FString::Printf(TEXT("/Game/Larpsouls/Animations/AuthoredLocal/%s.%s"),*Name,*Name);
    auto* Clip=LoadObject<UAnimSequence>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
    return Clip&&Clip->GetSkeleton()==Skeleton&&!Clip->IsValidAdditive()&&!Clip->HasRootMotion()&&Clip->GetPlayLength()>0.f?Clip:nullptr;
}
bool LoadSwordClips(USkeletalMeshComponent* M,TArray<TObjectPtr<UAnimSequence>>& Out)
{
    Out.Reset();
    auto* Asset=M?M->GetSkeletalMeshAsset():nullptr;
    auto* Skeleton=Asset?Asset->GetSkeleton():nullptr;
    if(!Skeleton||M->GetBoneIndex(TEXT("spine_01"))==INDEX_NONE)return false;
    if(LoadAuthoredClips(Skeleton,Out))return true;
    TArray<FString> Names={TEXT("Idle"),TEXT("Draw"),TEXT("Charge"),TEXT("Slash"),TEXT("Skill")};
    for(auto* G:Gaits)for(auto* D:Directions)Names.Add(FString::Printf(TEXT("%s_%s"),G,D));
    for(const auto& Name:Names)
    {
        const FString Base=TEXT("LS_SW5_")+Name;
        const FString Path=FString::Printf(TEXT("/Game/Larpsouls/Animations/SwordV5/%s.%s"),*Base,*Base);
        auto* Clip=LoadObject<UAnimSequence>(nullptr,*Path);
        if(!Clip||Clip->GetSkeleton()!=Skeleton||Clip->IsValidAdditive()||Clip->GetPlayLength()<=0.f){Out.Reset();return false;}
        Out.Add(Clip);
    }
    return Out.Num()==29;
}
void Extract(const UAnimSequence* Clip,double Time,FPoseContext& C)
{
    if(!Clip){C.ResetToRefPose();return;}
    FAnimationPoseData Data(C);
    Clip->GetAnimationPose(Data,FAnimExtractContext(FMath::Clamp(Time,0.,static_cast<double>(Clip->GetPlayLength())),false));
}
// Full mesh-space rotation for the spine branch, with lower-body translation retained.
// Descendants keep local pose rotations; only the root of the masked branch needs
// compensation for the base pelvis orientation.
void UpperOverlay(FPoseContext& Base,const FPoseContext& Upper,float Alpha)
{
    if(Alpha<=KINDA_SMALL_NUMBER)return;
    const auto& Bones=Base.Pose.GetBoneContainer();
    const int32 SpineMesh=Bones.GetPoseBoneIndexForBoneName(TEXT("spine_01"));
    if(SpineMesh==INDEX_NONE)return;
    const FCompactPoseBoneIndex Spine=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineMesh));
    if(Spine.GetInt()==INDEX_NONE)return;
    FCSPose<FCompactPose> BaseCS,UpperCS;
    BaseCS.InitPose(Base.Pose);UpperCS.InitPose(Upper.Pose);
    const auto Parent=Base.Pose.GetParentBoneIndex(Spine);
    if(Parent.GetInt()==INDEX_NONE)return;
    const FQuat Desired=(BaseCS.GetComponentSpaceTransform(Parent).GetRotation().Inverse()*UpperCS.GetComponentSpaceTransform(Spine).GetRotation()).GetNormalized();
    auto& Root=Base.Pose[Spine];
    FTransform RootTarget=Upper.Pose[Spine];
    RootTarget.SetRotation(Desired);
    RootTarget.SetTranslation(Root.GetTranslation()); // preserve pelvis-to-spine anchor
    FTransform Blended;Blended.Blend(Root,RootTarget,Alpha);Root=Blended;
    for(const auto Bone:Base.Pose.ForEachBoneIndex())
    {
        if(Bone==Spine)continue;
        auto P=Base.Pose.GetParentBoneIndex(Bone);
        while(P.GetInt()!=INDEX_NONE&&P!=Spine)P=Base.Pose.GetParentBoneIndex(P);
        if(P==Spine){FTransform V;V.Blend(Base.Pose[Bone],Upper.Pose[Bone],Alpha);Base.Pose[Bone]=V;}
    }
}
// Pitch the actual animated spine branch about the character's lateral axis.
// This drives the hand socket, sword mesh and sampled collision together.
void AimAttack(FPoseContext& Pose,const FVector& Axis,double Pitch)
{
    if(FMath::Abs(Pitch)<.01||Axis.IsNearlyZero())return;
    const auto& Bones=Pose.Pose.GetBoneContainer();
    const int32 SpineMesh=Bones.GetPoseBoneIndexForBoneName(TEXT("spine_01"));
    if(SpineMesh==INDEX_NONE)return;
    const FCompactPoseBoneIndex Spine=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineMesh));
    if(Spine.GetInt()==INDEX_NONE)return;
    const auto Parent=Pose.Pose.GetParentBoneIndex(Spine);
    if(Parent.GetInt()==INDEX_NONE)return;
    FCSPose<FCompactPose> CS;CS.InitPose(Pose.Pose);
    const FQuat ParentRotation=CS.GetComponentSpaceTransform(Parent).GetRotation();
    const FQuat Adjust(Axis.GetSafeNormal(),FMath::DegreesToRadians(-Pitch));
    Pose.Pose[Spine].SetRotation((ParentRotation.Inverse()*Adjust*CS.GetComponentSpaceTransform(Spine).GetRotation()).GetNormalized());
}
}

class FLSSwordPoseProxy final : public FAnimInstanceProxy
{
public:
    explicit FLSSwordPoseProxy(UAnimInstance* I):FAnimInstanceProxy(I){Weights.Init(0.f,25);Weights[0]=1.f;}
protected:
    virtual void Initialize(UAnimInstance* I) override
    {
        FAnimInstanceProxy::Initialize(I);
        RegisterSlotNodeWithAnimInstance(ULSSwordAnimInstance::SwordSlot);
        RegisterSlotNodeWithAnimInstance(ReactionSlot);
    }
    virtual void PreUpdate(UAnimInstance* I,float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(I,Dt);
        auto* A=CastChecked<ULSSwordAnimInstance>(I);
        Clips.Reset();for(const auto& Clip:A->Sequences)Clips.Add(Clip.Get());
        AirClips.Reset();for(const auto& Clip:A->JumpClips)AirClips.Add(Clip.Get());
        AimPitch=0.;AimAxis=FVector::ZeroVector;
        if(auto* P=Cast<ACharacter>(A->TryGetPawnOwner()))
        {
            const auto V=P->GetVelocity();
            Forward=FVector::DotProduct(V,P->GetActorForwardVector());
            Right=FVector::DotProduct(V,P->GetActorRightVector());
            Grounded=P->GetCharacterMovement()&&P->GetCharacterMovement()->IsMovingOnGround();
            Falling=P->GetCharacterMovement()&&P->GetCharacterMovement()->IsFalling();VerticalSpeed=V.Z;
            const auto* Config=GetDefault<ULSWeaponVisualSettings>();
            AimPitch=FMath::Clamp(P->GetControlRotation().GetNormalized().Pitch,-static_cast<double>(Config->AttackAimDownDegrees),static_cast<double>(Config->AttackAimUpDegrees));
            if(auto* Mesh=A->GetSkelMeshComponent())AimAxis=Mesh->GetComponentTransform().InverseTransformVectorNoScale(P->GetActorRightVector()).GetSafeNormal();
        }else{Forward=Right=VerticalSpeed=0.;Grounded=false;Falling=false;}
        const bool NewAuthored=A->IsAuthored();
        if(NewAuthored!=Authored)
        {
            Authored=NewAuthored;Weights.Init(0.f,Authored?9:25);Weights[0]=1.f;
            Phase=0.;IdleTime=0.;SprintBlend=0.f;
        }
        GuardClip=A->DefensePose.Get();Guarding=A->bDefenseVisual;SuccessAge=A->DefenseSuccessAge;
        ChargeHold=GetDefault<ULSWeaponVisualSettings>()->AuthoredChargeHoldSeconds;
        Sprint=A->bSprintVisual;Charging=A->bChargeVisual;Attacking=A->bAttackVisual;
    }
    virtual void Update(float Dt) override
    {
        const float Step=FMath::Clamp(Dt,0.f,.1f);
        const double Speed=FMath::Sqrt(Forward*Forward+Right*Right);
        if(Moving){if(Speed<5.)Moving=false;}else if(Speed>10.)Moving=true;
        const int32 DirCount=Authored?4:8,GaitCount=Authored?2:3;
        TArray<float> Target;Target.Init(0.f,Weights.Num());
        double TravelAngle=FMath::Atan2(Right,Forward);
        if(Moving)
        {
            const double Sector=FMath::Fmod(FMath::RadiansToDegrees(TravelAngle)+360.,360.)/(360./DirCount);
            const int32 A=FMath::FloorToInt(Sector)%DirCount,B=(A+1)%DirCount;const float T=Sector-FMath::FloorToDouble(Sector);
            const float Run=FMath::Clamp(static_cast<float>((Speed-110.)/120.),0.f,1.f);
            const float Sp=FMath::FInterpConstantTo(SprintBlend,(Sprint&&Speed>110.)?1.f:0.f,Step,10.f);
            SprintBlend=Sp;
            const float G[]={ (1.f-Run)*(1.f-Sp),Run*(1.f-Sp),Sp };
            for(int32 g=0;g<GaitCount;++g){const float W=Authored?(g==0?1.f-Sp:Sp):G[g];Target[1+DirCount*g+A]+=W*(1.f-T);Target[1+DirCount*g+B]+=W*T;}
        }else Target[0]=1.f;
        const float Mix=FMath::Clamp(Step/(Moving?.06f:.1f),0.f,1.f);
        double Stride=0.,TravelWeight=0.;
        for(int32 i=0;i<Weights.Num();++i)
        {
            Weights[i]=FMath::Lerp(Weights[i],Target[i],Mix);
            if(i>0)
            {
                const int32 g=(i-1)/DirCount,d=(i-1)%DirCount;
                const double R=FMath::DegreesToRadians(d*(360./DirCount));
                const double D=Authored?AuthoredStrides[g][d]:1./FMath::Sqrt(FMath::Square(FMath::Sin(R)/49.)+FMath::Square(FMath::Cos(R)/Strides[g]));
                Stride+=Weights[i]*D*FMath::Max(0.,FMath::Cos(R-TravelAngle));TravelWeight+=Weights[i];
            }
        }
        if(Moving&&Grounded)
        {
            if(TravelWeight>0.01&&Stride/TravelWeight>10.)Cadence=FMath::Min(2.4,Speed/(Stride/TravelWeight));
            Phase=FMath::Fmod(Phase+Step*Cadence,1.);
        }
        IdleTime=FMath::Fmod(IdleTime+Step,Authored&&Clips.Num()>0?FMath::Max(.01,static_cast<double>(Clips[Idle]->GetPlayLength())):2.);
        if(Charging)
        {
            if(!WasCharging)ChargeTime=0.;
            ChargeTime=FMath::Min(ChargeTime+Step,.5);
            ChargeWeight=FMath::FInterpConstantTo(ChargeWeight,1.f,Step,15.f);
            ReleaseTime=0.;
        }else{
            if(WasCharging)ReleaseTime=0.;
            ReleaseTime+=Step;
            if(!Attacking||ReleaseTime>.04)ChargeWeight=FMath::FInterpConstantTo(ChargeWeight,0.f,Step,12.5f);
        }
        GuardWeight=FMath::FInterpConstantTo(GuardWeight,(Guarding&&GuardClip&&!Attacking&&!Charging)?1.f:0.f,Step,18.f);
        if(Falling){AirTime=WasFalling?AirTime+Step:0.;LandTime=100.;}
        else if(WasFalling){LandTime=0.;AirTime=0.;}
        else LandTime+=Step;
        WasFalling=Falling;
        WasCharging=Charging;
        GetSlotWeight(ULSSwordAnimInstance::SwordSlot,ActionWeight,ActionSource,ActionTotal);
        UpdateSlotNodeWeight(ULSSwordAnimInstance::SwordSlot,ActionWeight,1.f);
        GetSlotWeight(ReactionSlot,ReactionWeight,ReactionSource,ReactionTotal);
        UpdateSlotNodeWeight(ReactionSlot,ReactionWeight,1.f);
    }
    virtual bool Evaluate(FPoseContext& Output) override
    {
        if(Clips.Num()!=(Authored?13:29)){Output.ResetToRefPose();return true;}
        // Continuously evaluate one shared gait phase across all weighted direction/gait samples.
        float Sum=0.f;
        for(int32 i=0;i<Weights.Num();++i)
        {
            const float W=Weights[i];if(W<.001f)continue;
            auto* Clip=Clips[i==0?Idle:FirstGait+i-1];
            FPoseContext Sample(Output);
            Extract(Clip,i==0?IdleTime:Phase*Clip->GetPlayLength(),Sample);
            if(Sum<=0.f)Output=Sample;
            else {FAnimationPoseData A(Output),B(Sample);FAnimationRuntime::BlendTwoPosesTogetherInPlace(A,B,Sum/(Sum+W));}
            Sum+=W;
        }
        if(Sum<=0.f)Extract(Clips[Idle],IdleTime,Output);
        if(Authored&&AirClips.Num()==4)
        {
            if(Falling)
            {
                // Actual movement drives the airborne phase; never apply root motion.
                const double StartLength=AirClips[0]->GetPlayLength();
                const int32 Index=AirTime<StartLength&&VerticalSpeed>0.?0:(VerticalSpeed>0.?1:2);
                const double Time=Index==0?AirTime:(Index==1?0.:FMath::Min(AirTime,static_cast<double>(AirClips[2]->GetPlayLength())));
                Extract(AirClips[Index],Time,Output);
            }
            else if(LandTime<.18)
            {
                FPoseContext Land(Output);Extract(AirClips[3],LandTime,Land);
                FAnimationPoseData A(Output),B(Land);FAnimationRuntime::BlendTwoPosesTogetherInPlace(A,B,FMath::Clamp(static_cast<float>(LandTime/.18),0.f,1.f));
            }
        }
        if(ChargeWeight>KINDA_SMALL_NUMBER)
        {
            FPoseContext Load(Output);const double DrawLength=Clips[Draw]->GetPlayLength();
            if(Authored)Extract(Clips[Charge],FMath::Min(ChargeTime,ChargeHold),Load);
            else Extract(ChargeTime<DrawLength?Clips[Draw]:Clips[Charge],ChargeTime<DrawLength?ChargeTime:ChargeTime-DrawLength,Load);
            UpperOverlay(Output,Load,ChargeWeight);
        }
        if(GuardClip&&GuardWeight>KINDA_SMALL_NUMBER)
        {
            // Authored B-swing raised forward pose, blended without moving feet.
            // A tiny authored recoil from the same clip on confirmed contact.
            const double Kick=SuccessAge>=0.f&&SuccessAge<.18f?FMath::Sin(PI*SuccessAge/.18f)*.035:0.;
            FPoseContext G(Output);Extract(GuardClip,.144-Kick,G);UpperOverlay(Output,G,GuardWeight);
        }
        if(ActionWeight>KINDA_SMALL_NUMBER)
        {
            FPoseContext Upper(Output);FAnimationPoseData A(Output),B(Upper);
            SlotEvaluatePose(ULSSwordAnimInstance::SwordSlot,A,ActionSource,B,ActionWeight,ActionTotal);
            // Authored attacks use the actual full body when planted, retain the gait when moving.
            if(Authored&&!Moving&&!Falling)Output=Upper;else UpperOverlay(Output,Upper,1.f);
            if(Authored&&Attacking)AimAttack(Output,AimAxis,AimPitch*FMath::Clamp(ActionWeight,0.f,1.f));
        }
        // Existing full-body reactions retain priority over sword upper-body motion.
        if(ReactionWeight>KINDA_SMALL_NUMBER)
        {
            FPoseContext Reaction(Output);FAnimationPoseData A(Output),B(Reaction);
            SlotEvaluatePose(ReactionSlot,A,ReactionSource,B,ReactionWeight,ReactionTotal);Output=Reaction;
        }
        Output.Pose.NormalizeRotations();return true;
    }
private:
    TArray<UAnimSequence*> Clips,AirClips;
    UAnimSequence* GuardClip=nullptr;
    bool Guarding=false;
    float SuccessAge=100.f,GuardWeight=0.f;
    double AimPitch=0.,VerticalSpeed=0.,AirTime=0.,LandTime=100.;
    FVector AimAxis=FVector::ZeroVector;
    bool Falling=false,WasFalling=false;
    TArray<float> Weights;
    double Forward=0.,Right=0.,Phase=0.,IdleTime=0.,Cadence=1.,ChargeTime=0.,ReleaseTime=0.;
    float SprintBlend=0.,ChargeWeight=0.;
    bool Sprint=false,Charging=false,Attacking=false,Moving=false,Grounded=true,WasCharging=false,Authored=false;
    double ChargeHold=.024;
    float ActionWeight=0.f,ActionSource=1.f,ActionTotal=0.f,ReactionWeight=0.f,ReactionSource=1.f,ReactionTotal=0.f;
};
bool ULSSwordAnimInstance::Preflight(USkeletalMeshComponent* Mesh)
{
    TArray<TObjectPtr<UAnimSequence>> Clips;return LoadSwordClips(Mesh,Clips);
}
void ULSSwordAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    if(LoadSwordClips(GetSkelMeshComponent(),Sequences))
    {
        auto* Skeleton=Sequences[0]->GetSkeleton();
        AlternateAttack=nullptr;JumpClips.Reset();DefensePose=nullptr;
        if(IsAuthored())
        {
            AlternateAttack=LoadOptionalAuthored(Skeleton,GetDefault<ULSWeaponVisualSettings>()->AuthoredNormalAlternate);
            DefensePose=LoadOptionalAuthored(Skeleton,TEXT("GS_Attack_B_Fast"));
            for(auto* Name:{TEXT("GS_Jump_Start"),TEXT("GS_Jump_Apex"),TEXT("GS_Jump_Fall"),TEXT("GS_Jump_Land")})
            {
                auto* Clip=LoadOptionalAuthored(Skeleton,Name);
                if(!Clip){JumpClips.Reset();break;}
                JumpClips.Add(Clip);
            }
            UE_LOG(LogTemp,Log,TEXT("LSArena: authored alternate=%s jump clips=%d"),AlternateAttack?TEXT("yes"):TEXT("no"),JumpClips.Num());
        }
        Skeleton->RegisterSlotNode(SwordSlot);
        Skeleton->SetSlotGroupName(SwordSlot,TEXT("SwordActions"));
        UE_LOG(LogTemp,Log,TEXT("LSArena: %s sword graph ready (%d clips)"),IsAuthored()?TEXT("authored"):TEXT("v5 fallback"),Sequences.Num());
    }
}
UAnimSequence* ULSSwordAnimInstance::AttackClip(bool bSkill,bool bAlternate) const
{return IsReady()?(!bSkill&&bAlternate&&HasAlternateAttack()?AlternateAttack.Get():Sequences[bSkill?Skill:Slash].Get()):nullptr;}
void ULSSwordAnimInstance::SetCombatVisualState(bool S,bool C,bool A){bSprintVisual=S;bChargeVisual=C;bAttackVisual=A;}
void ULSSwordAnimInstance::SetDefenseVisualState(bool bHeld,float Age){bDefenseVisual=bHeld;DefenseSuccessAge=Age;}
FAnimInstanceProxy* ULSSwordAnimInstance::CreateAnimInstanceProxy(){return new FLSSwordPoseProxy(this);}
void ULSSwordAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* P){delete P;}
