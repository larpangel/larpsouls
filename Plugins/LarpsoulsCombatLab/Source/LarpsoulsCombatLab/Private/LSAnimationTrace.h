#pragma once
#include "HAL/IConsoleManager.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "larpsouls/animation_timing.hpp"
#include "LSWeaponVisualSettings.h"

// Versioned, local-only gameplay trace. The logging mode has no gameplay effect.
inline TAutoConsoleVariable<int32> GLSAnimationTrace(TEXT("ls.AnimationTrace"),1,
    TEXT("0 off; 1 poses at up to 30 Hz game time plus events; 2 every evaluated frame."));
inline bool LSAnimTraceDue(double Now,double& Last)
{
    if(!larpsouls::combat::animation::trace_due(GLSAnimationTrace.GetValueOnGameThread(),Now,Last))return false;
    Last=Now;return true;
}
inline void LSTracePose(ACharacter* Owner,const TCHAR* Role,const UObject* Clip,uint64 Serial,double Phase,
    const FTransform& Grip,const FVector& Base,const FVector& Tip,double& Last)
{
    if(!Owner||!Owner->GetWorld()||!Owner->GetMesh()||Grip.ContainsNaN()||Base.ContainsNaN()||Tip.ContainsNaN()||
        !FMath::IsFinite(Phase)||!LSAnimTraceDue(Owner->GetWorld()->GetTimeSeconds(),Last))return;
    auto* Mesh=Owner->GetMesh();
    if(Mesh->GetBoneIndex(TEXT("upperarm_r"))==INDEX_NONE||Mesh->GetBoneIndex(TEXT("lowerarm_r"))==INDEX_NONE||
       Mesh->GetBoneIndex(TEXT("hand_r"))==INDEX_NONE)return;
    const FVector Shoulder=Mesh->GetSocketLocation(TEXT("upperarm_r")),Elbow=Mesh->GetSocketLocation(TEXT("lowerarm_r")),
        Hand=Mesh->GetSocketLocation(TEXT("hand_r")),G=Grip.GetLocation();
    const FQuat Q=Grip.GetRotation();
    const auto* Settings=GetDefault<ULSWeaponVisualSettings>();
    const FVector VisualBase=Grip.TransformPosition(Settings->BladeBaseLocal),VisualTip=Grip.TransformPosition(Settings->BladeTipLocal);
    if(Shoulder.ContainsNaN()||Elbow.ContainsNaN()||Hand.ContainsNaN()||VisualBase.ContainsNaN()||VisualTip.ContainsNaN())return;
    UE_LOG(LogTemp,Log,TEXT("LSAnimTrace: {\"v\":1,\"kind\":\"pose\",\"t\":%.6f,\"actor\":%u,\"role\":\"%s\",\"serial\":%llu,\"clip\":\"%s\",\"phase\":%.6f,\"shoulder\":[%.3f,%.3f,%.3f],\"elbow\":[%.3f,%.3f,%.3f],\"hand\":[%.3f,%.3f,%.3f],\"grip\":[%.3f,%.3f,%.3f],\"q\":[%.6f,%.6f,%.6f,%.6f],\"base\":[%.3f,%.3f,%.3f],\"tip\":[%.3f,%.3f,%.3f],\"visual_base\":[%.3f,%.3f,%.3f],\"visual_tip\":[%.3f,%.3f,%.3f]}"),
        Owner->GetWorld()->GetTimeSeconds(),Owner->GetUniqueID(),Role,static_cast<unsigned long long>(Serial),*GetNameSafe(Clip),Phase,
        Shoulder.X,Shoulder.Y,Shoulder.Z,Elbow.X,Elbow.Y,Elbow.Z,Hand.X,Hand.Y,Hand.Z,
        G.X,G.Y,G.Z,Q.X,Q.Y,Q.Z,Q.W,Base.X,Base.Y,Base.Z,Tip.X,Tip.Y,Tip.Z,
        VisualBase.X,VisualBase.Y,VisualBase.Z,VisualTip.X,VisualTip.Y,VisualTip.Z);
}
inline void LSTraceEvent(UWorld* W,const TCHAR* Event,AActor* A,AActor* B,uint64 Serial,double Phase,double Value)
{
    if(!W||GLSAnimationTrace.GetValueOnGameThread()<=0||!FMath::IsFinite(Phase)||!FMath::IsFinite(Value))return;
    UE_LOG(LogTemp,Log,TEXT("LSAnimTrace: {\"v\":1,\"kind\":\"event\",\"t\":%.6f,\"event\":\"%s\",\"actor\":%u,\"other\":%u,\"serial\":%llu,\"phase\":%.6f,\"value\":%.6f}"),
        W->GetTimeSeconds(),Event,IsValid(A)?A->GetUniqueID():0u,IsValid(B)?B->GetUniqueID():0u,static_cast<unsigned long long>(Serial),Phase,Value);
}
inline void LSTraceGuardPlan(ACharacter* Player,ACharacter* Enemy,double Phase,const FTransform& Actual,const FTransform& Target,
    double Gap,bool Forecast,uint64 Serial,double& Last)
{
    if(!Player||!Enemy||!Player->GetWorld()||Actual.ContainsNaN()||Target.ContainsNaN()||
        !FMath::IsFinite(Phase)||!FMath::IsFinite(Gap)||!LSAnimTraceDue(Player->GetWorld()->GetTimeSeconds(),Last))return;
    const FVector H=Actual.GetLocation(),G=Target.GetLocation();const FQuat Q=Target.GetRotation();
    UE_LOG(LogTemp,Log,TEXT("LSAnimTrace: {\"v\":1,\"kind\":\"guard_plan\",\"t\":%.6f,\"actor\":%u,\"other\":%u,\"serial\":%llu,\"phase\":%.6f,\"forecast\":%d,\"gap\":%.3f,\"hand\":[%.3f,%.3f,%.3f],\"target\":[%.3f,%.3f,%.3f],\"q\":[%.6f,%.6f,%.6f,%.6f],\"error\":%.3f}"),
        Player->GetWorld()->GetTimeSeconds(),Player->GetUniqueID(),Enemy->GetUniqueID(),static_cast<unsigned long long>(Serial),Phase,int32(Forecast),Gap,
        H.X,H.Y,H.Z,G.X,G.Y,G.Z,Q.X,Q.Y,Q.Z,Q.W,FVector::Dist(H,G));
}
