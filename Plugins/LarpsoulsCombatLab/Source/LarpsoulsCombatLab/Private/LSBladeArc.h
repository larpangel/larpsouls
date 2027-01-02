#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "larpsouls/blade_sweep.hpp"
#include "larpsouls/animation_timing.hpp"

// Interpolate the residual world motion around the authored hand path.
// Keep measured endpoints exact. Unknown clips and large discrepancies use
// the original two-sample path with its original discontinuity checks.
struct FLSBladeArc
{
    int32 N=1;
    FTransform P[9];
    FLSBladeArc(const FTransform& A,const FTransform& B){P[0]=A;P[1]=B;}

    void Refine(const UAnimSequence* Clip,const FTransform& Attachment,double From,double To)
    {
        if(!Clip||!Clip->GetSkeleton()||P[0].ContainsNaN()||P[1].ContainsNaN()||
           !(From>=0.&&To<=1.&&larpsouls::combat::animation::refine_interval(To-From,
               P[0].GetRotation().AngularDistance(P[1].GetRotation()),FVector::Dist(P[0].GetLocation(),P[1].GetLocation())))||
           !P[0].GetScale3D().Equals(P[1].GetScale3D())||
           FVector::Dist(P[0].GetLocation(),P[1].GetLocation())>200.)return;
        const FName Name=Clip->GetFName();
        if(Name!=TEXT("GS_Attack_A_Fast")&&Name!=TEXT("GS_Attack_B_Fast"))return;
        const auto& Ref=Clip->GetSkeleton()->GetReferenceSkeleton();
        const int32 Hand=Ref.FindBoneIndex(TEXT("hand_r"));
        if(Hand==INDEX_NONE)return;
        const int32 Count=To-From>.04||P[0].GetRotation().AngularDistance(P[1].GetRotation())>1.05?8:4;
        FTransform Raw[9];
        for(int32 I=0;I<=Count;++I)
        {
            const double Phase=FMath::Lerp(From,To,double(I)/Count);
            FAnimExtractContext Context(Phase*Clip->GetPlayLength(),false);
            FTransform Grip=Attachment;
            for(int32 J=Hand;J!=INDEX_NONE;J=Ref.GetParentIndex(J))
            {
                FTransform Local=Ref.GetRefBonePose()[J];
                Clip->GetBoneTransform(Local,FSkeletonPoseBoneIndex(J),Context,false);
                Grip=Grip*Local;
            }
            if(Grip.ContainsNaN())return;
            Raw[I]=Grip;
        }
        const FTransform A=P[0],B=P[1];
        const FQuat R0=A.GetRotation()*Raw[0].GetRotation().Inverse();
        const FQuat R1=B.GetRotation()*Raw[Count].GetRotation().Inverse();
        if(R0.AngularDistance(R1)>FMath::DegreesToRadians(45.))return;
        // A 120 degree gap is only bridged when the animation explains it.
        if((R0.RotateVector(Raw[Count].GetLocation()-Raw[0].GetLocation())-
            (B.GetLocation()-A.GetLocation())).Size()>55.)return;
        for(int32 I=1;I<Count;++I)
        {
            const double T=double(I)/Count;
            const FQuat R=FQuat::Slerp(R0,R1,T).GetNormalized();
            const FVector Bend=Raw[I].GetLocation()-FMath::Lerp(Raw[0].GetLocation(),Raw[Count].GetLocation(),T);
            P[I]=FTransform((R*Raw[I].GetRotation()).GetNormalized(),
                FMath::Lerp(A.GetLocation(),B.GetLocation(),T)+R.RotateVector(Bend),A.GetScale3D());
        }
        P[Count]=B;N=Count;
    }
    // Forecast only: authored normal clip sampled ahead from the actual grip.
    // Assumes the current residual pose and linear actor velocity persist.
    // This can inform diagnostics; it never authorizes a collision.
    bool Forecast(const UAnimSequence* Clip,const FTransform& Attachment,double From,double To,
                  const FVector& Travel,larpsouls::combat::animation::PhaseClock Clock={})
    {
        if(!Clip||!Clip->GetSkeleton()||!(From>=0.&&To<=1.&&To>From&&To-From<=.25)||
            Travel.ContainsNaN()||P[0].ContainsNaN())return false;
        if(Clip->GetFName()!=TEXT("GS_Attack_A_Fast")&&Clip->GetFName()!=TEXT("GS_Attack_B_Fast")&&Clip->GetFName()!=TEXT("GS_Attack_A_Med"))return false;
        const auto& Ref=Clip->GetSkeleton()->GetReferenceSkeleton();
        const int32 Hand=Ref.FindBoneIndex(TEXT("hand_r"));
        if(Hand==INDEX_NONE)return false;
        constexpr int32 Count=8;
        FTransform Raw[Count+1];
        for(int32 I=0;I<=Count;++I)
        {
            FAnimExtractContext Context(Clock.phase(FMath::Lerp(Clock.time(From),Clock.time(To),double(I)/Count))*Clip->GetPlayLength(),false);
            FTransform Grip=Attachment;
            for(int32 J=Hand;J!=INDEX_NONE;J=Ref.GetParentIndex(J))
            {
                FTransform Local=Ref.GetRefBonePose()[J];
                Clip->GetBoneTransform(Local,FSkeletonPoseBoneIndex(J),Context,false);
                Grip=Grip*Local;
            }
            if(Grip.ContainsNaN())return false;
            Raw[I]=Grip;
        }
        const FTransform Anchor=P[0];
        for(int32 I=1;I<=Count;++I)
        {
            P[I]=Raw[I].GetRelativeTransform(Raw[0])*Anchor;
            P[I].AddToTranslation(Travel*(double(I)/Count));
            if(P[I].ContainsNaN()||FVector::Dist(P[I].GetLocation(),Anchor.GetLocation())>200.)return false;
        }
        N=Count;
        return MaxAngle()<=2.094396;
    }
    FTransform At(double U)const
    {
        const double X=FMath::Clamp(U,0.,1.)*N;
        const int32 I=FMath::Min(int32(X),N-1);
        const auto& A=P[I];const auto& B=P[I+1];
        return FTransform(FQuat::Slerp(A.GetRotation(),B.GetRotation(),X-I).GetNormalized(),
            FMath::Lerp(A.GetLocation(),B.GetLocation(),X-I),FMath::Lerp(A.GetScale3D(),B.GetScale3D(),X-I));
    }
    double MaxAngle()const
    {
        double Angle=0.;
        for(int32 I=0;I<N;++I)
            Angle=FMath::Max(Angle,P[I].GetRotation().AngularDistance(P[I+1].GetRotation()));
        return Angle;
    }
    int32 Steps(double Lo,double Hi,double Extent,double Radius,double& Bound)const
    {
        // Bound the fastest sub-arc, so equal-time steps stay conservative.
        double Peak=0.;
        for(int32 I=0;I<N;++I)
        {
            if(double(I+1)/N<=Lo||double(I)/N>=Hi)continue;
            const auto& A=P[I];const auto& B=P[I+1];
            const double Scale=FMath::Max(A.GetScale3D().GetAbsMax(),B.GetScale3D().GetAbsMax());
            Peak=FMath::Max(Peak,FVector::Dist(A.GetLocation(),B.GetLocation())+
                Extent*(Scale*A.GetRotation().AngularDistance(B.GetRotation())+
                        (B.GetScale3D()-A.GetScale3D()).GetAbsMax()));
        }
        Bound=Peak*N*(Hi-Lo);
        return N*larpsouls::combat::blade::subdivisions(Bound/N,Radius);
    }
};
