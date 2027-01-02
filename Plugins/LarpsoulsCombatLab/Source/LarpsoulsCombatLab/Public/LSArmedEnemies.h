#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "LSArmedEnemies.generated.h"

struct FLSArmedBot;
class FLSHitReactionTracker;

// Standalone template arena only. Restart PIE to change ownership or tuning.
UCLASS(Config=Game, DefaultConfig)
class LARPSOULSCOMBATLAB_API ULSArmedEnemies final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(Config) bool bEnabled = true;
    UPROPERTY(Config) bool bMiniBossEnabled = true;
    UPROPERTY(Config) float PursuitCm = 1600.f;
    UPROPERTY(Config) float CommitCm = 148.f;
    UPROPERTY(Config) float ContactLimitCm = 215.f;
    UPROPERTY(Config) float CrowdCm = 94.f;
    UPROPERTY(Config) float FacingCos = .85f;
    UPROPERTY(Config) float SwingSeconds = 1.12f;
    UPROPERTY(Config) float CooldownSeconds = .26f;
    UPROPERTY(Config) float StaggerSeconds = .85f;
    UPROPERTY(Config) float Damage = 1.f;
    double SampleGuard(class ACharacter* Player,uint64 Swing,const FTransform& Prev,const FTransform& Current,
                       double From,double To,FVector& Point);
private:
    void AfterActors(UWorld* World,ELevelTick TickType,float DeltaSeconds);
    TArray<TSharedPtr<FLSArmedBot>> Bots;
    TSharedPtr<FLSHitReactionTracker> HitReactions;
    FDelegateHandle TickHandle;
    double NextScan = 0;
    bool bWarned = false;
    bool bBossClaimed = false;
};
