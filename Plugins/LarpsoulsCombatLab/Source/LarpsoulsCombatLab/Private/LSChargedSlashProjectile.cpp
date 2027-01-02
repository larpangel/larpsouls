#include "LSChargedSlashProjectile.h"
#include "larpsouls/charged_slash.hpp"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace LSChargedSlash {
namespace S=larpsouls::charged_slash;
S::Vec ToMath(const FVector& V){return {V.X,V.Y,V.Z};}
FVector ToUE(S::Vec V){return FVector(V.x,V.y,V.z);}
FVector Station(const FVector& Direction,const FVector& Span,int32 I)
{
    const double U=S::station(I);
    return Span*(S::half_width*U)+Direction*S::bulge(U);
}
// Other combat actors are damage candidates, not barrier geometry; retain
// both existing trace channels to respect walls and solid arena props.
void IgnoreTargets(UWorld* W,FCollisionQueryParams& Query,FLSChargedSlashFlights::FTargetFilter Filter)
{
    for(TActorIterator<AActor> It(W);It;++It)if(Filter(*It))Query.AddIgnoredActor(*It);
}
double WallTime(UWorld* W,const FVector& From,const FVector& To,const FCollisionQueryParams& Q,double Radius)
{
    double Limit=2.;
    const FCollisionShape Shape=FCollisionShape::MakeSphere(static_cast<float>(Radius));
    for(ECollisionChannel Channel:{ECC_Visibility,ECC_Pawn})
    {
        FHitResult Block;
        if(W->SweepSingleByChannel(Block,From,To,FQuat::Identity,Channel,Shape,Q))
            Limit=FMath::Min(Limit,static_cast<double>(Block.Time));
    }
    return Limit;
}
}

FLSChargedSlashFlights::~FLSChargedSlashFlights(){Clear();}
void FLSChargedSlashFlights::Destroy(FFlight& F)
{
    if(auto* Mesh=F.Mesh.Get())Mesh->DestroyComponent();
    F.Mesh.Reset();F.Ledger.Reset();
}
void FLSChargedSlashFlights::Clear()
{
    for(auto& F:Flights)Destroy(F);
    Flights.Reset();
}
bool FLSChargedSlashFlights::Launch(UWorld* W,AActor* Owner,const FVector& PreviousBase,const FVector& PreviousTip,
    const FVector& CurrentBase,const FVector& CurrentTip,const FVector& AimOrigin,const FVector& Aim,UMaterialInterface* Material,
    float Damage,TSharedPtr<FLSChargedSlashLedger> Ledger,FTargetFilter IsDamageable)
{
    using namespace LSChargedSlash;
    if(!IsValid(W)||W->GetNetMode()!=NM_Standalone||!IsValid(Owner)||!IsValid(Material)||!Ledger||
        !IsDamageable||!FMath::IsFinite(Damage)||Damage<=0.f||Flights.Num()>=8)return false;
    auto Basis=S::basis(ToMath((PreviousBase+PreviousTip)*.5),ToMath((CurrentBase+CurrentTip)*.5),
        ToMath(Aim),ToMath(CurrentTip-CurrentBase));
    if(!Basis.valid)return false;
    FFlight F;
    F.Owner=Owner;F.Direction=ToUE(Basis.direction);F.Span=ToUE(Basis.span);
    F.Damage=Damage;F.Ledger=MoveTemp(Ledger);
    // Spawn exactly on the optical crosshair ray, at the blade's projected
    // depth in front of the pawn. No sideways or vertical parallax in TPP.
    const FVector Body=Owner->GetActorLocation();
    const FVector Mid=(CurrentBase+CurrentTip)*.5;
    if(AimOrigin.ContainsNaN())return false;
    F.Center=ToUE(S::spawn_center(ToMath(AimOrigin),ToMath(F.Direction),ToMath(Body),ToMath(Mid)));
    if(F.Center.ContainsNaN())return false;
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(LSChargedSlashSpawn),false,Owner);
    Sight.bFindInitialOverlaps=true;
    IgnoreTargets(W,Sight,IsDamageable);
    if(WallTime(W,Body,F.Center,Sight,S::radius)<1.0001)return false;
    // Guard wall intersection of the full curved emission, not only its center.
    for(int32 I=0;I<=S::spans;++I)
    {
        const FVector Point=F.Center+Station(F.Direction,F.Span,I);
        if(WallTime(W,F.Center,Point,Sight,S::radius)<1.0001)return false;
    }
    auto* Mesh=NewObject<UProceduralMeshComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    Mesh->RegisterComponent();
    if(!Mesh->IsRegistered()){Mesh->DestroyComponent();return false;}
    Mesh->SetAbsolute(true,true,true);
    Mesh->SetWorldLocation(F.Center);
    Mesh->SetMaterial(0,Material);
    F.Mesh=Mesh;
    Draw(F);
    Flights.Add(MoveTemp(F));
    UE_LOG(LogTemp,Log,TEXT("LSArena: charged slash projectile launched"));
    return true;
}
void FLSChargedSlashFlights::Draw(const FFlight& F)
{
    using namespace LSChargedSlash;
    auto* Mesh=F.Mesh.Get();if(!Mesh)return;
    const double Fade=FMath::Clamp((S::lifetime-F.Age)/.13,0.,1.);
    const FVector Up=FVector::CrossProduct(F.Direction,F.Span).GetSafeNormal();
    TArray<FVector> Vertices,Normals;TArray<int32> Indices;TArray<FVector2D> UV;
    TArray<FLinearColor> Colors;TArray<FProcMeshTangent> Tangents;
    for(int32 I=0;I<=S::spans;++I)
    {
        const double U=S::station(I), Edge=FMath::Max(.03,1.-U*U);
        const FVector P=Station(F.Direction,F.Span,I);
        const FVector Offsets[4]={-F.Direction*(25.*Edge),FVector::ZeroVector,Up*(9.*Edge),-Up*(9.*Edge)};
        const FLinearColor Tint[4]={
            FLinearColor(.01f,.17f,.35f,0.f),
            FLinearColor(.08f,.65f,1.f,static_cast<float>(.70*Edge*Fade)),
            FLinearColor(.02f,.32f,.8f,0.f),
            FLinearColor(.02f,.32f,.8f,0.f)};
        for(int32 J=0;J<4;++J)
        {
            Vertices.Add(P+Offsets[J]);Colors.Add(Tint[J]);UV.Add(FVector2D((U+1.)*.5,J==1?1.:0.));
        }
        if(I>0)
        {
            const int32 A=(I-1)*4,B=I*4;
            // Two intersecting ribbons keep the bright thin crescent legible
            // from first-person, third-person, or a steep downward cut.
            for(int32 J:{0,2,3})
                Indices.Append({A+1,B+1,B+J,A+1,B+J,A+J});
        }
    }
    Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,Colors,Tangents,false);
    Mesh->SetWorldLocation(F.Center);
}
bool FLSChargedSlashFlights::Advance(FFlight& F,UWorld* W,double Dt,FTargetFilter IsDamageable,FTargetFilter IsAlive,FDamage Dispatch)
{
    using namespace LSChargedSlash;
    auto* Owner=F.Owner.Get();
    if(!IsValid(Owner)||!F.Mesh.IsValid()||!F.Ledger)return false;
    const double Distance=S::travel(Dt,F.Age);
    if(Distance<=0.)return false;
    const FVector Delta=F.Direction*Distance;
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(LSChargedSlashWall),false,Owner);
    Sight.bFindInitialOverlaps=true;
    IgnoreTargets(W,Sight,IsDamageable);
    double Wall=2.;
    for(int32 I=0;I<=S::spans;++I)
    {
        const FVector From=F.Center+Station(F.Direction,F.Span,I);
        Wall=FMath::Min(Wall,WallTime(W,From,From+Delta,Sight,S::radius));
    }
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(LSChargedSlashContact),false,Owner);
    Q.bFindInitialOverlaps=true;
    const FCollisionShape Sphere=FCollisionShape::MakeSphere(static_cast<float>(S::radius));
    TArray<FHitResult> Hits;
    for(int32 I=0;I<=S::spans;++I)
    {
        if(!F.Owner.IsValid()||!F.Mesh.IsValid())return false;
        const FVector From=F.Center+Station(F.Direction,F.Span,I);
        Hits.Reset();W->SweepMultiByObjectType(Hits,From,From+Delta,FQuat::Identity,Objects,Sphere,Q);
        for(const FHitResult& Hit:Hits)
        {
            AActor* Target=Hit.GetActor();
            const FVector Point=Hit.bStartPenetrating?Hit.Location:Hit.ImpactPoint;
            if(!IsValid(Target)||Target==Owner||Point.ContainsNaN()||!IsDamageable(Target)||!IsAlive(Target)||
                F.Ledger->HitActors.Contains(Target)||!S::before_wall(Hit.Time,Wall))continue;
            // An initially overlapping blade sample must not extend through
            // nearby geometry to a target across the wall.
            if(WallTime(W,From,Point,Sight,1.)<1.0001)continue;
            if(Dispatch(Target,Owner,F.Damage,Point,F.Direction*150.f))
            {
                F.Ledger->HitActors.Add(Target);
                UE_LOG(LogTemp,Log,TEXT("LSArena: charged projectile hit %s damage %.1f"),*Target->GetName(),F.Damage);
            }
        }
    }
    F.Age+=Distance/S::speed;
    F.Center+=Delta*FMath::Min(Wall,1.);
    if(Wall<=1.){UE_LOG(LogTemp,Verbose,TEXT("LSArena: charged slash blocked by scenery"));return false;}
    return F.Age<S::lifetime;
}
void FLSChargedSlashFlights::Tick(UWorld* W,float Dt,FTargetFilter IsDamageable,FTargetFilter IsAlive,FDamage Dispatch)
{
    using namespace LSChargedSlash;
    if(!IsValid(W)||!IsDamageable||!IsAlive||!Dispatch||!FMath::IsFinite(Dt)||Dt<=0.f)return;
    if(Dt>.125f){Clear();return;} // fail closed after a long hitch
    for(int32 I=Flights.Num()-1;I>=0;--I)
    {
        auto& F=Flights[I];bool Active=true;
        double Remaining=Dt;
        while(Active&&Remaining>1e-6)
        {
            const double Step=FMath::Min(Remaining,S::max_step);
            Active=Advance(F,W,Step,IsDamageable,IsAlive,Dispatch);
            Remaining-=Step;
        }
        if(!Active){Destroy(F);Flights.RemoveAtSwap(I);}
        else Draw(F);
    }
}
