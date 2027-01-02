#include "LSContactProbe.h"
#include "LSWeaponVisualSettings.h"
#include "LSSwordAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "DrawDebugHelpers.h"
#include "Components/CapsuleComponent.h"
#include "larpsouls/tapered_steel.hpp"

#if !UE_BUILD_SHIPPING
DEFINE_LOG_CATEGORY_STATIC(LogLSContact,Log,All);
namespace LSContactProbe
{
namespace c=larpsouls::contact;
c::V Vec(const FVector& P){ return {P.X,P.Y,P.Z}; }
FVector UEVec(c::V P){ return {P.x,P.y,P.z}; }

struct FTrack
{
    TWeakObjectPtr<UStaticMeshComponent> Weapon;
    FTransform Pose;
    FVector Body;
    double At;
};
struct FSample
{
    ACharacter* Owner;
    c::Rod Blade;
    c::V Sharp;
};
struct FObserver
{
    FDelegateHandle Handle;
    TWeakObjectPtr<UWorld> Scene;
    TMap<TWeakObjectPtr<ACharacter>,FTrack> Last;
    TSet<uint64> Touching;
    double Radius=1.15;
    bool Draw=false,Cuts=false;
    int64 Pairs=0,Entered=0,Skipped=0,Uncertain=0;
    ~FObserver(){ Stop(); }

    void Stop()
    {
        if(Handle.IsValid())
        {
            FWorldDelegates::OnWorldPostActorTick.Remove(Handle);
            Handle.Reset();
        }
        Scene.Reset();Last.Reset();Touching.Reset();
    }
    void Command(const TArray<FString>& Args,UWorld* World)
    {
        if(!Args.Num()||Args[0]==TEXT("off"))
        {
            UE_LOG(LogLSContact,Log,TEXT("off: pairs=%lld entries=%lld discontinuities=%lld uncertain=%lld"),
                Pairs,Entered,Skipped,Uncertain);
            Stop();return;
        }
        if(!World||!World->IsGameWorld()||World->GetNetMode()!=NM_Standalone||
           (Args[0]!=TEXT("log")&&Args[0]!=TEXT("draw")&&Args[0]!=TEXT("cuts")))return;
        const double Requested=Args.Num()>1?FCString::Atod(*Args[1]):1.15;
        if(!FMath::IsFinite(Requested)||Requested<.2||Requested>4.)return;
        Stop();Radius=Requested;Scene=World;Cuts=Args[0]==TEXT("cuts");Draw=Cuts||Args[0]==TEXT("draw");
        Pairs=Entered=Skipped=Uncertain=0;
        Handle=FWorldDelegates::OnWorldPostActorTick.AddRaw(this,&FObserver::Tick);
        UE_LOG(LogLSContact,Log,TEXT("shadow mode radius=%.2f cm; no gameplay effects"),Radius);
    }

    void Tick(UWorld* World,ELevelTick Mode,float Dt)
    {
        if(!Scene.IsValid()){Stop();return;}
        if(World!=Scene.Get()||Mode!=LEVELTICK_All||Dt<=0.f)return;
        const auto* S=GetDefault<ULSWeaponVisualSettings>();
        const double Now=World->GetTimeSeconds();
        TArray<FSample> Samples;
        TMap<TWeakObjectPtr<ACharacter>,FTrack> Next;
        for(TActorIterator<ACharacter> It(World);It;++It)
        {
            ACharacter* P=*It;
            auto* M=P->GetMesh();
            if(!M||!Cast<ULSSwordAnimInstance>(M->GetAnimInstance()))continue;
            TInlineComponentArray<UStaticMeshComponent*> Parts(P);
            UStaticMeshComponent* Weapon=nullptr;
            for(auto* Part:Parts)
                if(IsValid(Part)&&Part->IsRegistered()&&Part->GetAttachParent()==M&&
                   Part->GetAttachSocketName()==S->HandSocket&&Part->GetStaticMesh()&&
                   S->SwordMesh.Get()==Part->GetStaticMesh())
                {
                    Weapon=Part;break;
                }
            if(!Weapon)continue;
            const FTransform Current=Weapon->GetRelativeTransform()*M->GetSocketTransform(S->HandSocket,RTS_World);
            if(Current.ContainsNaN())continue;
            Next.Add(P,FTrack{Weapon,Current,P->GetActorLocation(),Now});
            const auto* Prev=Last.Find(P);
            if(!Prev||Prev->Weapon.Get()!=Weapon)continue;
            const auto& Start=Prev->Pose;
            FQuat Delta=(Current.GetRotation()*Start.GetRotation().Inverse()).GetNormalized();
            if(Delta.W<0.)Delta=Delta*(-1.);
            FVector Axis;double Angle;
            Delta.ToAxisAndAngle(Axis,Angle);
            if(Angle<1.e-7){Axis=FVector::UpVector;Angle=0.;}
            const double Elapsed=Now-Prev->At;
            if(Elapsed<=0.||Elapsed>.125||Angle>2.094396||
               FVector::Dist(Prev->Body,P->GetActorLocation())>150.||
               FVector::Dist(Current.GetLocation(),Start.GetLocation())>200.||
               !Start.GetScale3D().Equals(Current.GetScale3D()))
            {++Skipped;continue;}
            const c::Motion Move{Vec(Start.GetLocation()),Vec(Current.GetLocation()-Start.GetLocation()),
                                 Vec(Axis.GetSafeNormal()),Angle};
            // Never extend the physical blade with gameplay reach assistance.
            const c::Rod Blade{Move,Vec(Start.TransformPosition(S->BladeBaseLocal)),
                              Vec(Start.TransformPosition(S->BladeTipLocal)),Radius};
            Samples.Add(FSample{P,Blade,Vec(Start.GetRotation().GetAxisX())});
            if(Draw)
                DrawDebugLine(World,Current.TransformPosition(S->BladeBaseLocal),
                    Current.TransformPosition(S->BladeTipLocal),FColor::Cyan,false,0.f,0,1.f);
        }
        TSet<uint64> Held;
        if(Cuts)
        {
            // Diagnostic only. Upright movement capsule translated over this interval.
            // No montage filters, armor, wall or defensive arbitration here.
            for(const auto& A:Samples)for(const auto& B:Samples)
            {
                if(A.Owner==B.Owner)continue;
                const auto* Capsule=B.Owner->GetCapsuleComponent();
                if(!Capsule)continue;
                const auto& Previous=Last.FindChecked(B.Owner);
                const double R=Capsule->GetScaledCapsuleRadius();
                const c::V Center=Vec(Previous.Body);
                const c::V Axis{0,0,Capsule->GetScaledCapsuleHalfHeight()-R};
                const c::Rod Body{{Center,Vec(B.Owner->GetActorLocation()-Previous.Body)},
                                  Center-Axis,Center+Axis,R};
                const uint64 Pair=(uint64(A.Owner->GetUniqueID())<<32)|uint64(B.Owner->GetUniqueID());
                ++Pairs;
                const c::Hit H=c::sweep(A.Blade,Body,{Now-Previous.At});
                const auto End=c::nearest(A.Blade,Body,1.);
                const bool Latched=Touching.Contains(Pair);
                if((End.a-End.b).length()<=R+Radius+(Latched?.5:.001))Held.Add(Pair);
                if(H.status==c::Status::Invalid||H.status==c::Status::Unresolved){++Uncertain;continue;}
                if(Latched||H.status!=c::Status::Impact||H.closing<=0.)continue;
                ++Entered;
                const auto Span=c::engagement(A.Blade,Body,H);
                const double Scale=c::cutMultiplier(H,Span);
                const auto Quality=c::scoreEdge({A.Blade,A.Sharp},H,false);
                const c::V Base=A.Blade.m.at(A.Blade.base,H.time);
                const c::V Edge=A.Blade.m.at(A.Blade.tip,H.time)-Base;
                const FColor Color=FColor::MakeRedToGreenColorFromScalar(float(Scale));
                DrawDebugLine(World,UEVec(Base+Edge*Span.from),UEVec(Base+Edge*Span.to),Color,false,.4f,0,3.f);
                DrawDebugString(World,UEVec(H.point),FString::Printf(TEXT("Cut %.0f%% | Edge %.0f/100"),100.*Scale,Quality.quality),nullptr,Color,.4f,true);
                UE_LOG(LogLSContact,Log,TEXT("cut estimate %s -> %s edge=%.2fcm close=%.1f scale=%.3f alignment=%.3f incidence=%.3f quality=%.1f"),
                    *A.Owner->GetName(),*B.Owner->GetName(),Span.cm,H.closing,Scale,Quality.alignment,Quality.incidence,Quality.quality);
            }
            Last=MoveTemp(Next);Touching=MoveTemp(Held);
            return;
        }
        for(int32 I=0;I<Samples.Num();++I)for(int32 J=I+1;J<Samples.Num();++J)
        {
            const auto& A=Samples[I];const auto& B=Samples[J];
            const auto X=A.Owner->GetUniqueID(),Y=B.Owner->GetUniqueID();
            const uint64 Pair=(uint64(FMath::Min(X,Y))<<32)|uint64(FMath::Max(X,Y));
            ++Pairs;
            const double Seconds=Now-Last.FindChecked(A.Owner).At;
            const c::Hit H=c::sweep(A.Blade,B.Blade,{Seconds});
            const auto End=c::nearest(A.Blade,B.Blade,1.);
            const bool Latched=Touching.Contains(Pair);
            if((End.a-End.b).length()<=2*Radius+(Latched?.5:.001))Held.Add(Pair);
            if(H.status==c::Status::Invalid||H.status==c::Status::Unresolved){++Uncertain;continue;}
            if(Latched||H.status!=c::Status::Impact||H.closing<=0.)continue;
            ++Entered;
            const FVector Point=UEVec(H.point);
            FCollisionQueryParams Q(SCENE_QUERY_STAT(LSContactLOS),false,A.Owner);
            Q.AddIgnoredActor(B.Owner);
            const auto Blocked=[&](const FSample& Item)
            {
                const FVector Grip=UEVec(Item.Blade.m.center(H.time));
                const FVector Origin=FMath::Lerp(Last.FindChecked(Item.Owner).Body,Item.Owner->GetActorLocation(),H.time);
                for(auto Channel:{ECC_Visibility,ECC_Pawn})
                    if(World->LineTraceTestByChannel(Origin,Grip,Channel,Q)||
                       World->LineTraceTestByChannel(Grip,Point,Channel,Q))return true;
                return false;
            };
            const bool Wall=Blocked(A)||Blocked(B);
            UE_LOG(LogLSContact,Log,TEXT("steel %s / %s t=%.6f u=%.3f v=%.3f close=%.1f slide=%.1f blocked=%d probes=%d"),
                *A.Owner->GetName(),*B.Owner->GetName(),Now-Seconds*(1.-H.time),
                H.alongA,H.alongB,H.closing,H.sliding,int32(Wall),H.probes);
            if(Draw)
            {
                const FColor Color=Wall?FColor::Red:FColor::Yellow;
                DrawDebugSphere(World,Point,2.5f,10,Color,false,.25f);
                DrawDebugLine(World,Point,Point+UEVec(H.normal)*16.,Color,false,.25f,0,1.5f);
            }
        }
        Last=MoveTemp(Next);Touching=MoveTemp(Held);
    }
};
static FObserver Observer;
static FAutoConsoleCommandWithWorldAndArgs Command(
    TEXT("ls.ContactProbe"),TEXT("ls.ContactProbe draw|log|cuts [radius_cm] or off. Standalone diagnostics only."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateRaw(&Observer,&FObserver::Command));
}
#endif
