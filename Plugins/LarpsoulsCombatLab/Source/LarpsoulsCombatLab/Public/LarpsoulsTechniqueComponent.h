#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LarpsoulsTechniqueComponent.generated.h"

class AActor;
class UAnimMontage;
enum class ELSChargeInputMode : uint8;
enum class ELSChargeButton : uint8 { Left, Right, SkillKey };
namespace larpsouls::combat { struct Intent; }
struct FLSTechniqueRuntime;
struct FLSTechniqueRuntimeDeleter { void operator()(FLSTechniqueRuntime* Ptr) const; };

UENUM(BlueprintType)
enum class ELSCombatPhase : uint8 { Ready, Windup, Active, Recovery };

UENUM(BlueprintType)
enum class ELSCombatEvent : uint8 {
    Started, ActiveOpened, ActiveClosed, Finished, Buffered,
    BufferExpired, BufferRejected, Cancelled
};

USTRUCT(BlueprintType)
struct FLSTechniqueTuning
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Technique",meta=(ClampMin="1",ClampMax="10000"))
    int32 WindupMS=280;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Technique",meta=(ClampMin="1",ClampMax="10000"))
    int32 ActiveMS=100;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Technique",meta=(ClampMin="1",ClampMax="10000"))
    int32 RecoveryMS=330;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Technique",meta=(ClampMin="0"))
    int32 CostPoints=18;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Technique",meta=(ClampMin="0"))
    int32 BufferWindowMS=100;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Charge",meta=(ClampMin="1"))
    int32 MinimumChargeMS=350;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Charge",meta=(ClampMin="1"))
    int32 FullChargeMS=1200;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Charge")
    bool bReleaseLeftOnly=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Charge",meta=(ClampMin="1",ClampMax="1000"))
    int32 HoldChargeThresholdMS=140;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Parry",meta=(ClampMin="0"))
    int32 ParryTapMaximumMS=250;
    // Directional evade preset, freely tunable before enabling.
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Evade",meta=(ClampMin="1",ClampMax="1000",Units="cm"))
    float EvadeDistanceCM=350.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Evade",meta=(ClampMin="50",ClampMax="2000"))
    int32 EvadeDurationMS=250;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Evade",meta=(ClampMin="0",ClampMax="3000"))
    int32 EvadeRecoveryMS=350;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Evade",meta=(ClampMin="0"))
    int32 EvadeCostPoints=14;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stamina",meta=(ClampMin="1"))
    int32 CapacityPoints=100;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stamina",meta=(ClampMin="0"))
    int32 RegenPointsPerSecond=20;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stamina",meta=(ClampMin="0"))
    int32 RegenDelayMS=300;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLSCombatSignal);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLSChargeSignal,float,ChargeFraction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLSBoundarySignal,ELSCombatEvent,Kind,int64,ActionID);

UCLASS(ClassGroup=(Larpsouls),meta=(BlueprintSpawnableComponent))
class LARPSOULSCOMBATLAB_API ULarpsoulsTechniqueComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    ULarpsoulsTechniqueComponent();
    virtual ~ULarpsoulsTechniqueComponent() override;
    virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Larpsouls|Tuning")
    FLSTechniqueTuning Tuning;
    // Deliberate opt-in; idle template is left unmodified.
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    bool EnableExperiment();
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void DisableExperiment();
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void FeedMouseEdge(bool bLeft,bool bPressed);
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void FeedSkillKeyEdge(bool bPressed);
    // Native arena adapter uses the same router with eligibility checked at
    // press, held threshold and release; no queued gesture during recovery.
    void FeedChargeButton(ELSChargeButton Button,bool bPressed,bool bCanAct);
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void AdvanceChargeInput(bool bCanAct);
    bool SetChargeInputMode(ELSChargeInputMode Mode);
    bool SetChargeTiming(int32 MinimumMS,int32 FullMS);
    void ResetChargeInputAfterFlush();
    // Bind ONE Enhanced Input action (default Shift); X=right, Y=forward,
    // sampled from the current movement input. bCanAct includes game-specific
    // attack, stun, death and menu gates. No other dodge plugin or polling.
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Evade")
    bool FeedEvadeEdge(bool bPressed,FVector2D MovementInput,bool bCanAct);
    void SetMobilityExemptMontage(UAnimMontage* Montage);
    UFUNCTION(BlueprintPure,Category="Larpsouls|Evade")
    bool IsEvadeBusy() const;
    UFUNCTION(BlueprintPure,Category="Larpsouls|Evade")
    bool IsEvadeActive() const;
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void Interrupt();
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void ResetAfterInputFlush();
    UFUNCTION(BlueprintPure,Category="Larpsouls|Technique")
    ELSCombatPhase GetPhase() const;
    UFUNCTION(BlueprintPure,Category="Larpsouls|Technique")
    float GetStaminaPoints() const;
    UFUNCTION(BlueprintPure,Category="Larpsouls|Technique")
    float GetChargeFraction() const;
    // Caller MUST have already validated the collision and team/target eligibility.
    // Merely accepts one hit per valid actor in the active window. Does not deal damage.
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    bool RegisterValidatedHit(AActor* Target);
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    bool TrySpendMobilityStamina(int32 CostPoints);
    UFUNCTION(BlueprintCallable,Category="Larpsouls|Technique")
    void SuspendReadyRegeneration(bool bSuspend);

    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSCombatSignal OnNormalAttackRequested;
    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSCombatSignal OnParryRequested;
    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSCombatSignal OnChargeStarted;
    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSCombatSignal OnChargeCancelled;
    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSChargeSignal OnSkillAccepted;
    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSBoundarySignal OnTechniqueBoundary;
    UPROPERTY(BlueprintAssignable,Category="Larpsouls|Events") FLSCombatSignal OnExperimentDisabled;
private:
    void HandleChargeIntent(const larpsouls::combat::Intent& Intent);
    void DrainBoundaries();
    void CancelEvadeMotion();
    TUniquePtr<FLSTechniqueRuntime,FLSTechniqueRuntimeDeleter> Runtime;
    TWeakObjectPtr<UAnimMontage> MobilityExemptMontage;
};


