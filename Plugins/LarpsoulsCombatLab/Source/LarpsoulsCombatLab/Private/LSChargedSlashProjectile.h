#pragma once
#include "CoreMinimal.h"
class UWorld;
class AActor;
class UMaterialInterface;
class UProceduralMeshComponent;

// One ledger per accepted cast, shared by physical and ranged contacts. Never
// share it across casts; the projectile can outlive the original montage.
struct FLSChargedSlashLedger
{
    TSet<TWeakObjectPtr<AActor>> HitActors;
};

class FLSChargedSlashFlights
{
public:
    using FTargetFilter=bool(*)(AActor*);
    using FDamage=bool(*)(AActor*,AActor*,float,const FVector&,const FVector&);
    ~FLSChargedSlashFlights();
    FLSChargedSlashFlights()=default;
    FLSChargedSlashFlights(const FLSChargedSlashFlights&)=delete;
    FLSChargedSlashFlights& operator=(const FLSChargedSlashFlights&)=delete;
    bool Launch(UWorld* World,AActor* Owner,const FVector& PreviousBase,const FVector& PreviousTip,
                const FVector& CurrentBase,const FVector& CurrentTip,const FVector& AimOrigin,const FVector& Aim,
                UMaterialInterface* Material,float Damage,TSharedPtr<FLSChargedSlashLedger> Ledger,
                FTargetFilter IsDamageable);
    void Tick(UWorld* World,float Dt,FTargetFilter IsDamageable,FTargetFilter IsAlive,FDamage Dispatch);
    void Clear();
private:
    struct FFlight
    {
        TWeakObjectPtr<AActor> Owner;
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TSharedPtr<FLSChargedSlashLedger> Ledger;
        FVector Center,Direction,Span;
        float Damage=0.f;
        double Age=0.;
    };
    static void Destroy(FFlight& F);
    static void Draw(const FFlight& F);
    static bool Advance(FFlight& F,UWorld* W,double Dt,FTargetFilter IsDamageable,FTargetFilter IsAlive,FDamage Dispatch);
    TArray<FFlight> Flights;
};
