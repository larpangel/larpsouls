#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "LSArmedEnemies.generated.h"

class ACharacter;
struct FLSArmedBot;
struct FLSBladeHistorySample { FTransform Grip=FTransform::Identity; double At=0.,Phase=0.; uint64 Serial=0; };
struct FLSBladeBindState;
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
    int32 PredictedOpeningSlash(ACharacter* Player,ACharacter*& OutEnemy,uint64& OutSerial) const;
    void FindSteel(class ACharacter* Player,uint64 Swing,const struct FLSBladeArc& Arc,
                   double From,double To,struct FLSSteelImpact& Out,
                   double GuardFrom=0.,double GuardTo=0.,double PlayerPhase=0.,double PlayerDuration=0.,
                   double PlayerOpen=0.,double PlayerClose=0.,bool PlayerMotionValid=false,
                   FVector PlayerTravel=FVector::ZeroVector,FLSSteelImpact* Follow=nullptr);
    bool CommitPlayerSteel(ACharacter* Player,FLSSteelImpact& Hit,double PlayerPhase,uint64 Swing);
    bool CommitSteel(class ACharacter* Player,const struct FLSSteelImpact& Hit,double PlayerPhase,bool bAllowBind=true);
    bool SoftSteelDeflection() const;
    float OutgoingDeflectionScale(const ACharacter* Player,const AActor* Target,uint64 Swing) const;
    bool IsBladeBindActive(const ACharacter* Player) const;
    bool ConsumeBladeBindEdge(ACharacter* Player,bool bDown);
    bool PollBladeBindEscape(ACharacter* Player);
    bool GetBladeBindStatus(const ACharacter* Player,int32& PlayerPresses,int32& EnemyPresses,float& Seconds) const;
    void CancelBladeBind(const ACharacter* Player);
private:
    void AfterActors(UWorld* World,ELevelTick TickType,float DeltaSeconds);
    TArray<TSharedPtr<FLSArmedBot>> Bots;
    TArray<FLSBladeHistorySample> PlayerGripHistory,GuardGripHistory;
    TWeakObjectPtr<ACharacter> PlayerHistoryOwner;
    uint64 PlayerHistorySwing=0;
    TSharedPtr<FLSBladeBindState> BladeBind;
    void AdvanceBladeBind(ACharacter* Player,double Now);
    void FinishBladeBind(bool bCancelled,bool bEscaped=false);
    TSharedPtr<FLSArmedBot> FindCommittedAttacker(ACharacter* Player) const;
    void PreparePlayerGuard(ACharacter* Player,float DeltaSeconds);
    void ClearPlayerGuard();
    TWeakObjectPtr<ACharacter> GuardTrackPlayer,GuardPlanEnemy;
    bool bGuardPlanHigh=false;
    uint64 GuardPlanSerial=0;
    FTransform GuardPlanLocal=FTransform::Identity;
    double NextGuardPlanAt=-1.;
    FTransform PreviousPlayerGuardGrip=FTransform::Identity;
    double PreviousGuardAt=-1.;
    double LastGuardPoseTrace=-100.,LastGuardPlanTrace=-100.;
    TSharedPtr<FLSHitReactionTracker> HitReactions;
    FDelegateHandle TickHandle;
    double NextScan = 0;
    bool bWarned = false;
    bool bBossClaimed = false;
};

// Value snapshot. The player sweep can still hit an earlier target before
// committing this candidate, so never retain raw actor pointers here.
struct FLSSteelImpact
{
    TWeakPtr<FLSArmedBot> Bot;
    uint64 Serial=0;
    bool Attacking=false,bTimedAssist=false,bRebound=false,bMargin=false;
    bool bInitiative=false,bAssisted=false,bMeasured=false;
    double SpeedA=0.,SpeedB=0.,WindowSeconds=0.,RecoveryA=0.,RecoveryB=0.;
    float EnemyHold=0.f;
    FVector BladeA0=FVector::ZeroVector,BladeA1=FVector::ZeroVector;
    FVector BladeB0=FVector::ZeroVector,BladeB1=FVector::ZeroVector;
    double Time=2.,EnemyPhase=-1.,BacktrackMs=0.;
    FTransform HandA=FTransform::Identity,HandB=FTransform::Identity;
    FVector Point=FVector::ZeroVector,Normal=FVector::ZeroVector;
    FVector ShiftA=FVector::ZeroVector,ShiftB=FVector::ZeroVector;
    float Hold=0.f;
    double QualityA=0.,QualityB=0.,AlongA=0.,AlongB=0.;
    int32 ZoneA=0,ZoneB=0;
    bool Tapered=false;
    const TCHAR* Label=TEXT("guard");
};
