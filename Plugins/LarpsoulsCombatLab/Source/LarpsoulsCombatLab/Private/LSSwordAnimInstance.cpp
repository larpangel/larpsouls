#include "LSSwordAnimInstance.h"
#include "larpsouls/animation_timing.hpp"
#include "LSAdaptiveGuard.h"
#include "LSWeaponVisualSettings.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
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

static TAutoConsoleVariable<float> EdgeRoll(TEXT("ls.EdgeRoll"),5.f,
    TEXT("Fast A wrist roll in degrees (-15..15). Set to zero for the original pose."));
const FName SteelBones[]={TEXT("upperarm_r"),TEXT("lowerarm_r"),TEXT("hand_r"),
                          TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l")};
constexpr float SteelRelease=.16f;
FQuat SteelLimit(const FQuat& From,const FQuat& To,double Degrees)
{
    const double Angle=From.AngularDistance(To);
    const double Limit=FMath::DegreesToRadians(Degrees);
    return Angle>Limit?FQuat::Slerp(From,To,Limit/Angle).GetNormalized():To;
}

// Solve on the authored impact rotations, then blend the local result into
// the currently playing pose. No changes to hierarchy, lengths or root motion.
bool SteelArm(FCompactPose& Pose,int32 Side,
              const FTransform& Target,FTransform& Reached,bool ResponsiveGuard=false,bool WideGuard=false)
{
    const auto Limits=ResponsiveGuard&&WideGuard?larpsouls::combat::adaptive_guard::wide_pose_tuning():larpsouls::combat::adaptive_guard::pose_tuning(ResponsiveGuard);
    const auto& Bones=Pose.GetBoneContainer();
    auto Index=[&](int32 Offset)
    {
        const int32 Mesh=Bones.GetPoseBoneIndexForBoneName(SteelBones[Side+Offset]);
        return Mesh==INDEX_NONE?FCompactPoseBoneIndex(INDEX_NONE):Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
    };
    const auto Upper=Index(0),Lower=Index(1),Hand=Index(2);
    if(Upper.GetInt()==INDEX_NONE||Lower.GetInt()==INDEX_NONE||Hand.GetInt()==INDEX_NONE||
       Pose.GetParentBoneIndex(Hand)!=Lower||Pose.GetParentBoneIndex(Lower)!=Upper)return false;
    const auto Parent=Pose.GetParentBoneIndex(Upper);
    if(Parent.GetInt()==INDEX_NONE)return false;
    FCSPose<FCompactPose> CS;CS.InitPose(Pose);
    const FTransform Shoulder=CS.GetComponentSpaceTransform(Parent);
    FTransform U=Pose[Upper],L=Pose[Lower],H=Pose[Hand];
    const FQuat LowerReference=L.GetRotation(),HandReference=H.GetRotation();
    const FTransform Start=U*Shoulder,Elbow=L*Start,Wrist=H*Elbow;
    const FVector A=Start.GetLocation(),AB=Elbow.GetLocation()-A,BC=Wrist.GetLocation()-Elbow.GetLocation();
    const double X=AB.Size(),Y=BC.Size();
    if(X<1.||Y<1.||Target.ContainsNaN())return false;
    const FVector ToGoal=Target.GetLocation()-A;
    const FVector Direction=ToGoal.GetSafeNormal(),OldDirection=(AB+BC).GetSafeNormal();
    if(Direction.IsNearlyZero()||OldDirection.IsNearlyZero()||FVector::DotProduct(Direction,OldDirection)<Limits.minReachDot)return false;
    // Transport the authored bend plane to the new reach axis without adding roll.
    FVector Bend=FVector::VectorPlaneProject(AB,OldDirection);
    if(Bend.SizeSquared()<.04)
    {
        // At full extension the elbow pole is singular. Bias toward the ground.
        Bend=FVector::VectorPlaneProject(-FVector::UpVector,OldDirection);
        if(Bend.SizeSquared()<.01)Bend=FVector::VectorPlaneProject(FVector::RightVector,OldDirection);
    }
    const FQuat Transport=FQuat::FindBetweenNormals(OldDirection,Direction);
    Bend=Transport.RotateVector(Bend.GetSafeNormal());
    auto Reach=[&](double Flex){return FMath::Sqrt(X*X+Y*Y+2.*X*Y*FMath::Cos(FMath::DegreesToRadians(Flex)));};
    const double D=FMath::Clamp(ToGoal.Size(),Reach(145.),Reach(3.));
    const double Along=(X*X-Y*Y+D*D)/(2.*D);
    const FVector NewAB=Direction*Along+Bend*FMath::Sqrt(FMath::Max(0.,X*X-Along*Along));
    const FVector NewBC=Direction*D-NewAB;
    // Carry both bones through the same plane transport first. Then the
    // difference between their swings is pure flexion about the elbow axis.
    const FQuat Unclamped=(FQuat::FindBetweenVectors(Transport.RotateVector(AB),NewAB)*Transport).GetNormalized();
    const FQuat ShoulderDelta=SteelLimit(FQuat::Identity,Unclamped,Limits.shoulder);
    const FQuat NewUpper=(ShoulderDelta*Start.GetRotation()).GetNormalized();
    // Change flexion about the elbow hinge only, even if shoulder rotation saturates.
    const FQuat BendDelta=FQuat::FindBetweenVectors(Unclamped.RotateVector(BC),NewBC);
    U.SetRotation((Shoulder.GetRotation().Inverse()*NewUpper).GetNormalized());
    // Guard-only: calculate the local elbow delta against the shoulder
    // actually applied by the virtual rig's clamp. Otherwise large requested
    // rotations can leave the solved wrist on the original side.
    const FQuat ParentRotation=ResponsiveGuard&&WideGuard?NewUpper:(Unclamped*Start.GetRotation());
    L.SetRotation(SteelLimit(LowerReference,(ParentRotation.Inverse()*BendDelta*
        Unclamped*Elbow.GetRotation()).GetNormalized(),Limits.elbow));
    const FTransform SolvedLower=L*(U*Shoulder);
    H.SetRotation(SteelLimit(HandReference,(SolvedLower.GetRotation().Inverse()*Target.GetRotation()).GetNormalized(),Limits.wrist));
    Reached=H*SolvedLower;
    if(Reached.ContainsNaN())return false;
    Pose[Upper]=U;Pose[Lower]=L;Pose[Hand]=H;
    return true;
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
        // Read the console setting on the game thread. Apply only to the
        // recorded A clip with the original hand socket and grip orientation.
        const auto* Settings=GetDefault<ULSWeaponVisualSettings>();
        const float Roll=EdgeRoll.GetValueOnGameThread();
        WristRoll=A->SteelSource&&A->SteelSource->GetFName()==TEXT("GS_Attack_A_Fast")&&
            Settings->HandSocket==TEXT("hand_r")&&Settings->HandRotation.IsNearlyZero()&&
            Settings->HandOffset.Equals(FVector(-5,0,0))&&FMath::IsFinite(Roll)&&
            Settings->SwordMesh.ToSoftObjectPath().GetAssetName()==TEXT("LS_TestSword")
            ?FMath::Clamp(Roll,-15.f,15.f):0.f;
        Sprint=A->bSprintVisual;Charging=A->bChargeVisual;Attacking=A->bAttackVisual;
        // Copy only POD pose inputs on the game thread. Evaluation can run on workers.
        ContactWeight=0.;
        const bool Assist=A->bAdaptiveGuard&&A->bDefenseVisual&&Grounded&&Dt<=.125f;
        ResponsiveGuard=GLSAdaptiveGuard.GetValueOnGameThread()!=0&&GLSGuardPoseResponsive.GetValueOnGameThread()!=0;
        const auto GuardTuning=larpsouls::combat::adaptive_guard::pose_tuning(ResponsiveGuard);
        GuardAssistWeight=FMath::Lerp(GuardAssistWeight,Assist?1.f:0.f,float(larpsouls::combat::animation::smooth_alpha(Dt,Assist?GuardTuning.blend:14.)));
        GuardAssistGoal=A->AdaptiveGuardLocal;
        if(GuardSearchRevision!=A->GuardCandidateRevision)
        {
            GuardSearchRevision=A->GuardCandidateRevision;GuardSearch=A->GuardCandidates;GuardSearchAttachment=A->GuardCandidateAttachment;
            bGuardChoiceMade=false;GuardChoiceBlend=0.f;bHighGuardReported=false;
        }
        GuardSearchBase=Settings->BladeBaseLocal;GuardSearchTip=Settings->BladeTipLocal;
        if(bGuardChoiceMade)GuardChoiceBlend=FMath::FInterpConstantTo(GuardChoiceBlend,1.f,Dt,(!GuardSearch.IsEmpty()&&GuardSearch[0].bHighDiagonal)?40.f:24.f);
        A->ClashBiasAge+=FMath::Max(0.f,Dt);
        ClashBiasOffset=A->ClashBiasLocal*larpsouls::combat::adaptive_guard::micro_envelope(A->ClashBiasAge,A->ClashBiasETA);
        if(A->SteelAge<A->SteelHold+A->SteelFade)
        {
            A->SteelAge+=FMath::Max(0.f,Dt);
            if(auto* Mesh=A->GetSkelMeshComponent();Mesh&&Grounded&&Dt<=.125f)
            {
                const double T=FMath::Clamp(double((A->SteelAge-A->SteelHold)/A->SteelFade),0.,1.);
                ContactWeight=1.-T*T*(3.-2.*T);
                // Critical damping with a bounded outward displacement from contact.
                FTransform Goal=A->SteelWorld;
                Goal.SetLocation(A->SteelTarget());
                ContactHighGuard=A->bSteelHighGuard;
                if(ContactHighGuard&&A->bSteelHasGuardVisual)
                {
                    FTransform Visual=A->SteelGuardVisualWorld;
                    Visual.AddToTranslation(Goal.GetLocation()-A->SteelWorld.GetLocation());
                    FTransform Blended;Blended.Blend(Goal,Visual,float(larpsouls::combat::adaptive_guard::guard_contact_visual_blend(A->SteelAge)));
                    Goal=Blended;
                }
                ContactGoal=Goal.GetRelativeTransform(Mesh->GetComponentTransform());
                TwoHands=A->bSteelTwoHands;
                ContactGrip=A->SteelGrip;
                ContactPhase=A->SteelPhase;
                ContactPitch=A->SteelPitch;
                ContactClip=ContactPhase<0.?GuardClip:A->SteelSource.Get();
            }else A->CancelSteelContact();
        }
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
        const bool RaisingGuard=Guarding&&GuardClip&&!Attacking&&!Charging;
        const auto GuardTuning=larpsouls::combat::adaptive_guard::pose_tuning(ResponsiveGuard);
        GuardWeight=FMath::FInterpConstantTo(GuardWeight,RaisingGuard?1.f:0.f,Step,RaisingGuard?float(GuardTuning.raise):18.f);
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
        if(Authored&&Attacking&&ActionWeight>KINDA_SMALL_NUMBER&&WristRoll!=0.f)
        {
            const auto& Bones=Output.Pose.GetBoneContainer();
            const int32 HandIndex=Bones.GetPoseBoneIndexForBoneName(SteelBones[2]);
            if(HandIndex!=INDEX_NONE)
            {
                const auto Hand=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(HandIndex));
                if(Hand.GetInt()!=INDEX_NONE)
                {
                    auto& Wrist=Output.Pose[Hand];
                    const double Angle=FMath::DegreesToRadians(WristRoll*FMath::Clamp(ActionWeight,0.f,1.f));
                    Wrist.SetRotation((Wrist.GetRotation()*FQuat(FVector::UpVector,Angle)).GetNormalized());
                }
            }
        }
        // One small local translation on the authored normal swing, planned once.
        // All game contact still samples the actual evaluated pose/socket.
        if(Attacking&&Authored&&ActionWeight>KINDA_SMALL_NUMBER&&ContactWeight<=KINDA_SMALL_NUMBER&&
           ReactionWeight<=KINDA_SMALL_NUMBER&&!ClashBiasOffset.IsNearlyZero())
        {
            const auto& Bones=Output.Pose.GetBoneContainer();
            const int32 Index=Bones.GetPoseBoneIndexForBoneName(TEXT("hand_r"));
            if(Index!=INDEX_NONE)
            {
                const auto HandIndex=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
                if(HandIndex.GetInt()!=INDEX_NONE)
                {
                    FCSPose<FCompactPose> CS;CS.InitPose(Output.Pose);
                    FTransform Goal=CS.GetComponentSpaceTransform(HandIndex);
                    Goal.AddToTranslation(ClashBiasOffset*FMath::Clamp(ActionWeight,0.f,1.f));
                    FTransform Reached;
                    SteelArm(Output.Pose,0,Goal,Reached);
                }
            }
        }
        // The ordinary authored guard remains the base pose. Predictive adjustment
        // is a bounded arm IK overlay only; competing steel/reaction poses win.
        if(GuardWeight>KINDA_SMALL_NUMBER&&GuardAssistWeight>KINDA_SMALL_NUMBER&&
            ContactWeight<=KINDA_SMALL_NUMBER&&ReactionWeight<=KINDA_SMALL_NUMBER)
        {
            // Score achieved virtual rig poses, not the requested wrist goals.
            const bool HighChoice=!GuardSearch.IsEmpty()&&GuardSearch[0].bHighDiagonal;
            if(!bGuardChoiceMade&&!GuardSearch.IsEmpty()&&GuardWeight>(HighChoice?.12f:.38f)&&GuardAssistWeight>(HighChoice?.08f:.25f))
            {
                namespace c=larpsouls::contact;
                const auto V=[](const FVector& P){return c::V{P.X,P.Y,P.Z};};
                namespace ag=larpsouls::combat::adaptive_guard;
                double Best=1.e20,BestGap=1.e20,BestAngle=0.,BestFit=0.,BestHeightError=0.;FTransform Pick=GuardAssistGoal;
                const bool Wide=GuardSearch[0].bWide;
                // Select on the fully raised authored guard, rather than the
                // transitional partial pose that will no longer exist at impact.
                FPoseContext Raised(Output);Raised=Output;
                if(Wide&&GuardClip)
                {
                    FPoseContext FullGuard(Output);Extract(GuardClip,.144,FullGuard);
                    UpperOverlay(Raised,FullGuard,1.f);
                }
                for(const auto& Candidate:GuardSearch)
                {
                    FPoseContext Trial(Output);Trial=Raised;FTransform Achieved;
                    if(!SteelArm(Trial.Pose,0,Candidate.Hand,Achieved,ResponsiveGuard,Candidate.bWide))continue;
                    const FTransform Grip=GuardSearchAttachment*Achieved;
                    const auto Pair=c::segments(V(Grip.TransformPosition(GuardSearchBase)),V(Grip.TransformPosition(GuardSearchTip)),
                        V(Candidate.EnemyBase),V(Candidate.EnemyTip));
                    const double Gap=(Pair.a-Pair.b).length();
                    const FVector D=(Grip.TransformPosition(GuardSearchTip)-Grip.TransformPosition(GuardSearchBase)).GetSafeNormal();
                    const FVector E=(Candidate.EnemyTip-Candidate.EnemyBase).GetSafeNormal();
                    const double Dot=FMath::Abs(FVector::DotProduct(D,E));
                    const double Error=FVector::Dist(Achieved.GetLocation(),Candidate.Hand.GetLocation());
                    const double Fit=Candidate.bHighDiagonal?FVector::DotProduct(D,Candidate.VisualDir.GetSafeNormal()):0.;
                    const double HeightError=Candidate.bHighDiagonal?FMath::Max(0.,FVector::DotProduct(Candidate.Hand.GetLocation()-Achieved.GetLocation(),Candidate.VisualUp.GetSafeNormal())):0.;
                    double Score=Candidate.bHighDiagonal?ag::high_guard_pose_score(Gap,Error,Dot,Fit,HeightError):Wide?ag::guard_pose_score(Gap,Error,Dot):Gap+.08*Error;
                    if(Candidate.ForecastPhase>=0.)
                        Score=larpsouls::steel_assist::guardCost(
                            {V(Grip.TransformPosition(GuardSearchBase)),V(Grip.TransformPosition(GuardSearchTip))},
                            {V(Candidate.EnemyBase),V(Candidate.EnemyTip)},
                            {V(Candidate.NextBase),V(Candidate.NextTip)},Candidate.ForecastPhase,Score-Gap);
                    if(Score<Best){Best=Score;Pick=Candidate.Hand;BestGap=Gap;BestAngle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot,0.,1.)));BestFit=Fit;BestHeightError=HeightError;}
                }
                GuardChoice=Pick;bGuardChoiceMade=true;GuardChoiceBlend=0.f;
                UE_LOG(LogTemp,Log,TEXT("LSGuardPoseSearch: %d candidates best achieved score=%.2f gap=%.2f crossAngle=%.1f highDiagonal=%d visualFit=%.3f heightError=%.1f"),GuardSearch.Num(),Best,BestGap,BestAngle,int32(GuardSearch[0].bHighDiagonal),BestFit,BestHeightError);
            }
            FPoseContext Corrected(Output);Corrected=Output;
            FTransform Reached;
            const FTransform GoalPose=bGuardChoiceMade?GuardChoice:GuardAssistGoal;
            if(SteelArm(Corrected.Pose,0,GoalPose,Reached,ResponsiveGuard,bGuardChoiceMade&&!GuardSearch.IsEmpty()&&GuardSearch[0].bWide))
            {
                FAnimationPoseData Live(Output),Goal(Corrected);
                const float Weight=float(larpsouls::combat::adaptive_guard::guard_visual_weight(GuardAssistWeight,GuardWeight,
                    GuardSearch.IsEmpty()?1.f:bGuardChoiceMade?GuardChoiceBlend:0.f,HighChoice));
                FAnimationRuntime::BlendTwoPosesTogetherInPlace(Live,Goal,1.f-Weight);
                if(HighChoice&&!bHighGuardReported&&Weight>.75f)
                {
                    bHighGuardReported=true;
                    UE_LOG(LogTemp,Log,TEXT("LSGuardPose: high diagonal overlay applied weight=%.3f"),Weight);
                }
            }
        }
        if(ContactWeight>0.&&ContactClip&&ReactionWeight<=KINDA_SMALL_NUMBER)
        {
            // The outgoing montage fades in 80 ms. Keep the shoulder on the
            // same authored frame as the wrist until the whole correction fades.
            FPoseContext Source(Output),Held(Output);
            const bool Guard=ContactPhase<0.;
            Extract(ContactClip,Guard?.144:ContactPhase*ContactClip->GetPlayLength(),Source);
            if(Authored&&!Moving&&!Guard)Held=Source;
            else {Held=Output;UpperOverlay(Held,Source,1.f);}
            if(Authored&&!Guard)AimAttack(Held,AimAxis,ContactPitch);
            FTransform Reached;
            if(SteelArm(Held.Pose,0,ContactGoal,Reached,ContactHighGuard,ContactHighGuard))
            {
                if(TwoHands)
                {
                    FTransform Other;
                    SteelArm(Held.Pose,3,ContactGrip*Reached,Other);
                }
                FAnimationPoseData Live(Output),Corrected(Held);
                FAnimationRuntime::BlendTwoPosesTogetherInPlace(Live,Corrected,1.f-float(ContactWeight));
            }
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
    FTransform ContactGoal=FTransform::Identity,ContactGrip=FTransform::Identity,GuardAssistGoal=FTransform::Identity;
    float GuardAssistWeight=0.f,GuardChoiceBlend=0.f;
    uint32 GuardSearchRevision=0;
    bool bHighGuardReported=false;
    bool bGuardChoiceMade=false;
    TArray<FLSGuardPoseCandidate> GuardSearch;
    FTransform GuardChoice=FTransform::Identity,GuardSearchAttachment=FTransform::Identity;
    FVector GuardSearchBase=FVector::ZeroVector,GuardSearchTip=FVector::ZeroVector;
    FVector ClashBiasOffset=FVector::ZeroVector;
    bool ResponsiveGuard=false;
    UAnimSequence* ContactClip=nullptr;
    double ContactPhase=-1.,ContactPitch=0.;
    bool TwoHands=false;
    double ContactWeight=0.;
    bool ContactHighGuard=false;
    float WristRoll=0.f;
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
    CancelSteelContact();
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
FVector ULSSwordAnimInstance::SteelTarget() const
{
    const double W=45.*SteelAge;
    return SteelWorld.GetLocation()+SteelBindOffset+SteelOut*SteelTravel*(1.-(1.+W)*FMath::Exp(-W));
}

void ULSSwordAnimInstance::DrawSteelError() const
{
#if ENABLE_DRAW_DEBUG
    if(SteelAge<=0.f||SteelAge>SteelHold+SteelFade)return;
    const auto* Mesh=GetSkelMeshComponent();
    if(!Mesh||!GetWorld())return;
    const FVector Target=SteelTarget(),Actual=Mesh->GetSocketLocation(SteelBones[2]);
    const bool Releasing=SteelAge>SteelHold;
    DrawDebugSphere(GetWorld(),Target,1.7f,8,FColor::Magenta,false,0.f);
    DrawDebugSphere(GetWorld(),Actual,1.3f,8,FColor::Green,false,0.f);
    DrawDebugLine(GetWorld(),Target,Actual,Releasing?FColor::White:FColor::Orange,false,0.f,0,1.2f);
    UE_LOG(LogTemp,Log,TEXT("Steel IK %s %s age=%.3f wristError=%.2fcm offhand=%d"),
        *GetNameSafe(GetOwningActor()),Releasing?TEXT("release"):TEXT("hold"),
        SteelAge,FVector::Dist(Actual,Target),int32(bSteelTwoHands));
#endif
}

void ULSSwordAnimInstance::SetSteelSource(UAnimSequence* Clip)
{
    CancelSteelContact();
    SteelSource=Clip;
    bClashBiasPlanned=false;ClashBiasAge=100.;ClashBiasETA=0.;ClashBiasLocal=FVector::ZeroVector;
}

void ULSSwordAnimInstance::BeginSteelContact(const FTransform& HandWorld,const FVector& OutwardWorld,float HoldSeconds,float RetreatCM,double Phase,bool bBind,bool bHighGuard,const FTransform* HighGuardVisual,float RecoverySeconds)
{
    check(IsInGameThread());
    CancelSteelContact();
    auto* Mesh=GetSkelMeshComponent();
    if(!Mesh||HandWorld.ContainsNaN()||!HandWorld.GetRotation().IsNormalized()||OutwardWorld.ContainsNaN()||
       !FMath::IsFinite(HoldSeconds)||!FMath::IsFinite(RetreatCM))return;
    if(!FMath::IsFinite(Phase)||Phase>1.||(Phase>=0.&&!SteelSource))return;
    SteelPhase=Phase;
    bSteelHighGuard=bHighGuard&&Phase<0.;
    bSteelHasGuardVisual=bSteelHighGuard&&HighGuardVisual&&!HighGuardVisual->ContainsNaN()&&HighGuardVisual->GetRotation().IsNormalized();
    if(bSteelHasGuardVisual)SteelGuardVisualWorld=*HighGuardVisual;
    if(bSteelHighGuard)UE_LOG(LogTemp,Log,TEXT("LSGuardPose: high contact presentation retained fallback=%d"),int32(bSteelHasGuardVisual));
    SteelPitch=0.;
    if(auto* Owner=TryGetPawnOwner())
    {
        const auto* S=GetDefault<ULSWeaponVisualSettings>();
        SteelPitch=FMath::Clamp(Owner->GetControlRotation().GetNormalized().Pitch,
            -double(S->AttackAimDownDegrees),double(S->AttackAimUpDegrees));
    }
    const auto Local=Mesh->GetBoneSpaceTransformsView();
    bSteelTwoHands=true;
    for(int32 J=0;J<6;++J)
    {
        const int32 Bone=Mesh->GetBoneIndex(SteelBones[J]);
        if(!Local.IsValidIndex(Bone)||Local[Bone].ContainsNaN())
        {
            if(J<3)return;
            bSteelTwoHands=false;
            break;
        }
    }
    if(bSteelTwoHands)
    {
        SteelGrip=Mesh->GetSocketTransform(SteelBones[5]).GetRelativeTransform(Mesh->GetSocketTransform(SteelBones[2]));
        bSteelTwoHands=!SteelGrip.ContainsNaN()&&SteelGrip.GetLocation().Size()<28.;
    }
    SteelWorld=HandWorld;
    SteelOut=OutwardWorld.GetSafeNormal();
    SteelTravel=FMath::Clamp(RetreatCM,0.f,12.f);
    SteelHold=FMath::Clamp(HoldSeconds,0.f,bBind?2.2f:.25f);
    // Complete the winning hand's return before the next attack is legal.
    SteelFade=RecoverySeconds>0.f?FMath::Clamp(RecoverySeconds-SteelHold,.05f,SteelRelease):SteelRelease;
    bSteelBind=bBind;
    SteelAge=0.f;
}
bool ULSSwordAnimInstance::GetGuardReferenceHand(FTransform& OutWorld) const
{
    const auto* Mesh=GetSkelMeshComponent();
    const auto* Clip=DefensePose.Get();
    if(!Mesh||!Clip||!Clip->GetSkeleton())return false;
    const auto& Ref=Clip->GetSkeleton()->GetReferenceSkeleton();
    const int32 Hand=Ref.FindBoneIndex(TEXT("hand_r"));
    if(Hand==INDEX_NONE)return false;
    const FAnimExtractContext Context(FMath::Min(.144,double(Clip->GetPlayLength())),false);
    FTransform Bone=FTransform::Identity;
    for(int32 J=Hand;J!=INDEX_NONE;J=Ref.GetParentIndex(J))
    {
        FTransform Local=Ref.GetRefBonePose()[J];
        Clip->GetBoneTransform(Local,FSkeletonPoseBoneIndex(J),Context,false);
        Bone=Bone*Local;
    }
    const FTransform Goal=Bone*Mesh->GetComponentTransform();
    if(Goal.ContainsNaN())return false;
    OutWorld=Goal;return true;
}
bool ULSSwordAnimInstance::CanPlanClashBias() const
{
    if(bClashBiasPlanned||!IsAuthored()||!bAttackVisual||!SteelSource)return false;
    const FName Clip=SteelSource->GetFName();
    return Clip==TEXT("GS_Attack_A_Fast")||Clip==TEXT("GS_Attack_B_Fast");
}
void ULSSwordAnimInstance::SetClashBias(const FVector& WorldOffset,double ETA)
{
    auto* Mesh=GetSkelMeshComponent();
    if(!Mesh||!CanPlanClashBias()||WorldOffset.ContainsNaN()||!FMath::IsFinite(ETA)||ETA<.055||ETA>.35)return;
    ClashBiasLocal=Mesh->GetComponentTransform().InverseTransformVectorNoScale(WorldOffset).GetClampedToMaxSize(7.);
    ClashBiasAge=0.;ClashBiasETA=ETA;bClashBiasPlanned=true;
}
void ULSSwordAnimInstance::SetGuardPoseCandidates(const TArray<FLSGuardPoseCandidate>& Candidates,const FTransform& Attachment)
{
    GuardCandidates=Candidates;GuardCandidateAttachment=Attachment;++GuardCandidateRevision;
}
void ULSSwordAnimInstance::SetAdaptiveGuardTarget(const FTransform& HandWorld,float Dt)
{
    if(HandWorld.ContainsNaN()||!HandWorld.GetRotation().IsNormalized()||!FMath::IsFinite(Dt)||Dt<=0.f)
    {ClearAdaptiveGuardTarget();return;}
    auto* Mesh=GetSkelMeshComponent();
    if(!Mesh){ClearAdaptiveGuardTarget();return;}
    const FTransform Goal=HandWorld.GetRelativeTransform(Mesh->GetComponentTransform());
    if(!bAdaptiveGuard)AdaptiveGuardLocal=Mesh->GetSocketTransform(TEXT("hand_r"),RTS_Component);
    if(AdaptiveGuardLocal.ContainsNaN())AdaptiveGuardLocal=Goal;
    const bool Responsive=GLSGuardPoseResponsive.GetValueOnGameThread()!=0;
    const auto GuardTuning=larpsouls::combat::adaptive_guard::pose_tuning(Responsive);
    // Always interpolate from the actual evaluated hand at acquisition.
    // Slew caps avoid discontinuous target flips between authored samples.
    double A=larpsouls::combat::animation::smooth_alpha(Dt,GuardTuning.follow);
    if(Responsive)A=larpsouls::combat::adaptive_guard::pose_slew(A,Dt,
        FVector::Dist(AdaptiveGuardLocal.GetLocation(),Goal.GetLocation()),
        AdaptiveGuardLocal.GetRotation().AngularDistance(Goal.GetRotation()));
    AdaptiveGuardLocal=FTransform(FQuat::Slerp(AdaptiveGuardLocal.GetRotation(),Goal.GetRotation(),A).GetNormalized(),
        FMath::Lerp(AdaptiveGuardLocal.GetLocation(),Goal.GetLocation(),A),Goal.GetScale3D());
    bAdaptiveGuard=true;
}
void ULSSwordAnimInstance::SetSteelBindOffset(const FVector& Offset)
{
    if(bSteelBind&&!Offset.ContainsNaN())SteelBindOffset=Offset.GetClampedToMaxSize(5.);
}
void ULSSwordAnimInstance::EndSteelBind(const FVector& OutwardWorld,float RetreatCM)
{
    if(!bSteelBind)return;
    SteelWorld.SetLocation(SteelTarget());
    SteelBindOffset=FVector::ZeroVector;
    bSteelBind=false;
    SteelOut=OutwardWorld.GetSafeNormal();
    SteelTravel=FMath::Clamp(RetreatCM,0.f,12.f);
    SteelHold=0.f;SteelAge=0.f;
}
void ULSSwordAnimInstance::SetCombatVisualState(bool S,bool C,bool A){bSprintVisual=S;bChargeVisual=C;bAttackVisual=A;}
void ULSSwordAnimInstance::SetDefenseVisualState(bool bHeld,float Age){bDefenseVisual=bHeld;DefenseSuccessAge=Age;}
FAnimInstanceProxy* ULSSwordAnimInstance::CreateAnimInstanceProxy(){return new FLSSwordPoseProxy(this);}
void ULSSwordAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* P){delete P;}
