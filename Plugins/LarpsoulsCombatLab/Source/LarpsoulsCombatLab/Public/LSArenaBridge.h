#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/EngineBaseTypes.h"
#include "LarpsoulsTechniqueComponent.h"
#include "LSArenaBridge.generated.h"
class ACharacter;
class APlayerController;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class UInputAction;
class ULarpsoulsTechniqueComponent;
class UStaticMeshComponent;
class ULSFirstPersonSwordViewModel;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UPointLightComponent;
class USoundBase;
class UAudioComponent;
struct FLSArenaRuntime;
struct FLSArenaRuntimeDeleter { void operator()(FLSArenaRuntime* Ptr) const; };

// Optional adapter only for the stock local combat arena. Unmodified template
// and gamepad mappings remain in place. One higher-priority keyboard context.
UCLASS()
class LARPSOULSCOMBATLAB_API ULSArenaBridge : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    ULSArenaBridge();
    virtual ~ULSArenaBridge() override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual void Deinitialize() override;
    bool CanContinueSteelGuard(AActor* Attacker,ACharacter* Defender,double Press) const;
    // Call exactly once for a validated incoming sword contact, before damage.
    float ResolveIncomingSword(AActor* Attacker,AActor* Defender,const FVector& ContactPoint,bool bConfirmedSteel=false,double ContactAt=-1.,bool bTimedAssist=false);
    double TimedParryRadius(const ACharacter* Player,double SampleAt,double Regular) const;
    double GuardPressAt(const ACharacter* Player) const;
    bool IsAdaptiveGuardActive(const ACharacter* Player) const;
    uint64 VisibleSlash(const ACharacter* Player) const;
    bool IsLiveSlash(const ACharacter* Player,uint64 Swing) const;
    bool SlashAlreadyHit(const ACharacter* Player,const AActor* Target,uint64 Swing) const;
    void ShowCutFeedback(bool bIncoming,const TCHAR* Grade,float Scale,float Damage,float Coverage);
private:
    bool Attach(APlayerController* PC,ACharacter* Character);
    void Detach();
    bool AliveAndControlled() const;
    bool CanMobility() const;
    FVector2D MovementAxes() const;
    void MouseLeftDown(); void MouseLeftUp(); void MouseRightDown(); void MouseRightUp();
    void SkillKeyDown(); void SkillKeyUp(); void CancelChargeGesture(); void CancelSkillKeyGesture();
    void JumpDown(); void JumpUp();
    void EvadeDown(); void EvadeUp(); void SprintDown(); void SprintUp(); void LockDown();
    void ClearInputs();
    void OnBladeBindStarted();
    void OnBladeBindEnded(int32 PlayerPresses,int32 EnemyPresses,bool bPlayerLost,bool bCancelled);
    void UpdateSprint(float DeltaTime);
    void UpdateLock(float DeltaTime);
    void SetupSword();
    void LoadCombatSFX();
    USoundBase* ChooseCombatSFX(int32 First,int32 Count);
    void PlayCombatSFX(int32 First,int32 Count,float Volume,const FVector* Location=nullptr,float Pitch=1.f);
    void SteelFeedback(bool bMutual,const FVector& Location);
    void BeginChargeSFX();
    void StopChargeSFX();
    void UpdateSword(float DeltaTime);
    bool StartSlash(bool bSkill,float Fraction);
    void UpdateSlash(float DeltaTime);
    void SampleSlashAfterActors(UWorld* World,ELevelTick TickType,float DeltaTime);
    void StopSlash();
    void UpdateGuard();
    void StopGuard();
    void UpdateTrail(float DeltaTime);
    UFUNCTION() void NormalAttack();
    void BeginDefense();
    void EndDefense(bool bReportWhiff=false);
    void ToggleCombatLog();
    void CycleClashDebug();
    void Hint(const FString& Text,FColor Color=FColor::Silver);
    void DefenseHint(const FString& Text,FColor Color,bool bSticky=true);
    UFUNCTION() void ChargeStarted();
    UFUNCTION() void ChargeCancelled();
    UFUNCTION() void SkillAccepted(float Fraction);
    UFUNCTION() void TechniqueBoundary(ELSCombatEvent Kind,int64 ActionID);
    TUniquePtr<FLSArenaRuntime,FLSArenaRuntimeDeleter> State;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<ACharacter> Pawn;
    TWeakObjectPtr<UEnhancedInputComponent> Input;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> LocalInput;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Context;
    UPROPERTY(Transient) TObjectPtr<UInputAction> SkillKeyAction;
    UPROPERTY(Transient) TObjectPtr<ULarpsoulsTechniqueComponent> Technique;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Sword;
    UPROPERTY(Transient) TObjectPtr<ULSFirstPersonSwordViewModel> ViewSword;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Blade;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> BaseBlade;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Trail;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> ChargeLight;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> CombatSounds;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> ChargeAudio;
    int32 SFXSerial=0;
    int32 BladeIndex=INDEX_NONE;
    TArray<uint32> BindingHandles;
    friend class ULSArmedEnemies;
    FDelegateHandle PostActorTickHandle;
};




