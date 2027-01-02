#include "LSArenaBridge.h"
#include "LSArenaHud.h"
#include "LSArmedEnemies.h"
#include "LSBladeArc.h"
#include "LSGameplayCut.h"
#include "LSAdaptiveGuard.h"
#include "LSAnimationTrace.h"
#include "LSNormalSlashSpeed.h"
#include "LSSwordAnimInstance.h"
#include "LSWeaponVisualSettings.h"
#include "LSFirstPersonSwordViewModel.h"
#include "LSImpactCameraModifier.h"
#include "LSChargedSlashProjectile.h"
#include "LSHealthRegeneration.h"
#include "LarpsoulsOptions.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "UObject/StructOnScope.h"
#include "ProceduralMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "LarpsoulsTechniqueComponent.h"
#include "larpsouls/target_and_movement.hpp"
#include "larpsouls/blade_sweep.hpp"
#include "larpsouls/sword_defense.hpp"
#include "larpsouls/knockback.hpp"
#include "GameFramework/RootMotionSource.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"
#include "UnrealClient.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Components/PrimitiveComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

using namespace larpsouls::combat;
namespace {
FString Canonical(FString S)
{
    FString R;
    for(TCHAR C:S) if(FChar::IsAlnum(C)) R.AppendChar(FChar::ToLower(C));
    return R;
}
UFunction* FindNoArg(ACharacter* C,const TCHAR* Name)
{
    if(!C)return nullptr;
    for(TFieldIterator<UFunction> It(C->GetClass());It;++It)
        if(Canonical(It->GetName())==Name && It->NumParms==0 && It->ParmsSize==0)return *It;
    return nullptr;
}
bool Call(ACharacter* C,const TCHAR* Name)
{
    if(UFunction* F=FindNoArg(C,Name)){C->ProcessEvent(F,nullptr);return true;}return false;
}
const FProperty* Property(AActor* C,const TCHAR* Name)
{
    if(!C)return nullptr;
    for(TFieldIterator<FProperty> It(C->GetClass());It;++It)
        if(Canonical(It->GetName())==Name)return *It;
    return nullptr;
}
bool Bool(ACharacter* C,const TCHAR* Name)
{
    if(const auto* P=CastField<FBoolProperty>(Property(C,Name)))return P->GetPropertyValue_InContainer(C);
    return false;
}
bool Living(AActor* C)
{
    if(!IsValid(C)||C->IsActorBeingDestroyed())return false;
    if(const auto* P=CastField<FNumericProperty>(Property(C,TEXT("currenthp"))))
    {
        const void* V=P->ContainerPtrToValuePtr<void>(C);
        return P->IsFloatingPoint()?P->GetFloatingPointPropertyValue(V)>0:P->GetSignedIntPropertyValue(V)>0;
    }
    return false; // fail closed on an unknown character schema
}
bool HasClass(AActor* C,const TCHAR* Name)
{
    if(!IsValid(C))return false;
    for(const UClass* K=C->GetClass();K;K=K->GetSuperClass())if(K->GetName()==Name)return true;
    return false;
}
// The stock physics practice dummy implements BPI_Damageable but intentionally
// has no health pool. Health-required enemies and boxes still fail closed.
bool BladeDamageable(AActor* T)
{
    return HasClass(T,TEXT("BP_CombatEnemy_C"))||HasClass(T,TEXT("BP_Combat_DamageableBox_C"))||HasClass(T,TEXT("BP_Combat_Dummy_C"));
}
bool BladeTargetAlive(AActor* T)
{
    if(!IsValid(T)||T->IsActorBeingDestroyed())return false;
    if(HasClass(T,TEXT("BP_Combat_Dummy_C"))&&!Property(T,TEXT("currenthp")))
    {
        for(const UClass* C=T->GetClass();C;C=C->GetSuperClass())
            for(const auto& I:C->Interfaces)
                if(I.Class&&I.Class->GetName()==TEXT("BPI_Damageable_C"))return true;
        return false;
    }
    return Living(T);
}
ULSImpactCameraModifier* ImpactModifier(APlayerController* PC,bool bCreate)
{
    if(!IsValid(PC)||!IsValid(PC->PlayerCameraManager))return nullptr;
    auto* Manager=PC->PlayerCameraManager.Get();
    auto* Modifier=Cast<ULSImpactCameraModifier>(Manager->FindCameraModifierByClass(ULSImpactCameraModifier::StaticClass()));
    if(!Modifier&&bCreate)Modifier=Cast<ULSImpactCameraModifier>(Manager->AddNewCameraModifier(ULSImpactCameraModifier::StaticClass()));
    return Modifier;
}
struct FMouseEdge { ELSChargeButton Button; bool bDown; };
struct FTrailSample { FVector Base,Tip; float Age; bool bSkill; };

// Diagnostics are per swing and observational only. Snapshot the mode when
// an attack starts so activating a console variable mid-swing cannot create
// misleading partial counts. No game debug output in shipping/test builds.
#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
TAutoConsoleVariable<int32> CVarLSBladeDiagnostics(
    TEXT("ls.BladeDiagnostics"),0,
    TEXT("Blade trace diagnostics: 0 off, 1 summaries, 2 draw, 3 draw + limited read-only all-object probe. Applies next swing."),
    ECVF_Default);
#endif
int32 BladeDiagMode()
{
#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
    return FMath::Clamp(CVarLSBladeDiagnostics.GetValueOnGameThread(),0,3);
#else
    return 0;
#endif
}
enum class EBladeDiagReason : uint8
{
    Invalid,Self,Dedup,UnknownClass,MissingHP,Dead,BodyBlocked,GripBlocked,DispatchRejected,Accepted,ProbeExcluded,ProbeOther,Count
};
const TCHAR* BladeReasonName(EBladeDiagReason R)
{
    switch(R)
    {
        case EBladeDiagReason::Invalid:return TEXT("invalid");
        case EBladeDiagReason::Self:return TEXT("self");
        case EBladeDiagReason::Dedup:return TEXT("dedup");
        case EBladeDiagReason::UnknownClass:return TEXT("unknownClass");
        case EBladeDiagReason::MissingHP:return TEXT("missingHP");
        case EBladeDiagReason::Dead:return TEXT("dead");
        case EBladeDiagReason::BodyBlocked:return TEXT("bodyBlocked");
        case EBladeDiagReason::GripBlocked:return TEXT("gripBlocked");
        case EBladeDiagReason::DispatchRejected:return TEXT("dispatchRejected");
        case EBladeDiagReason::Accepted:return TEXT("accepted");
        case EBladeDiagReason::ProbeExcluded:return TEXT("probeExcluded");
        case EBladeDiagReason::ProbeOther:return TEXT("probeOther");
        default:return TEXT("unknown");
    }
}
TOptional<double> BladeHP(AActor* Actor)
{
    if(!IsValid(Actor))return {};
    if(const auto* P=CastField<FNumericProperty>(Property(Actor,TEXT("currenthp"))))
    {
        const void* V=P->ContainerPtrToValuePtr<void>(Actor);
        return TOptional<double>(P->IsFloatingPoint()?P->GetFloatingPointPropertyValue(V):static_cast<double>(P->GetSignedIntPropertyValue(V)));
    }
    return {};
}
FString BladeHPText(TOptional<double> HP){return HP.IsSet()?FString::Printf(TEXT("%.2f"),HP.GetValue()):TEXT("n/a");}
FString HitComponentDescription(const FHitResult& Hit)
{
    const auto* C=Hit.GetComponent();
    return C?FString::Printf(TEXT("%s object=%d collision=%d profile=%s"),*C->GetName(),
        static_cast<int32>(C->GetCollisionObjectType()),static_cast<int32>(C->GetCollisionEnabled()),*C->GetCollisionProfileName().ToString()):TEXT("n/a");
}
struct FBladeDiag
{
    int32 Mode=0,Frames=0,Poses=0,ActiveFrames=0,ClosedFrames=0,RepeatedFrames=0,MissingPrevious=0,InvalidPose=0,
        Discontinuities=0,BudgetSkips=0,Samples=0,EmptySamples=0,Candidates=0,InitialOverlaps=0,ProbeSamples=0,Drawn=0;
    int32 Counts[static_cast<int32>(EBladeDiagReason::Count)]={};
    int32 ExamplesByReason[static_cast<int32>(EBladeDiagReason::Count)]={};
    int32 QueriedFrames=0;
    double MinDt=1.e9,MaxDt=0.,LastDt=0.,LastPos=0.,FirstActive=1.,LastActive=0.,ClipSeconds=0.,QueriedSeconds=0.,ClipLength=0.,MaxTravel=0.,MaxPoseAngle=0.,MaxActorTravel=0.;
    FString ClipName;
    const TCHAR* StopReason=TEXT("unspecified");
    TArray<FString> Examples;
    TSet<FString> ExampleKeys;
    TSet<uint32> CandidateActorIds;
    TArray<FString> Accepted;

    void Frame(float Dt)
    {
        if(!Mode)return;
        ++Frames;
        if(FMath::IsFinite(Dt)){LastDt=Dt;MinDt=FMath::Min(MinDt,static_cast<double>(Dt));MaxDt=FMath::Max(MaxDt,static_cast<double>(Dt));}
    }
    void Note(EBladeDiagReason Reason,const FHitResult& Hit,double Pos,const FVector& Point,const FString& Detail=FString())
    {
        if(!Mode)return;
        ++Counts[static_cast<int32>(Reason)];
        const AActor* Actor=Hit.GetActor();
        const FString Key=FString::Printf(TEXT("%s:%s"),BladeReasonName(Reason),Actor?*Actor->GetName():TEXT("none"));
        // Keep one example per actor/reason, bounded per swing. Accepted
        // targets are retained separately so dedup can never hide them.
        auto& Out=Reason==EBladeDiagReason::Accepted?Accepted:Examples;
        const int32 Limit=Reason==EBladeDiagReason::Accepted?8:12;
        const int32 ReasonIndex=static_cast<int32>(Reason);
        if(Out.Num()>=Limit||ExampleKeys.Contains(Key)||(Reason!=EBladeDiagReason::Accepted&&ExamplesByReason[ReasonIndex]>=1))return;
        ++ExamplesByReason[ReasonIndex];ExampleKeys.Add(Key);
        Out.Add(FString::Printf(TEXT("%s target=%s class=%s component=%s pos=%.4f montageSec=%.4f frameMs=%.2f initial=%d chosen=%s impact=%s location=%s %s"),
            BladeReasonName(Reason),Actor?*Actor->GetName():TEXT("none"),Actor?*Actor->GetClass()->GetName():TEXT("none"),
            *HitComponentDescription(Hit),Pos,Pos*ClipLength,LastDt*1000.,Hit.bStartPenetrating?1:0,*Point.ToCompactString(),
            *Hit.ImpactPoint.ToCompactString(),*Hit.Location.ToCompactString(),*Detail));
    }
    void Draw(const UWorld* World,const FVector& Base,const FVector& Tip,float Radius,FColor Color)
    {
#if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
        if(Mode<2||Drawn>=160||!World)return;
        ++Drawn;
        const FVector Delta=Tip-Base;
        const FVector Direction=Delta.GetSafeNormal();
        if(!Direction.IsNearlyZero())DrawDebugCapsule(World,(Base+Tip)*.5,static_cast<float>(Delta.Size()*.5)+Radius,
            Radius,FQuat::FindBetweenNormals(FVector::UpVector,Direction),Color,false,1.5f,0,.5f);
#else
        (void)World;(void)Base;(void)Tip;(void)Radius;(void)Color;
#endif
    }
    void Summary(bool bSkill,double Open,double Close,double Duration,float Radius) const
    {
        if(!Mode)return;
        FString Reasons;
        for(int32 I=0;I<static_cast<int32>(EBladeDiagReason::Count);++I)
            Reasons+=FString::Printf(TEXT(" %s=%d"),BladeReasonName(static_cast<EBladeDiagReason>(I)),Counts[I]);
        UE_LOG(LogTemp,Log,TEXT("LSBladeDiag: %s clip=%s stop=%s duration=%.3fs window=[%.3f,%.3f] observed=[%.3f,%.3f] clipped=%.4fs queried=%.4fs lastPos=%.4f radius=%.1f frames=%d poses=%d dtMs=[%.2f,%.2f] activeFrames=%d queriedFrames=%d closedFrames=%d repeat=%d missingPrevious=%d invalidPose=%d discontinuity=%d budget=%d travelMax=%.1f angleMax=%.1f actorTravelMax=%.1f samples=%d empty=%d candidates=%d uniqueCandidateActors=%d initial=%d probe=%d drawn=%d%s"),
            bSkill?TEXT("skill"):TEXT("normal"),*ClipName,StopReason,Duration,Open,Close,ActiveFrames?FirstActive:0.,LastActive,
            ClipSeconds,QueriedSeconds,LastPos,Radius,Frames,Poses,MinDt==1.e9?0.:MinDt*1000.,MaxDt*1000.,ActiveFrames,QueriedFrames,ClosedFrames,
            RepeatedFrames,MissingPrevious,InvalidPose,Discontinuities,BudgetSkips,MaxTravel,MaxPoseAngle,MaxActorTravel,
            Samples,EmptySamples,Candidates,CandidateActorIds.Num(),InitialOverlaps,ProbeSamples,Drawn,*Reasons);
        for(const auto& Entry:Accepted)UE_LOG(LogTemp,Log,TEXT("LSBladeDiag: %s"),*Entry);
        for(const auto& Entry:Examples)UE_LOG(LogTemp,Log,TEXT("LSBladeDiag: %s"),*Entry);
    }
};
}
struct FLSArenaRuntime
{
    TWeakObjectPtr<ULSArenaHud> ArenaHud;
    SwordDefense Defense;
    SwordDefenseRules DefenseRules;
    bool bDefenseContact=false;
    double LastPerfect=-100.;
    SprintPreference Sprint;
    LockTracker Lock;
    TWeakObjectPtr<ACharacter> Target;
    TArray<FMouseEdge> Mouse;
    ELSChargeInputMode ChargeMode=ELSChargeInputMode::HoldLMB;
    bool bChargeRearm=true,bChargeCancelPending=false;
    float BaseSpeed=0.f,OurSpeed=0.f;
    double SprintCostRemainder=0.;
    bool bSpeedOwned=false;
    double LockRemainder=0.0;
    bool bSprintActive=false,bInputsBlocked=false,bNormalHeld=false;
    bool bCharging=false,bSkillSwing=false,bSwordV5=false,bAlternateNext=false;
    double LastNormalAttackAt=-100.,LastNormalDuration=0.;
    TWeakObjectPtr<UClass> PreviousAnimClass;
    float SkillFraction=0.f;
    double SwingDuration=0.,ActiveOpen=0.,ActiveClose=0.;
    FVector BladeBaseLocal=FVector(0,0,13),BladeTipLocal=FVector(0,0,90);
    float SweepRadius=5.f;
    FBladeDiag BladeDiag;
    float ImpactShakeIntensity=0.f,ImpactShakeSeconds=.13f,SwingSFXVolume=0.f,ImpactSFXVolume=0.f;
    bool bSwingSoundPlayed=false;
    bool bImpactShakeOnSurfaces=false,bImpactFeedbackSent=false;
    int32 SurfaceProbeCount=0;
    TWeakObjectPtr<UAnimMontage> AttackMontage,GuardMontage;
    bool bGuardCharging=false,bEnergyActive=false,bRotationOverride=false,bOldOrient=false,bOldUseYaw=false;
    TArray<FTrailSample> TrailSamples;
    float ArcMin=180.f,ArcMax=-180.f;
    float BaseMinY=0.f,BaseMaxY=0.f,TipMinY=0.f,TipMaxY=0.f,TipMinX=0.f,TipMaxX=0.f;
    int32 ArcSamples=0;
    TSet<TWeakObjectPtr<AActor>> HitActors;
    FLSChargedSlashFlights SlashFlights;
    TSharedPtr<FLSChargedSlashLedger> SkillLedger;
    bool bProjectileLaunched=false;
    FTransform PreviousBlade,PreviousPawn;
    double SteelUntil=0.,BindRecoveryUntil=0.,ClashUntil=0.;
    TWeakObjectPtr<USkeletalMeshComponent> BindMesh;
    EVisibilityBasedAnimTickOption BindOldTick=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    bool bBindOldRate=false;
    uint64 SlashId=0;
    double LastAnimationTrace=-100.;
    double PreviousNormalized=0.;
    bool bPreviousBladeValid=false;
    TWeakObjectPtr<USkeletalMeshComponent> SwingMesh;
    EVisibilityBasedAnimTickOption OldAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    bool bOldUpdateRateOptimization=false;
};
void FLSArenaRuntimeDeleter::operator()(FLSArenaRuntime* Ptr) const { delete Ptr; }
ULSArenaBridge::ULSArenaBridge()=default;
ULSArenaBridge::~ULSArenaBridge()=default;
bool ULSArenaBridge::DoesSupportWorldType(EWorldType::Type T) const
{return T==EWorldType::Game||T==EWorldType::PIE||T==EWorldType::GamePreview;}
TStatId ULSArenaBridge::GetStatId() const
{RETURN_QUICK_DECLARE_CYCLE_STAT(ULSArenaBridge,STATGROUP_Tickables);}
bool ULSArenaBridge::Attach(APlayerController* PC,ACharacter* C)
{
    if(!IsValid(PC)||!HasClass(C,TEXT("BP_CombatCharacter_C"))||!Living(C))return false;
    if(!FindNoArg(C,TEXT("touchcomboattackstart"))||!FindNoArg(C,TEXT("touchcomboattackend"))||
       !FindNoArg(C,TEXT("touchchargedattackstart"))||!FindNoArg(C,TEXT("touchchargedattackend"))||
       !CastField<FBoolProperty>(Property(C,TEXT("isattacking")))||
       !CastField<FBoolProperty>(Property(C,TEXT("ischargingattack"))))return false;
    auto* EIC=Cast<UEnhancedInputComponent>(C->InputComponent);
    auto* LP=PC->GetLocalPlayer();
    auto* Sub=LP?LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
    if(!EIC||!Sub||!C->GetCharacterMovement())return false;
    Controller=PC;Pawn=C;Input=EIC;LocalInput=Sub;
    State.Reset(new FLSArenaRuntime());
    State->BaseSpeed=C->GetCharacterMovement()->MaxWalkSpeed;
    const auto Options=ULSOptionsLibrary::LoadOptions();
    State->ChargeMode=Options.ChargeInputMode;
    Technique=NewObject<ULarpsoulsTechniqueComponent>(C);
    Technique->Tuning.MinimumChargeMS=Options.SkillMinimumChargeMS;
    Technique->Tuning.FullChargeMS=Options.SkillFullChargeMS;
    C->AddInstanceComponent(Technique);
    Technique->RegisterComponent();
    if(!Technique->IsRegistered()||!Technique->EnableExperiment()){Detach();return false;}
    Technique->OnNormalAttackRequested.AddDynamic(this,&ULSArenaBridge::NormalAttack);
    Technique->OnChargeStarted.AddDynamic(this,&ULSArenaBridge::ChargeStarted);
    Technique->OnChargeCancelled.AddDynamic(this,&ULSArenaBridge::ChargeCancelled);
    Technique->OnSkillAccepted.AddDynamic(this,&ULSArenaBridge::SkillAccepted);
    Technique->OnTechniqueBoundary.AddDynamic(this,&ULSArenaBridge::TechniqueBoundary);
    Context=NewObject<UInputMappingContext>(this);
    auto Bind=[&](FKey K,void(ULSArenaBridge::*Down)(),void(ULSArenaBridge::*Up)(),void(ULSArenaBridge::*Cancel)()=nullptr)
    {
        UInputAction* A=NewObject<UInputAction>(Context);
        A->ValueType=EInputActionValueType::Boolean;
        A->bConsumeInput=true;
        Context->MapKey(A,K);
        BindingHandles.Add(EIC->BindAction(A,ETriggerEvent::Started,this,Down).GetHandle());
        if(Up)
        {
            BindingHandles.Add(EIC->BindAction(A,ETriggerEvent::Completed,this,Up).GetHandle());
            // A canceled action is NOT physical release. Never cast a skill
            // when focus, a menu or mapping rebuild cancels the action.
            BindingHandles.Add(EIC->BindAction(A,ETriggerEvent::Canceled,this,Cancel?Cancel:Up).GetHandle());
        }
        return A;
    };
    Bind(EKeys::LeftMouseButton,&ULSArenaBridge::MouseLeftDown,&ULSArenaBridge::MouseLeftUp,&ULSArenaBridge::CancelChargeGesture);
    Bind(EKeys::RightMouseButton,&ULSArenaBridge::MouseRightDown,&ULSArenaBridge::MouseRightUp,&ULSArenaBridge::CancelChargeGesture);
    SkillKeyAction=Bind(EKeys::E,&ULSArenaBridge::SkillKeyDown,&ULSArenaBridge::SkillKeyUp,&ULSArenaBridge::CancelSkillKeyGesture);
    SkillKeyAction->bConsumeInput=State->ChargeMode==ELSChargeInputMode::DedicatedKey;
    Bind(EKeys::SpaceBar,&ULSArenaBridge::JumpDown,&ULSArenaBridge::JumpUp);
    Bind(EKeys::LeftShift,&ULSArenaBridge::EvadeDown,&ULSArenaBridge::EvadeUp);
    Bind(EKeys::LeftControl,&ULSArenaBridge::SprintDown,&ULSArenaBridge::SprintUp);
    Bind(EKeys::Q,&ULSArenaBridge::LockDown,nullptr);
    Bind(EKeys::K,&ULSArenaBridge::CycleClashDebug,nullptr);
    Bind(EKeys::F10,&ULSArenaBridge::ToggleCombatLog,nullptr);
    FModifyContextOptions Opt;Opt.bIgnoreAllPressedKeysUntilRelease=true;
    Sub->AddMappingContext(Context,100,Opt);
    SetupSword();LoadCombatSFX();
    // Only cut over after every absolute sequence has been checked against this rig.
    if(Sword&&GetDefault<ULSWeaponVisualSettings>()->bUseSwordV5&&C->GetMesh()&&!C->GetCurrentMontage()&&ULSSwordAnimInstance::Preflight(C->GetMesh()))
    {
        auto* Mesh=C->GetMesh();State->PreviousAnimClass=Mesh->GetAnimClass();
        Mesh->SetAnimInstanceClass(ULSSwordAnimInstance::StaticClass());
        if(auto* A=Cast<ULSSwordAnimInstance>(Mesh->GetAnimInstance());A&&A->IsReady())
        {State->bSwordV5=true;UE_LOG(LogTemp,Log,TEXT("LSArena: %s sword locomotion active"),A->IsAuthored()?TEXT("authored"):TEXT("v5 fallback"));}
        else {Mesh->SetAnimInstanceClass(State->PreviousAnimClass.Get());State->PreviousAnimClass.Reset();UE_LOG(LogTemp,Warning,TEXT("LSArena: v5 cutover failed; retaining v4"));}
    }

    // GamePreview has no armed subsystem, so keep its standalone sampler.
    if(!GetWorld()->GetSubsystem<ULSArmedEnemies>())
        PostActorTickHandle=FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&ULSArenaBridge::SampleSlashAfterActors);
    Hint(TEXT("Combat Lab: Space jump | Ctrl sprint | Shift evade | Q lock | sword skill controls in Settings"));
    return true;
}
bool ULSArenaBridge::AliveAndControlled() const
{
    auto* C=Pawn.Get();auto* PC=Controller.Get();
    return Living(C)&&IsValid(PC)&&PC->GetPawn()==C&&PC->GetViewTarget()==C&&C->InputEnabled()&&
           !PC->IsPaused()&&!PC->IsMoveInputIgnored();
}
bool ULSArenaBridge::CanMobility() const
{
    auto* C=Pawn.Get();
    auto* W=GetWorld();auto* Armed=W?W->GetSubsystem<ULSArmedEnemies>():nullptr;
    if(State&&W&&((Armed&&Armed->IsBladeBindActive(C))||W->GetTimeSeconds()<State->ClashUntil||W->GetTimeSeconds()<State->BindRecoveryUntil))return false;
    return AliveAndControlled()&&!Bool(C,TEXT("isattacking"))&&!Bool(C,TEXT("ischargingattack"))&&
       (!C->GetCurrentMontage()||(State&&C->GetCurrentMontage()==State->GuardMontage.Get()))&&Technique&&Technique->GetPhase()==ELSCombatPhase::Ready;
}
FVector2D ULSArenaBridge::MovementAxes() const
{
    auto* PC=Controller.Get();auto* C=Pawn.Get();if(!PC||!C)return {};
    const double X=(PC->IsInputKeyDown(EKeys::D)||PC->IsInputKeyDown(EKeys::Right)?1:0)-
        (PC->IsInputKeyDown(EKeys::A)||PC->IsInputKeyDown(EKeys::Left)?1:0);
    const double Y=(PC->IsInputKeyDown(EKeys::W)||PC->IsInputKeyDown(EKeys::Up)?1:0)-
        (PC->IsInputKeyDown(EKeys::S)||PC->IsInputKeyDown(EKeys::Down)?1:0);
    if(X||Y)return {X,Y};
    const FVector V=C->GetLastMovementInputVector();
    const FRotator R(0,PC->GetControlRotation().Yaw,0);
    return {FVector::DotProduct(V,R.RotateVector(FVector::RightVector)),FVector::DotProduct(V,R.Vector())};
}
void ULSArenaBridge::MouseLeftDown(){if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>();Armed&&Armed->ConsumeBladeBindEdge(Pawn.Get(),true))return;if(State)State->Mouse.Add({ELSChargeButton::Left,true});}
void ULSArenaBridge::MouseLeftUp(){if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>();Armed&&Armed->ConsumeBladeBindEdge(Pawn.Get(),false))return;if(State)State->Mouse.Add({ELSChargeButton::Left,false});}
void ULSArenaBridge::MouseRightDown(){if(State)State->Mouse.Add({ELSChargeButton::Right,true});}
void ULSArenaBridge::MouseRightUp(){if(State)State->Mouse.Add({ELSChargeButton::Right,false});}
void ULSArenaBridge::SkillKeyDown(){if(State&&State->ChargeMode==ELSChargeInputMode::DedicatedKey)State->Mouse.Add({ELSChargeButton::SkillKey,true});}
void ULSArenaBridge::SkillKeyUp(){if(State&&State->ChargeMode==ELSChargeInputMode::DedicatedKey)State->Mouse.Add({ELSChargeButton::SkillKey,false});}
void ULSArenaBridge::CancelChargeGesture(){if(State){State->bChargeCancelPending=true;State->Mouse.Reset();}}
void ULSArenaBridge::CancelSkillKeyGesture(){if(State&&State->ChargeMode==ELSChargeInputMode::DedicatedKey)CancelChargeGesture();}
void ULSArenaBridge::JumpDown()
{
    auto* C=Pawn.Get();
    if(C&&CanMobility()&&C->GetCharacterMovement()->IsMovingOnGround()&&C->CanJump())
    {C->Jump();UE_LOG(LogTemp,Log,TEXT("LSArena: jump requested"));}
}
void ULSArenaBridge::JumpUp(){if(auto* C=Pawn.Get())C->StopJumping();}
void ULSArenaBridge::EvadeDown(){if(Technique&&Technique->FeedEvadeEdge(true,MovementAxes(),CanMobility()))Hint(FString::Printf(TEXT("Evade | stamina %.0f"),Technique->GetStaminaPoints()),FColor::Cyan);}
void ULSArenaBridge::EvadeUp(){if(Technique)Technique->FeedEvadeEdge(false,FVector2D::ZeroVector,false);}
void ULSArenaBridge::SprintDown(){if(State&&AliveAndControlled())State->Sprint.ctrl_edge(true);}
void ULSArenaBridge::SprintUp(){if(State)State->Sprint.ctrl_edge(false);}
void ULSArenaBridge::NormalAttack()
{
    if(State&&CanMobility())StartSlash(false,0.f);
}
void ULSArenaBridge::ShowCutFeedback(bool bIncoming,const TCHAR* Grade,float Scale,float Damage,float Coverage)
{
    if(!Grade||!*Grade||!FMath::IsFinite(Damage)||Damage<=0.f)return;
    if(State)if(auto* Hud=State->ArenaHud.Get())Hud->PushCut(bIncoming,Grade,Scale,Damage);
    UE_LOG(LogTemp,Log,TEXT("LSCut: %s %s multiplier=%.3f damage=%.3f coverage=%.3f"),
        bIncoming?TEXT("received"):TEXT("dealt"),Grade,Scale,Damage,Coverage);
}
void ULSArenaBridge::Hint(const FString& Text,FColor Color)
{
    if(State)if(auto* Hud=State->ArenaHud.Get())Hud->PushDebug(Text,Color);
    UE_LOG(LogTemp,Log,TEXT("LSArena: %s"),*Text);
}
void ULSArenaBridge::DefenseHint(const FString& Text,FColor Color,bool bSticky)
{
    if(State)if(auto* Hud=State->ArenaHud.Get())Hud->PushDebug(Text,Color,bSticky);
    UE_LOG(LogTemp,Log,TEXT("LSDefense: %s"),*Text);
}
void ULSArenaBridge::CycleClashDebug()
{
    if(!State||!AliveAndControlled())return;
    if(auto* Mode=IConsoleManager::Get().FindConsoleVariable(TEXT("ls.ClashDebug")))
    {
        const int32 Level=(FMath::Clamp(Mode->GetInt(),0,3)+1)%4;
        Mode->Set(Level,ECVF_SetByConsole);
        const TCHAR* Labels[]={TEXT("off"),TEXT("scores"),TEXT("scores + contact + recovery"),TEXT("all + verbose log")};
        const FString Message=FString::Printf(TEXT("Clash debug %d / %s"),Level,Labels[Level]);
        Hint(Message,FColor::Cyan);
        if(GEngine)
        {
            GEngine->RemoveOnScreenDebugMessage(739501);
            GEngine->AddOnScreenDebugMessage(739502,1.5f,FColor::Cyan,Message);
        }
    }
}
void ULSArenaBridge::ToggleCombatLog()
{
    if(State&&AliveAndControlled())if(auto* Hud=State->ArenaHud.Get())Hud->ToggleDebug();
}
void ULSArenaBridge::BeginDefense()
{
    if(!State||!Technique||!Sword||!CanMobility()||Technique->IsEvadeBusy()||State->bCharging||State->AttackMontage.IsValid())return;
    auto* Anim=Cast<ULSSwordAnimInstance>(Pawn->GetMesh()->GetAnimInstance());
    if(!Anim||!Anim->HasDefensePose())return;
    const double Now=GetWorld()->GetTimeSeconds();
    const auto Rules=SwordDefenseRules::with_window_ms(ULSOptionsLibrary::LoadOptions().ParryWindowMS);
    if(!State->Defense.can_begin(Now)){DefenseHint(TEXT("Parry unavailable: rearm cooldown"),FColor::Yellow);return;}
    if(!Technique->TrySpendMobilityStamina(Rules.start_cost)){DefenseHint(TEXT("Parry unavailable: low stamina"),FColor::Orange);return;}
    State->DefenseRules=Rules;State->bDefenseContact=false;
    State->Defense.begin(Now,Rules);
    Anim->SetDefenseVisualState(true,100.f);
    DefenseHint(FString::Printf(TEXT("Guard raised | perfect %.0f ms"),Rules.perfect_seconds*1000.),FColor::Cyan,false);
}
void ULSArenaBridge::EndDefense(bool bReportWhiff)
{
    if(!State)return;
    if(bReportWhiff&&State->Defense.held()&&!State->bDefenseContact)
        DefenseHint(TEXT("Parry whiff: no incoming contact"),FColor::Silver);
    State->Defense.end();
    if(Pawn.IsValid()&&Pawn->GetMesh())
        if(auto* Anim=Cast<ULSSwordAnimInstance>(Pawn->GetMesh()->GetAnimInstance()))Anim->SetDefenseVisualState(false,100.f);
}
bool ULSArenaBridge::IsAdaptiveGuardActive(const ACharacter* Player) const
{
    return GLSAdaptiveGuard.GetValueOnGameThread()!=0&&State&&Player&&Pawn.Get()==Player&&
        AliveAndControlled()&&State->Defense.held()&&!State->AttackMontage.IsValid()&&!State->bCharging;
}
double ULSArenaBridge::GuardPressAt(const ACharacter* Player) const
{
    if(!State||!IsAdaptiveGuardActive(Player))return -1.;
    const double Now=GetWorld()->GetTimeSeconds(),Age=State->Defense.elapsed(Now);
    return Age>=0.?Now-Age:-1.;
}
double ULSArenaBridge::TimedParryRadius(const ACharacter* Player,double SampleAt,double Regular) const
{
    if(!State||!IsAdaptiveGuardActive(Player)||!FMath::IsFinite(SampleAt))return Regular;
    const auto& Rules=State->DefenseRules;
    const bool Available=State->Defense.classify(SampleAt,1.,Rules)==SwordDefenseResult::Perfect;
    return larpsouls::combat::adaptive_guard::parry_radius(State->Defense.elapsed(SampleAt),Rules.perfect_seconds,
        Regular,ULSOptionsLibrary::LoadOptions().ParryAssistRadiusCM,Available);
}
bool ULSArenaBridge::CanContinueSteelGuard(AActor* Attacker,ACharacter* Defender,double Press) const
{
    if(Press<0.||!IsAdaptiveGuardActive(Defender)||!Technique||Technique->IsEvadeBusy()||
       !Controller.IsValid()||!CanMobility()||!Living(Attacker)||!FMath::IsNearlyEqual(GuardPressAt(Defender),Press,1.e-5))return false;
    const FVector Dir=(Attacker->GetActorLocation()-Defender->GetActorLocation()).GetSafeNormal2D();
    const FVector Forward=FRotator(0,Controller->GetControlRotation().Yaw,0).Vector();
    return State->Defense.classify(GetWorld()->GetTimeSeconds(),FVector::DotProduct(Forward,Dir),
        State->DefenseRules)==SwordDefenseResult::Block;
}

float ULSArenaBridge::ResolveIncomingSword(AActor* Attacker,AActor* Defender,const FVector& ContactPoint,bool bConfirmedSteel,double ContactAt,bool bTimedAssist)
{
    if(!State||!Technique||Defender!=Pawn.Get()||!Living(Attacker)||Attacker==Defender||
        Attacker->GetWorld()!=GetWorld()||ContactPoint.ContainsNaN())return 1.f;
    // An earlier or third-party hit never becomes invulnerability during a bind.
    if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>())Armed->CancelBladeBind(Pawn.Get());
    ULSHealthRegeneration::NoteCombat(Defender);
    if(!CanMobility()||Technique->IsEvadeBusy()||State->AttackMontage.IsValid()||State->bCharging)
    {
        DefenseHint(TEXT("Incoming hit: defense unavailable"),FColor::Orange);return 1.f;
    }
    // The enemy has already established LOS and valid contact. This layer only
    // resolves a directional, timed defense against that one incoming attack.
    const FVector Dir=(Attacker->GetActorLocation()-Defender->GetActorLocation()).GetSafeNormal2D();
    const FVector Forward=FRotator(0,Controller->GetControlRotation().Yaw,0).Vector();
    const double Now=GetWorld()->GetTimeSeconds();
    const double SampleAt=FMath::IsFinite(ContactAt)&&ContactAt>=Now-.125&&ContactAt<=Now?ContactAt:Now;
    const SwordDefenseRules& Rules=State->DefenseRules;
    const double Elapsed=State->Defense.elapsed(SampleAt)*1000.;
    const auto Outcome=larpsouls::combat::adaptive_guard::authorize(
        State->Defense.classify(SampleAt,FVector::DotProduct(Forward,Dir),Rules),bConfirmedSteel,GLSAdaptiveGuard.GetValueOnGameThread()!=0);
    State->bDefenseContact=true;
    // Expanded volume is exclusive to a valid, unconsumed perfect timing window.
    // It cannot silently become an ordinary late block.
    if(bTimedAssist&&Outcome!=SwordDefenseResult::Perfect)
    {DefenseHint(TEXT("PARRY ASSIST EXPIRED | no ordinary contact"),FColor::Orange);return 1.f;}
    const auto Options=ULSOptionsLibrary::LoadOptions();
    if(Outcome==SwordDefenseResult::Perfect)
    {
        State->Defense.consume_perfect();State->LastPerfect=Now;
        const float Feedback=Options.ParryFeedbackIntensity;
        if(auto* Hud=State->ArenaHud.Get())Hud->PulsePerfectParry(Feedback);
        if(Feedback>0.f)
        {
            PlayCombatSFX(3,1,FMath::Min(1.5f,Options.SwordImpactVolume*.48f*Feedback),&ContactPoint);
            if(CombatSounds.IsValidIndex(16)&&CombatSounds[16])PlayCombatSFX(16,1,FMath::Min(1.5f,Options.SwordImpactVolume*Feedback));
            if(auto* Impact=ImpactModifier(Controller.Get(),true))Impact->Trigger(FMath::Min(2.f,Options.ImpactShakeIntensity*1.2f*Feedback),.13f,false);
        }
        DefenseHint(FString::Printf(TEXT("PERFECT PARRY%s | %.0f / %.0f ms"),bTimedAssist?TEXT(" (ASSIST)"):TEXT(""),Elapsed,Rules.perfect_seconds*1000.),FColor::Cyan);
        UE_LOG(LogTemp,Log,TEXT("LSDefense: PERFECT attacker=%s multiplier=0"),*Attacker->GetName());
        return 0.f;
    }
    if(Outcome==SwordDefenseResult::Block)
    {
        if(!Technique->TrySpendMobilityStamina(Rules.block_cost)){EndDefense();DefenseHint(TEXT("Guard broken: low stamina"),FColor::Orange);return 1.f;}
        PlayCombatSFX(3,1,Options.SwordImpactVolume*.65f,&ContactPoint,.85f);
        DefenseHint(FString::Printf(TEXT("%s | %.0f ms"),bConfirmedSteel?TEXT("STEEL BLOCK"):TEXT("LEGACY BLOCK"),Elapsed),FColor::Yellow);
        UE_LOG(LogTemp,Log,TEXT("LSDefense: BLOCK attacker=%s multiplier=%.2f"),*Attacker->GetName(),Rules.block_multiplier);
        return Rules.block_multiplier;
    }
    if(State->Defense.held()&&GLSAdaptiveGuard.GetValueOnGameThread()!=0&&!bConfirmedSteel)
    {
        DefenseHint(FString::Printf(TEXT("BLOCK FAILED | no blade contact | %.0f ms"),Elapsed),FColor::Orange);
        UE_LOG(LogTemp,Log,TEXT("LSDefense: BLOCK FAILED attacker=%s multiplier=1"),*Attacker->GetName());
    }
    else DefenseHint(State->Defense.held()?TEXT("MISS | attack outside guard cone"):TEXT("HIT | no guard held"),FColor::Orange);
    return 1.f;
}
void ULSArenaBridge::ChargeStarted(){if(CanMobility()&&State){State->bCharging=true;BeginChargeSFX();Hint(TEXT("Charging sword skill"),FColor::Cyan);}else if(Technique)Technique->Interrupt();}
void ULSArenaBridge::ChargeCancelled(){if(State)State->bCharging=false;StopChargeSFX();Hint(TEXT("Charge cancelled"));}
void ULSArenaBridge::SkillAccepted(float Fraction)
{
    if(State)State->bCharging=false;StopChargeSFX();
    if(!AliveAndControlled()||Bool(Pawn.Get(),TEXT("isattacking"))||Bool(Pawn.Get(),TEXT("ischargingattack")))return;
    if(StartSlash(true,Fraction))
    {
        PlayCombatSFX(14,2,ULSOptionsLibrary::LoadOptions().SwordChargeVolume);
        Hint(FString::Printf(TEXT("Sword skill %.0f%% | stamina %.0f"),100*Fraction,Technique->GetStaminaPoints()),FColor::Cyan);
    }
}
void ULSArenaBridge::UpdateSprint(float DeltaTime)
{
    if(!State||!Technique||!Pawn.IsValid())return;
    auto* M=Pawn->GetCharacterMovement();if(!M)return;
    const bool Moving=!MovementAxes().IsNearlyZero();
    const bool bSlashing=State->AttackMontage.IsValid();
    const bool bAllowed=AliveAndControlled()&&!Technique->IsEvadeBusy()&&!Bool(Pawn.Get(),TEXT("isattacking"))&&!Bool(Pawn.Get(),TEXT("ischargingattack"));
    const auto Options=ULSOptionsLibrary::LoadOptions();
    bool Active=State->Sprint.active(Moving,M->IsMovingOnGround(),bAllowed,
        Options.SprintStaminaPerSecond==0||Technique->GetStaminaPoints()>=1.f);
    if(Options.SprintStaminaPerSecond==0)State->SprintCostRemainder=0.;
    if(Active&&!bSlashing&&Options.SprintStaminaPerSecond>0&&FMath::IsFinite(DeltaTime)&&DeltaTime>=0.f)
    {
        State->SprintCostRemainder+=double(DeltaTime)*Options.SprintStaminaPerSecond;
        const int32 Due=FMath::FloorToInt(State->SprintCostRemainder);
        State->SprintCostRemainder-=Due;
        if(Due>0&&!Technique->TrySpendMobilityStamina(Due))Active=false;
    }
    Technique->SuspendReadyRegeneration(Active);
    // Retain the unscaled template/ability speed. Never multiply our own
    // previous output, and respect external speed changes on the next tick.
    if(!State->bSpeedOwned||!FMath::IsNearlyEqual(M->MaxWalkSpeed,State->OurSpeed))
        State->BaseSpeed=M->MaxWalkSpeed;
    const float NewSpeed=State->BaseSpeed*Options.MovementSpeedMultiplier*
        (Active?Options.SprintMultiplier*(bSlashing?GetDefault<ULSWeaponVisualSettings>()->AttackSprintMultiplier:1.f):1.f);
    State->OurSpeed=NewSpeed;State->bSpeedOwned=true;
    M->MaxWalkSpeed=NewSpeed;
    if(State->bSprintActive!=Active)Hint(Active?TEXT("Sprint active"):TEXT("Sprint inactive"));
    State->bSprintActive=Active;
}
void ULSArenaBridge::LockDown()
{
    if(!State||!AliveAndControlled())return;
    if(State->Lock.target()){State->Lock.clear();State->Target.Reset();Hint(TEXT("Lock off"));return;}
    auto* PC=Controller.Get();FVector View;FRotator Rot;PC->GetPlayerViewPoint(View,Rot);
    std::vector<TargetObservation> Obs;TMap<uint32,ACharacter*> Candidates;
    for(TActorIterator<ACharacter> It(GetWorld());It;++It)
    {
        ACharacter* T=*It;
        if(!HasClass(T,TEXT("BP_CombatEnemy_C"))||!Living(T))continue;
        const FVector D=T->GetActorLocation()-View;const double Angle=FMath::FindDeltaAngleDegrees(Rot.Yaw,D.Rotation().Yaw);
        const uint32 ID=T->GetUniqueID();Candidates.Add(ID,T);Obs.push_back({ID,D.Size(),Angle,PC->LineOfSightTo(T),true});
    }
    if(State->Lock.toggle(Obs)){State->Target=Candidates.FindRef(static_cast<uint32>(*State->Lock.target()));Hint(TEXT("Lock on"),FColor::Cyan);}
    else Hint(TEXT("No visible enemy in range"));
}
void ULSArenaBridge::UpdateLock(float DeltaTime)
{
    if(!State||!State->Lock.target())return;
    auto* PC=Controller.Get();auto* T=State->Target.Get();
    std::vector<TargetObservation> Obs;
    FVector View;FRotator Rot;PC->GetPlayerViewPoint(View,Rot);
    if(Living(T))
    {
        const FVector D=T->GetActorLocation()-View;
        Obs.push_back({T->GetUniqueID(),D.Size(),FMath::FindDeltaAngleDegrees(Rot.Yaw,D.Rotation().Yaw),PC->LineOfSightTo(T),true});
    }
    const double Time=State->LockRemainder+DeltaTime*1000.0;
    const Millis Whole=static_cast<Millis>(Time);State->LockRemainder=Time-Whole;
    State->Lock.update(Whole,Obs);
    if(!State->Lock.target()){State->Target.Reset();Hint(TEXT("Lock lost"));return;}
    if(State->Lock.visible()&&Living(T))
    {
        FRotator Desired=(T->GetActorLocation()-View).Rotation();
        Desired.Roll=0.f;Desired.Pitch=FMath::ClampAngle(Desired.Pitch,-70.f,70.f);
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(),Desired,DeltaTime,12.f));
    }
}
void ULSArenaBridge::OnBladeBindStarted()
{
    if(!State)return;
    State->Mouse.Reset();State->bChargeRearm=true;State->bChargeCancelPending=false;
    EndDefense();State->bCharging=false;State->Sprint.reset_after_input_flush();StopChargeSFX();
    if(Technique)Technique->ResetChargeInputAfterFlush();
    Hint(TEXT("BLADE BIND | Mash left click"),FColor::Yellow);
}
void ULSArenaBridge::OnBladeBindEnded(int32 PlayerPresses,int32 EnemyPresses,bool bPlayerLost,bool bCancelled)
{
    if(!State)return;
    if(auto* Mesh=State->BindMesh.Get())
    {
        if(Mesh->VisibilityBasedAnimTickOption==EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)
            Mesh->VisibilityBasedAnimTickOption=State->BindOldTick;
        if(!Mesh->bEnableUpdateRateOptimizations)Mesh->bEnableUpdateRateOptimizations=State->bBindOldRate;
    }
    State->BindMesh.Reset();
    State->Mouse.Reset();State->bChargeRearm=true;State->bChargeCancelPending=false;
    if(Technique)Technique->ResetChargeInputAfterFlush();
    State->BindRecoveryUntil=GetWorld()->GetTimeSeconds()+(bCancelled?0.:bPlayerLost?.65:.16);
    State->SteelUntil=GetWorld()->GetTimeSeconds()+.16;
    if(!bCancelled)Hint(FString::Printf(TEXT("BLADE BIND %s | %d - %d"),
        PlayerPresses>EnemyPresses?TEXT("WON"):PlayerPresses<EnemyPresses?TEXT("LOST"):TEXT("DRAW"),
        PlayerPresses,EnemyPresses),PlayerPresses>EnemyPresses?FColor::Cyan:FColor::Yellow);
}
void ULSArenaBridge::ClearInputs()
{
    if(!State)return;
    if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>())Armed->CancelBladeBind(Pawn.Get());
    EndDefense();State->LastPerfect=-100.;
    State->SteelUntil=0.;State->BindRecoveryUntil=0.;State->ClashUntil=0.;
    if(Pawn.IsValid()&&Pawn->GetMesh())
        if(auto* Graph=Cast<ULSSwordAnimInstance>(Pawn->GetMesh()->GetAnimInstance()))
            Graph->CancelSteelContact();
    if(auto* Hud=State->ArenaHud.Get())Hud->ClearPerfectParry();
    if(Technique)Technique->ResetAfterInputFlush();
    State->Mouse.Reset();State->bChargeRearm=true;State->bChargeCancelPending=false;State->Sprint.reset_after_input_flush();StopChargeSFX();
    if(auto* Impact=ImpactModifier(Controller.Get(),false))Impact->ResetPulse();
    JumpUp();State->bAlternateNext=false;State->LastNormalAttackAt=-100.;
    State->bCharging=false;State->SlashFlights.Clear();State->BladeDiag.StopReason=TEXT("input_flush");StopSlash();StopGuard();State->TrailSamples.Reset();UpdateTrail(0.f);UpdateSword(0.f);
    State->Lock.clear();State->Target.Reset();
    if(State->bNormalHeld){Call(Pawn.Get(),TEXT("touchcomboattackend"));State->bNormalHeld=false;}
    UpdateSprint(0.f);
}
void ULSArenaBridge::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UWorld* W=GetWorld();if(!W||W->GetNetMode()!=NM_Standalone)return;
    auto* PC=W->GetFirstPlayerController();auto* C=PC?Cast<ACharacter>(PC->GetPawn()):nullptr;
    if(State&&(!IsValid(PC)||Pawn.Get()!=C||Controller.Get()!=PC||!Living(C))){Detach();}
    if(!State){if(IsValid(PC)&&PC->IsLocalController()&&!PC->IsPaused())Attach(PC,C);return;}
    auto* VP=W->GetGameViewport();
    ULSArenaHud::Sync(State->ArenaHud,PC,C,Technique,State->Target.Get(),DeltaTime);
    const bool Block=!AliveAndControlled()||(VP&&VP->Viewport&&!VP->Viewport->HasFocus());
    if(Block)
    {
        if(!State->bInputsBlocked){State->bInputsBlocked=true;ClearInputs();}
        else {State->Mouse.Reset();State->bChargeCancelPending=false;}
        return;
    }
    const bool Resumed=State->bInputsBlocked;
    State->bInputsBlocked=false;
    if(auto* Armed=W->GetSubsystem<ULSArmedEnemies>();Armed&&Armed->IsBladeBindActive(C)&&!Armed->PollBladeBindEscape(C))
    {
        State->Mouse.Reset();State->bChargeRearm=true;
        if(auto* Mesh=C->GetMesh();Mesh&&!State->BindMesh.IsValid())
        {
            State->BindMesh=Mesh;State->BindOldTick=Mesh->VisibilityBasedAnimTickOption;
            State->bBindOldRate=Mesh->bEnableUpdateRateOptimizations;
            Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Mesh->bEnableUpdateRateOptimizations=false;
        }
        C->ConsumeMovementInputVector();C->GetCharacterMovement()->StopMovementImmediately();
        UpdateSword(DeltaTime);
        return;
    }
    if(Technique)
    {
        // Apply saved controls only back in game. Rebuild boolean mappings
        // with held-key suppression, then drop all old/UI edges and wait
        // for the three action keys to be neutral before accepting presses.
        const auto Saved=ULSOptionsLibrary::LoadOptions();
        const auto Mode=Saved.ChargeInputMode;
        if(State->Mouse.IsEmpty()&&!State->bCharging&&!PC->IsInputKeyDown(EKeys::LeftMouseButton)&&
            !PC->IsInputKeyDown(EKeys::RightMouseButton)&&!PC->IsInputKeyDown(EKeys::E))
            Technique->SetChargeTiming(Saved.SkillMinimumChargeMS,Saved.SkillFullChargeMS);
        const bool Changed=Mode!=State->ChargeMode&&Technique->SetChargeInputMode(Mode);
        if(Changed)
        {
            State->ChargeMode=Mode;
            if(SkillKeyAction)SkillKeyAction->bConsumeInput=Mode==ELSChargeInputMode::DedicatedKey;
        }
        if(Changed||Resumed)
        {
            EndDefense();State->bChargeRearm=true;State->Mouse.Reset();Technique->ResetChargeInputAfterFlush();
            if(auto* Sub=LocalInput.Get())
            {
                FModifyContextOptions Opt;Opt.bIgnoreAllPressedKeysUntilRelease=true;Opt.bForceImmediately=true;
                Sub->RequestRebuildControlMappings(Opt,EInputMappingRebuildType::Rebuild);
            }
            State->bChargeCancelPending=false;
        }
        if(State->bChargeCancelPending)
        {
            EndDefense();Technique->ResetChargeInputAfterFlush();State->bChargeCancelPending=false;State->bChargeRearm=true;
        }
        auto& Q=State->Mouse;
        if(State->bChargeRearm)
        {
            Q.Reset();
            if(!PC->IsInputKeyDown(EKeys::LeftMouseButton)&&!PC->IsInputKeyDown(EKeys::RightMouseButton)&&
               !PC->IsInputKeyDown(EKeys::E))
            {
                Technique->ResetChargeInputAfterFlush();State->bChargeRearm=false;
            }
        }
        else
        {
            // Only legacy chords reorder identical-frame right-first presses.
            // Dedicated and hold modes use the player's actual edge order.
            if(State->ChargeMode==ELSChargeInputMode::LegacyChord)
                for(int i=0;i+1<Q.Num();++i)
                    if(Q[i].Button==ELSChargeButton::Left&&Q[i].bDown&&Q[i+1].Button==ELSChargeButton::Right&&Q[i+1].bDown)Q.Swap(i,i+1);
            // HoldLeft handles real releases before checking recovery. A
            // release on the first ready frame must not cue a stale charge.
            const bool HoldLeft=State->ChargeMode==ELSChargeInputMode::HoldLMB;
            if(!HoldLeft)Technique->AdvanceChargeInput(CanMobility());
            for(const auto& E:Q)
            {
                if(E.Button==ELSChargeButton::Right)
                {
                    if(E.bDown&&!PC->IsInputKeyDown(EKeys::LeftMouseButton)&&!PC->IsInputKeyDown(EKeys::E))BeginDefense();
                    else if(!E.bDown)EndDefense(true);
                }else if(E.bDown)EndDefense();
                Technique->FeedChargeButton(E.Button,E.bDown,CanMobility());
                if(E.Button==ELSChargeButton::Left&&!E.bDown&&State->bNormalHeld)
                {Call(C,TEXT("touchcomboattackend"));State->bNormalHeld=false;}
            }
            if(HoldLeft&&!State->bChargeCancelPending)
            {
                if(State->Defense.held()&&PC->IsInputKeyDown(EKeys::LeftMouseButton))EndDefense();
                Technique->AdvanceChargeInput(CanMobility());
            }
            Q.Reset();
        }
    }
    if(State->Defense.held()&&(!CanMobility()||Technique->IsEvadeBusy()||State->AttackMontage.IsValid()||State->bCharging||!PC->IsInputKeyDown(EKeys::RightMouseButton)))EndDefense();
    UpdateSprint(DeltaTime);UpdateLock(DeltaTime);UpdateGuard();UpdateSword(DeltaTime);
    if(State->bSwordV5)
        if(auto* A=Cast<ULSSwordAnimInstance>(C->GetMesh()->GetAnimInstance()))
        {
            if(Technique->IsEvadeBusy()||State->bCharging||(State->Defense.held()&&!A->HoldsGuardContactPose()))
            {
                A->CancelSteelContact();State->SteelUntil=0.;
            }
            A->SetCombatVisualState(State->bSprintActive,State->bCharging,State->AttackMontage.IsValid());
            A->SetDefenseVisualState(State->Defense.held(),float(W->GetTimeSeconds()-State->LastPerfect));
        }
}
void ULSArenaBridge::Detach()
{
    if(PostActorTickHandle.IsValid()){FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);PostActorTickHandle.Reset();}
    if(State)ULSArenaHud::Stop(State->ArenaHud);
    if(State)ClearInputs();
    if(State&&State->bSpeedOwned&&Pawn.IsValid())
        if(auto* M=Pawn->GetCharacterMovement();M&&FMath::IsNearlyEqual(M->MaxWalkSpeed,State->OurSpeed))
            M->MaxWalkSpeed=State->BaseSpeed;
    if(State&&State->bSwordV5&&Pawn.IsValid()&&Pawn->GetMesh()&&Cast<ULSSwordAnimInstance>(Pawn->GetMesh()->GetAnimInstance()))
        Pawn->GetMesh()->SetAnimInstanceClass(State->PreviousAnimClass.Get());
    if(LocalInput.IsValid()&&Context)LocalInput->RemoveMappingContext(Context);
    if(Input.IsValid())for(uint32 ID:BindingHandles)Input->RemoveBindingByHandle(ID);
    BindingHandles.Reset();Context=nullptr;SkillKeyAction=nullptr;StopChargeSFX();CombatSounds.Reset();
    if(ViewSword){ViewSword->ShutdownPresentation();ViewSword->DestroyComponent();ViewSword=nullptr;}
    if(Trail){Trail->DestroyComponent();Trail=nullptr;}if(ChargeLight){ChargeLight->DestroyComponent();ChargeLight=nullptr;}
    if(Sword){Sword->DestroyComponent();Sword=nullptr;}Blade=nullptr;BaseBlade=nullptr;BladeIndex=INDEX_NONE;
    if(Technique){Technique->DisableExperiment();Technique->DestroyComponent();Technique=nullptr;}
    State.Reset();Pawn.Reset();Controller.Reset();Input.Reset();LocalInput.Reset();
}
void ULSArenaBridge::Deinitialize(){Detach();Super::Deinitialize();}


void ULSArenaBridge::SetupSword()
{
    auto* C=Pawn.Get();if(!C||!C->GetMesh())return;
    const auto* Settings=GetDefault<ULSWeaponVisualSettings>();
    UStaticMesh* Mesh=Settings->SwordMesh.LoadSynchronous();
    if(!Mesh){UE_LOG(LogTemp,Warning,TEXT("LSArena: sword mesh not imported; see PLAYABLE-ARENA.md"));return;}
    Sword=NewObject<UStaticMeshComponent>(C,TEXT("LS_ReplaceableSword"));
    C->AddInstanceComponent(Sword);
    Sword->SetStaticMesh(Mesh);
    Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sword->SetGenerateOverlapEvents(false);
    Sword->SetMobility(EComponentMobility::Movable);
    Sword->SetupAttachment(C->GetMesh(),Settings->HandSocket);
    Sword->RegisterComponent();
    BladeIndex=Sword->GetMaterialIndex(Settings->BladeSlot);
    if(BladeIndex!=INDEX_NONE)
    {
        BaseBlade=Sword->GetMaterial(BladeIndex);
        if(UMaterialInterface* Material=Settings->ChargeBladeMaterial.LoadSynchronous())Blade=UMaterialInstanceDynamic::Create(Material,Sword);
    }
    ChargeLight=NewObject<UPointLightComponent>(C,TEXT("LS_ChargeLight"));
    C->AddInstanceComponent(ChargeLight);ChargeLight->SetupAttachment(Sword);
    ChargeLight->SetRelativeLocation(FVector(0,0,48));ChargeLight->SetLightColor(FLinearColor(.02f,.8f,1.f));
    ChargeLight->SetIntensity(0.f);ChargeLight->SetAttenuationRadius(180.f);ChargeLight->SetCastShadows(false);ChargeLight->RegisterComponent();
    Trail=NewObject<UProceduralMeshComponent>(C,TEXT("LS_BladeTrail"));
    C->AddInstanceComponent(Trail);Trail->SetAbsolute(true,true,true);Trail->SetWorldTransform(FTransform::Identity);
    Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);Trail->SetGenerateOverlapEvents(false);Trail->SetCastShadow(false);
    Trail->RegisterComponent();
    if(auto* Mat=Settings->TrailMaterial.LoadSynchronous())Trail->SetMaterial(0,Mat);
    ViewSword=NewObject<ULSFirstPersonSwordViewModel>(C,TEXT("LS_FirstPersonSword"));
    if(ViewSword)
    {
        C->AddInstanceComponent(ViewSword);
        ViewSword->SetupAttachment(C->GetRootComponent());
        ViewSword->InitializePresentation(Sword,C->GetMesh(),Trail);
        ViewSword->RegisterComponent();
        if(!ViewSword->IsRegistered())
        {
            ViewSword->ShutdownPresentation();ViewSword->DestroyComponent();ViewSword=nullptr;
        }
    }
    UpdateSword(0.f);
    UE_LOG(LogTemp,Log,TEXT("LSArena: sword attached, blade MID=%s"),Blade?TEXT("yes"):TEXT("no"));
}
// Original locally imported SoundWaves; missing assets fail silent, never change combat.
void ULSArenaBridge::LoadCombatSFX()
{
    CombatSounds.Reset();SFXSerial=0;int32 Found=0;
    const TCHAR* Groups[]={TEXT("SwordWhoosh"),TEXT("ImpactMetal"),TEXT("ImpactWood"),TEXT("ImpactBody"),TEXT("MagicCharge"),TEXT("MagicRelease"),TEXT("PerfectParry")};
    for(int32 G=0;G<7;++G)for(int32 I=1;I<=(G<4?3:G<6?2:1);++I)
    {
        const FString Name=FString::Printf(TEXT("LS_%s_%02d"),Groups[G],I);
        const FString Path=FString::Printf(TEXT("/Game/Larpsouls/Audio/Combat/%s.%s"),*Name,*Name);
        USoundBase* S=LoadObject<USoundBase>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        CombatSounds.Add(S);if(S)++Found;
    }
    UE_LOG(LogTemp,Log,TEXT("LSArena: combat sound assets ready %d/%d"),Found,CombatSounds.Num());
}
USoundBase* ULSArenaBridge::ChooseCombatSFX(int32 First,int32 Count)
{
    if(Count<=0||!CombatSounds.IsValidIndex(First)||!CombatSounds.IsValidIndex(First+Count-1))return nullptr;
    const int32 Index=First+(SFXSerial%Count);SFXSerial=(SFXSerial+1)%600;
    return CombatSounds[Index].Get();
}
void ULSArenaBridge::SteelFeedback(bool bMutual,const FVector& Location)
{
    const auto Options=ULSOptionsLibrary::LoadOptions();
    const float Strength=FMath::Clamp(Options.ParryFeedbackIntensity,0.f,1.5f);
    if(State)if(auto* Hud=State->ArenaHud.Get())Hud->PulseSteel(bMutual,Strength);
    const float Volume=FMath::Clamp(Options.SwordImpactVolume,0.f,1.5f);
    // Original metal clips only. Mutual contact: bright broad clang with
    // a low metallic undertone; enemy guard: short dry higher pitched ring.
    PlayCombatSFX(bMutual?4:5,1,Volume*(bMutual?.95f:.83f),&Location,bMutual?1.12f:1.34f);
    if(bMutual)PlayCombatSFX(5,1,Volume*.32f,&Location,.76f);
    if(Strength>0.f)if(auto* Impact=ImpactModifier(Controller.Get(),true))
        Impact->Trigger(FMath::Min(2.f,Options.ImpactShakeIntensity*Strength*(bMutual?1.1f:.65f)),bMutual?.13f:.08f,false);
    UE_LOG(LogTemp,Log,TEXT("LSArena: steel feedback kind=%s strength=%.2f"),bMutual?TEXT("mutual"):TEXT("enemy_guard"),Strength);
}
void ULSArenaBridge::PlayCombatSFX(int32 First,int32 Count,float Volume,const FVector* Location,float Pitch)
{
    if(!FMath::IsFinite(Volume)||Volume<=0.f)return;
    if(auto* Clip=ChooseCombatSFX(First,Count))
    {
        if(Location&&!Location->ContainsNaN())UGameplayStatics::PlaySoundAtLocation(this,Clip,*Location,Volume,Pitch);
        else UGameplayStatics::PlaySound2D(this,Clip,Volume,Pitch);
        UE_LOG(LogTemp,Log,TEXT("LSArena: SFX %s volume=%.2f"),*Clip->GetName(),Volume);
    }
}
void ULSArenaBridge::BeginChargeSFX()
{
    StopChargeSFX();const float Volume=ULSOptionsLibrary::LoadOptions().SwordChargeVolume;
    if(Volume>0.f)if(auto* Clip=ChooseCombatSFX(12,2))
    {
        ChargeAudio=UGameplayStatics::SpawnSound2D(this,Clip,Volume);
        UE_LOG(LogTemp,Log,TEXT("LSArena: SFX %s volume=%.2f"),*Clip->GetName(),Volume);
    }
}
void ULSArenaBridge::StopChargeSFX()
{
    if(IsValid(ChargeAudio)&&ChargeAudio->IsPlaying())ChargeAudio->FadeOut(.06f,0.f);
    ChargeAudio=nullptr;
}
void ULSArenaBridge::UpdateSword(float DeltaTime)
{
    (void)DeltaTime;
    auto* C=Pawn.Get();if(!State||!IsValid(Sword)||!C||!C->GetMesh())return;
    auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>();
    if(ViewSword)ViewSword->SetCombatMotionActive((Armed&&Armed->IsBladeBindActive(C))||GetWorld()->GetTimeSeconds()<State->SteelUntil||State->bCharging||State->AttackMontage.IsValid()||State->Defense.held());
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    const FName Socket=S->HandSocket;
    if(!C->GetMesh()->DoesSocketExist(Socket)){Sword->SetVisibility(false);return;}
    Sword->SetVisibility(true);
    if(Sword->GetAttachParent()!=C->GetMesh()||Sword->GetAttachSocketName()!=Socket)
        Sword->AttachToComponent(C->GetMesh(),FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
    Sword->SetRelativeLocationAndRotation(S->HandOffset,S->HandRotation);
    Sword->SetRelativeScale3D(FVector(S->HandScale));
    float Glow=0.f;
    if(State->bCharging&&Technique)Glow=S->MaxGlow*(.15f+.85f*FMath::Clamp(Technique->GetChargeFraction(),0.f,1.f));
    if(State->AttackMontage.IsValid()&&State->bSkillSwing)
        Glow=FMath::Max(Glow,S->MaxGlow*FMath::Max(.35f,State->SkillFraction));
    const double PerfectAge=GetWorld()->GetTimeSeconds()-State->LastPerfect;
    if(PerfectAge>=0.&&PerfectAge<.24)
        Glow=FMath::Max(Glow,S->MaxGlow*ULSOptionsLibrary::LoadOptions().ParryFeedbackIntensity*FMath::Square(float(1.-PerfectAge/.24)));
    const bool Energy=Glow>0.f&&Blade&&BladeIndex!=INDEX_NONE;
    if(Energy!=State->bEnergyActive){Sword->SetMaterial(BladeIndex,Energy?static_cast<UMaterialInterface*>(Blade.Get()):BaseBlade.Get());State->bEnergyActive=Energy;UE_LOG(LogTemp,Log,TEXT("LSArena: visible energy blade %s"),Energy?TEXT("on"):TEXT("off"));}
    if(Blade)Blade->SetScalarParameterValue(TEXT("GlowStrength"),FMath::Max(2.f,Glow));
    if(ChargeLight)ChargeLight->SetIntensity(Energy?Glow*8.f:0.f);
}
bool ULSArenaBridge::StartSlash(bool bSkill,float Fraction)
{
    if(!State||State->AttackMontage.IsValid()||!AliveAndControlled()||!Sword||GetWorld()->GetTimeSeconds()<State->ClashUntil)return false;
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    auto* Mesh=Pawn->GetMesh();
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Mesh||!Mesh->DoesSocketExist(S->HandSocket))return false;
    const bool bMoving=Pawn->GetVelocity().SizeSquared2D()>2500.f||!MovementAxes().IsNearlyZero();
    UAnimSequence* Sequence=bMoving?(bSkill?S->SkillAnimation.LoadSynchronous():S->NormalAnimation.LoadSynchronous()):(bSkill?S->PlantedSkillAnimation.LoadSynchronous():S->PlantedNormalAnimation.LoadSynchronous());
    bool bAlternate=false;
    ACharacter* OpeningEnemy=nullptr;uint64 OpeningEnemySerial=0;
    const double Now=GetWorld()->GetTimeSeconds();
    if(State->bSwordV5)
    {
        if(auto* SwordAnim=Cast<ULSSwordAnimInstance>(Anim))
        {
            if(!bSkill&&SwordAnim->HasAlternateAttack())
            {
                namespace ag=larpsouls::combat::adaptive_guard;
                const bool Predict=GLSPredictOpeningSlash.GetValueOnGameThread()!=0;
                const bool Continuing=ag::combo_continues(Now-State->LastNormalAttackAt,State->LastNormalDuration,S->NormalComboResetSeconds,Predict);
                int32 Side=-1;
                if(Predict&&!Continuing)
                    if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>())
                        Side=Armed->PredictedOpeningSlash(Pawn.Get(),OpeningEnemy,OpeningEnemySerial);
                bAlternate=ag::choose_alternate(Continuing,State->bAlternateNext,Side);
            }
            Sequence=SwordAnim->AttackClip(bSkill,bAlternate);
        }
        else return false;
    }
    if(!Anim||!Sequence||Sequence->IsValidAdditive()==State->bSwordV5||Sequence->GetPlayLength()<=0.f)
    {Hint(TEXT("Sword animation not available"));return false;}
    // The skill window follows the accepted Technique clock; the normal window
    // remains author-tunable. Normalize once per swing to the actual montage.
    const auto* SwordAnim=Cast<ULSSwordAnimInstance>(Anim);
    const bool bAuthored=State->bSwordV5&&SwordAnim&&SwordAnim->IsAuthored();
    const float Duration=FMath::Max(.1f,bSkill?(bAuthored?S->AuthoredSkillSeconds:S->SkillSwingSeconds):S->NormalSwingSeconds / LSNormalSlashSpeed());
    if(!FMath::IsFinite(Duration)||(bSkill&&!Technique)||!FMath::IsFinite(S->BladeSweepRadius))return false;
    const double Open=bSkill?Technique->Tuning.WindupMS/(Duration*1000.):(bAuthored?(bAlternate?S->AuthoredAlternateOpen:S->AuthoredNormalOpen):S->NormalActiveOpen);
    const double Close=bSkill?(static_cast<double>(Technique->Tuning.WindupMS)+Technique->Tuning.ActiveMS)/(Duration*1000.):(bAuthored?(bAlternate?S->AuthoredAlternateClose:S->AuthoredNormalClose):S->NormalActiveClose);
    if(!FMath::IsFinite(Open)||!FMath::IsFinite(Close)||Open<0.||Close>1.||Open>=Close||
       S->BladeBaseLocal.ContainsNaN()||S->BladeTipLocal.ContainsNaN()||S->BladeBaseLocal.Equals(S->BladeTipLocal))return false;
    StopGuard();
    UAnimMontage* Montage=Anim->PlaySlotAnimationAsDynamicMontage(Sequence,State->bSwordV5?ULSSwordAnimInstance::SwordSlot:S->AnimationSlot,bSkill?.04f:.10f,bSkill?.08f:.14f,float(Sequence->GetPlayLength()/Duration*LSPhaseClock(bAuthored&&!bSkill,Open,Close).rate(0.)),1,0.f,0.f);
    if(!Montage)return false;
    EndDefense();
    State->bAlternateNext=!bSkill&&bAuthored&&!bAlternate;
    State->LastNormalAttackAt=bSkill?-100.:Now;
    State->LastNormalDuration=bSkill?0.:Duration;
    if(auto* Graph=Cast<ULSSwordAnimInstance>(Anim))Graph->SetSteelSource(Sequence);
    State->SteelUntil=0.;
    ++State->SlashId;State->LastAnimationTrace=-100.;
    LSTraceEvent(GetWorld(),TEXT("player_swing_start"),Pawn.Get(),nullptr,State->SlashId,0.,Duration);
    if(OpeningEnemy)
    {
        LSTraceEvent(GetWorld(),bAlternate?TEXT("opening_slash_match_b"):TEXT("opening_slash_match_a"),
            Pawn.Get(),OpeningEnemy,State->SlashId,0.,double(OpeningEnemySerial));
        UE_LOG(LogTemp,Log,TEXT("LSArena: predictive combo opener %s matched %s"),bAlternate?TEXT("B"):TEXT("A"),*OpeningEnemy->GetName());
    }
    State->AttackMontage=Montage;State->bSkillSwing=bSkill;State->SkillFraction=Fraction;
    State->BladeDiag=FBladeDiag{};State->BladeDiag.Mode=BladeDiagMode();
    const FLSOptions Options=ULSOptionsLibrary::LoadOptions();
    State->ImpactShakeIntensity=Options.ImpactShakeIntensity;
    State->ImpactShakeSeconds=Options.ImpactShakeDurationMS/1000.f;
    State->bImpactShakeOnSurfaces=Options.bImpactShakeOnSurfaces;
    State->bImpactFeedbackSent=false;State->SurfaceProbeCount=0;
    State->SwingSFXVolume=Options.SwordSwingVolume;State->ImpactSFXVolume=Options.SwordImpactVolume;State->bSwingSoundPlayed=false;
    if(State->BladeDiag.Mode){State->BladeDiag.ClipName=Sequence->GetPathName();State->BladeDiag.ClipLength=Montage->GetPlayLength();}
    if(auto* A=Cast<ULSSwordAnimInstance>(Anim))A->SetCombatVisualState(State->bSprintActive,false,true);
    State->SwingDuration=Duration;State->ActiveOpen=Open;State->ActiveClose=Close;
    State->BladeBaseLocal=S->BladeBaseLocal;
    State->BladeTipLocal=blade::extended_tip(S->BladeBaseLocal,S->BladeTipLocal,Options.SwordReachMultiplier);
    State->SweepRadius=float(blade::hit_radius(Options.SwordHitboxRadiusCM));
    // Offscreen/FPP sword collision still requires the actual evaluated bones.
    // Scope the additional evaluation expense and restore the template flags.
    State->SwingMesh=Mesh;State->OldAnimTickOption=Mesh->VisibilityBasedAnimTickOption;
    State->bOldUpdateRateOptimization=Mesh->bEnableUpdateRateOptimizations;
    Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Mesh->bEnableUpdateRateOptimizations=false;
    State->bProjectileLaunched=false;State->SkillLedger.Reset();if(bSkill)State->SkillLedger=MakeShared<FLSChargedSlashLedger>();
    State->HitActors.Reset();State->TrailSamples.Reset();State->bPreviousBladeValid=false;State->ArcMin=180.f;State->ArcMax=-180.f;State->ArcSamples=0;
    State->bRotationOverride=true;State->bOldOrient=Pawn->GetCharacterMovement()->bOrientRotationToMovement;State->bOldUseYaw=Pawn->bUseControllerRotationYaw;
    Pawn->GetCharacterMovement()->bOrientRotationToMovement=false;Pawn->bUseControllerRotationYaw=true;Pawn->SetActorRotation(FRotator(0,Controller->GetControlRotation().Yaw,0));
    // Capture the initial pose at montage time zero. Subsequent samples happen
    // after actor/mesh ticks and include inactive frames, so entry is not lost.
    State->PreviousBlade=Sword->GetRelativeTransform()*Mesh->GetSocketTransform(S->HandSocket,RTS_World);
    State->PreviousPawn=Pawn->GetActorTransform();State->PreviousNormalized=0.;
    State->bPreviousBladeValid=!State->PreviousBlade.ContainsNaN()&&!State->PreviousPawn.ContainsNaN();
    if(State->bPreviousBladeValid)
        if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>())
        {
            FLSSteelImpact Initial;
            Armed->FindSteel(Pawn.Get(),State->SlashId,FLSBladeArc(State->PreviousBlade,State->PreviousBlade),0.,0.,Initial);
        }
    UE_LOG(LogTemp,Log,TEXT("LSArena: weighted slash %s %s clip=%s aimPitch=%.1f"),bSkill?TEXT("skill"):TEXT("normal"),bMoving?TEXT("moving"):TEXT("planted"),*Sequence->GetName(),Controller->GetControlRotation().GetNormalized().Pitch);
    return true;
}
bool ULSArenaBridge::IsLiveSlash(const ACharacter* Player,uint64 Swing) const
{
    if(!State||Pawn.Get()!=Player||State->SlashId!=Swing||!State->AttackMontage.IsValid())return false;
    auto* Mesh=State->SwingMesh.Get();
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    return Anim&&Anim->Montage_IsPlaying(State->AttackMontage.Get())&&Anim->GetCurrentActiveMontage()==State->AttackMontage.Get();
}
bool ULSArenaBridge::SlashAlreadyHit(const ACharacter* Player,const AActor* Target,uint64 Swing) const
{
    return State&&Pawn.Get()==Player&&State->SlashId==Swing&&Target&&State->HitActors.Contains(TWeakObjectPtr<AActor>(const_cast<AActor*>(Target)));
}
uint64 ULSArenaBridge::VisibleSlash(const ACharacter* Player) const
{
    if(!State||!Player||Pawn.Get()!=Player||!State->AttackMontage.IsValid())return 0;
    auto* Mesh=State->SwingMesh.Get();
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    auto* M=State->AttackMontage.Get();
    return Anim&&Anim->Montage_IsPlaying(M)&&
        State->PreviousNormalized<State->ActiveClose?State->SlashId:0;
}

void ULSArenaBridge::StopSlash()
{
    if(!State)return;
    if(State->AttackMontage.IsValid())
        if(auto* Mesh=State->SwingMesh.Get())
            if(auto* Anim=Mesh->GetAnimInstance())Anim->Montage_Stop(.08f,State->AttackMontage.Get());
    if(State->bRotationOverride&&Pawn.IsValid()){if(auto* Move=Pawn->GetCharacterMovement())Move->bOrientRotationToMovement=State->bOldOrient;Pawn->bUseControllerRotationYaw=State->bOldUseYaw;}
    State->bRotationOverride=false;
    if(auto* Mesh=State->SwingMesh.Get())
    {
        Mesh->VisibilityBasedAnimTickOption=State->OldAnimTickOption;
        Mesh->bEnableUpdateRateOptimizations=State->bOldUpdateRateOptimization;
    }
    State->SwingMesh.Reset();
    State->BladeDiag.Summary(State->bSkillSwing,State->ActiveOpen,State->ActiveClose,State->SwingDuration,State->SweepRadius);
    if(State->BladeDiag.Mode&&State->BladeDiag.Counts[static_cast<int32>(EBladeDiagReason::Accepted)]==0&&Pawn.IsValid()&&GetWorld())
    {
        // No successful dispatch: show a few nearby expected/name-matching
        // actors and their real query profiles, even if the gameplay mask
        // or disabled collision prevented them from appearing in Hits.
        int32 Reported=0;
        for(TActorIterator<AActor> It(GetWorld());It&&Reported<6;++It)
        {
            AActor* Candidate=*It;
            if(!IsValid(Candidate)||Candidate==Pawn.Get()||FVector::Dist(Candidate->GetActorLocation(),Pawn->GetActorLocation())>350.)continue;
            const FString Class=Candidate->GetClass()->GetName();
            if(!BladeDamageable(Candidate)&&
               !Class.Contains(TEXT("Damageable"))&&!Candidate->GetName().Contains(TEXT("Damageable")))continue;
            ++Reported;
            TArray<UPrimitiveComponent*> Components;Candidate->GetComponents<UPrimitiveComponent>(Components);
            FString Profiles;
            for(int32 I=0;I<Components.Num()&&I<4;++I)
            {
                const auto* C=Components[I];if(!IsValid(C))continue;
                Profiles+=FString::Printf(TEXT(" {%s object=%d enabled=%d profile=%s bounds=%s extent=%s}"),*C->GetName(),
                    static_cast<int32>(C->GetCollisionObjectType()),static_cast<int32>(C->GetCollisionEnabled()),
                    *C->GetCollisionProfileName().ToString(),*C->Bounds.Origin.ToCompactString(),*C->Bounds.BoxExtent.ToCompactString());
            }
            UE_LOG(LogTemp,Log,TEXT("LSBladeDiag: nearby target=%s class=%s distance=%.1f hp=%s primitives=%d%s"),
                *Candidate->GetName(),*Class,FVector::Dist(Candidate->GetActorLocation(),Pawn->GetActorLocation()),
                *BladeHPText(BladeHP(Candidate)),Components.Num(),*Profiles);
        }
    }
    State->BladeDiag.Mode=0;
    if(State->ArcMax>=State->ArcMin)UE_LOG(LogTemp,Log,TEXT("LSArena: measured blade yaw span %.1f..%.1f deg"),State->ArcMin,State->ArcMax);
    if(State->ArcSamples>0)UE_LOG(LogTemp,Log,TEXT("LSArena: active blade path (clipped/interpolated) samples=%d base width %.1f cm tip width %.1f cm tip forward %.1f..%.1f cm"),State->ArcSamples,State->BaseMaxY-State->BaseMinY,State->TipMaxY-State->TipMinY,State->TipMinX,State->TipMaxX);
    State->ArcSamples=0;State->ArcMin=180.f;State->ArcMax=-180.f;
    State->AttackMontage.Reset();State->SwingDuration=0.;
    State->HitActors.Reset();State->SkillLedger.Reset();State->bPreviousBladeValid=false;
}
namespace {
void ApplyEnemyKnockback(AActor* Target,AActor* Causer,const FVector& Impulse)
{
    using namespace larpsouls::combat::knockback;
    auto* Enemy=Cast<ACharacter>(Target);
    if(!IsValid(Enemy)||!IsValid(Causer)||!Living(Enemy))return;
    auto* Move=Enemy->GetCharacterMovement();
    if(!Move||!Move->IsMovingOnGround())return;
    const double CM=distance(ULSOptionsLibrary::LoadOptions().EnemyKnockbackCM);
    if(CM<=0.)return;
    FVector Direction=Impulse.GetSafeNormal2D();
    if(Direction.IsNearlyZero())Direction=(Enemy->GetActorLocation()-Causer->GetActorLocation()).GetSafeNormal2D();
    if(Direction.ContainsNaN()||Direction.IsNearlyZero())return;
    const FName Name(TEXT("LSEnemyKnockback"));
    // Do not replace unrelated movement sources, and never stack our own push.
    if(Move->GetRootMotionSource(Name).IsValid())Move->RemoveRootMotionSource(Name);
    else if(Move->HasRootMotionSources())return;
    auto Source=MakeShared<FRootMotionSource_ConstantForce>();
    Source->InstanceName=Name;Source->Priority=490;
    Source->AccumulateMode=ERootMotionAccumulateMode::Override;
    Source->Duration=float(duration);
    Source->Force=Direction*(CM/duration);
    Source->FinishVelocityParams.Mode=ERootMotionFinishVelocityMode::ClampVelocity;
    Source->FinishVelocityParams.ClampVelocity=Move->GetMaxSpeed();
    if(Move->ApplyRootMotionSource(Source))
        UE_LOG(LogTemp,Log,TEXT("LSKnockback: %s requested %.0f cm direction %s"),*Enemy->GetName(),CM,*Direction.ToCompactString());
}
bool ApplySwordDamage(AActor* Target,AActor* Causer,float Damage,const FVector& Location,const FVector& Impulse)
{
    if(!IsValid(Target)||!IsValid(Causer)||Target==Causer||!BladeTargetAlive(Target))return false;
    if(!BladeDamageable(Target))return false;
    UFunction* F=nullptr;
    for(TFieldIterator<UFunction> It(Target->GetClass());It;++It)
        if(Canonical(It->GetName())==TEXT("applydamage")&&It->NumParms==4){F=*It;break;}
    if(!F)return false;
    FStructOnScope Params(F);void* Data=Params.GetStructMemory();
    int Matched=0;
    for(TFieldIterator<FProperty> It(F);It;++It)
    {
        FProperty* P=*It;if(!P->HasAnyPropertyFlags(CPF_Parm)||P->HasAnyPropertyFlags(CPF_ReturnParm))continue;
        const FString Name=Canonical(P->GetName());
        void* V=P->ContainerPtrToValuePtr<void>(Data);
        if(Name==TEXT("damage")){auto* N=CastField<FNumericProperty>(P);if(!N||!N->IsFloatingPoint())return false;N->SetFloatingPointPropertyValue(V,Damage);++Matched;}
        else if(Name==TEXT("damagecauser")){auto* O=CastField<FObjectPropertyBase>(P);if(!O||!Causer->IsA(O->PropertyClass))return false;O->SetObjectPropertyValue(V,Causer);++Matched;}
        else if(Name==TEXT("damagelocation")||Name==TEXT("damageimpulse"))
        {
            auto* S=CastField<FStructProperty>(P);if(!S||S->Struct!=TBaseStructure<FVector>::Get())return false;
            const FVector& Value=Name==TEXT("damagelocation")?Location:Impulse;S->CopyCompleteValue(V,&Value);++Matched;
        }
    }
    if(Matched!=4)return false;
    const bool bEnemy=HasClass(Target,TEXT("BP_CombatEnemy_C"));
    const auto Before=bEnemy?BladeHP(Target):TOptional<double>{};
    Target->ProcessEvent(F,Data);
    if(bEnemy&&Before.IsSet()&&IsValid(Target)&&Living(Target))
    {
        const auto After=BladeHP(Target);
        if(After.IsSet()&&After.GetValue()<Before.GetValue())ApplyEnemyKnockback(Target,Causer,Impulse);
    }
    ULSHealthRegeneration::NoteCombat(Causer);return true;
}
}
void ULSArenaBridge::TechniqueBoundary(ELSCombatEvent Kind,int64 ActionID)
{
    (void)ActionID;
    // A closed-but-normally-finished active window may still have an
    // unobserved tail in the next rendered pose. Cancellation is different:
    // never process a historical segment from an interrupted skill.
    if(Kind==ELSCombatEvent::Cancelled&&State&&State->bSkillSwing&&State->AttackMontage.IsValid())
    {State->BladeDiag.StopReason=TEXT("technique_cancelled");State->SlashFlights.Clear();StopSlash();}
}
void ULSArenaBridge::SampleSlashAfterActors(UWorld* World,ELevelTick TickType,float DeltaTime)
{
    (void)TickType;
    if(!World||World!=GetWorld()||!State||World->GetNetMode()!=NM_Standalone)return;
    auto* VP=World->GetGameViewport();
    if(!AliveAndControlled()||(VP&&VP->Viewport&&!VP->Viewport->HasFocus()))
    {
        State->SlashFlights.Clear();State->BladeDiag.StopReason=TEXT("focus_control_or_alive");StopSlash();
        return;
    }
    // Explicit post-actor sampling avoids an independent subsystem tick being
    // ahead of character movement or the evaluated skeletal socket.
    UpdateSlash(DeltaTime);
    UpdateTrail(DeltaTime);
    if(State)State->SlashFlights.Tick(World,DeltaTime,BladeDamageable,BladeTargetAlive,ApplySwordDamage);
}
void ULSArenaBridge::UpdateSlash(float DeltaTime)
{
    if(!State)return;
    if(!State->AttackMontage.IsValid()||!IsValid(Sword)||!Pawn.IsValid())
    {if(State->bRotationOverride||State->SwingMesh.IsValid()){State->BladeDiag.StopReason=TEXT("invalid_montage_sword_or_pawn");StopSlash();}return;}
    auto& Diag=State->BladeDiag;
    Diag.Frame(DeltaTime);
    auto* Mesh=State->SwingMesh.Get();
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    auto* Montage=State->AttackMontage.Get();
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    if(!Anim||!Anim->Montage_IsPlaying(Montage)||!AliveAndControlled()||
       (State->bSwordV5&&Anim->GetCurrentActiveMontage()&&Anim->GetCurrentActiveMontage()!=Montage)||
       Mesh!=Pawn->GetMesh()||!Mesh->DoesSocketExist(S->HandSocket)||Montage->GetPlayLength()<=0.f)
    {Diag.StopReason=TEXT("montage_ended_interrupted_or_socket_invalid");StopSlash();return;}

    const double Position=Anim->Montage_GetPosition(Montage);
    if(!FMath::IsFinite(Position)){if(Diag.Mode)++Diag.InvalidPose;State->bPreviousBladeValid=false;return;}
    const double Normalized=FMath::Clamp(Position/Montage->GetPlayLength(),0.,1.);
    const auto* PaceGraph=Cast<ULSSwordAnimInstance>(Anim);
    if(PaceGraph&&PaceGraph->IsAuthored()&&!State->bSkillSwing&&State->SwingDuration>0.)
        Anim->Montage_SetPlayRate(Montage,float(Montage->GetPlayLength()/State->SwingDuration*LSPhaseClock(true,State->ActiveOpen,State->ActiveClose).rate_for_elapsed(Normalized,GetWorld()->GetTimeSeconds()-State->LastNormalAttackAt,DeltaTime,State->SwingDuration)));
    // Read the evaluated socket directly, not an attached component that may
    // still have last frame's parent transform. Keep actual world movement.
    const FTransform Current=Sword->GetRelativeTransform()*Mesh->GetSocketTransform(S->HandSocket,RTS_World);
    const FTransform CurrentPawn=Pawn->GetActorTransform();
    if(Current.ContainsNaN()||CurrentPawn.ContainsNaN()||!FMath::IsFinite(Normalized))
    {if(Diag.Mode)++Diag.InvalidPose;State->bPreviousBladeValid=false;return;}
    if(Diag.Mode){++Diag.Poses;Diag.LastPos=Normalized;}
    const auto* TraceGraph=Cast<ULSSwordAnimInstance>(Anim);
    const UObject* TraceClip=TraceGraph&&TraceGraph->SteelClip()?static_cast<const UObject*>(TraceGraph->SteelClip()):Montage;
    LSTracePose(Pawn.Get(),TEXT("player_swing"),TraceClip,State->SlashId,Normalized,Current,
        Current.TransformPosition(State->BladeBaseLocal),Current.TransformPosition(State->BladeTipLocal),State->LastAnimationTrace);

    const bool HadPrevious=State->bPreviousBladeValid;
    const FTransform Prev=State->PreviousBlade,PrevPawn=State->PreviousPawn;
    const double PreviousNormalized=State->PreviousNormalized;
    State->PreviousBlade=Current;State->PreviousPawn=CurrentPawn;
    State->PreviousNormalized=Normalized;State->bPreviousBladeValid=true;
    if(!HadPrevious){if(Diag.Mode)++Diag.MissingPrevious;return;}
    if(Normalized<PreviousNormalized){Diag.StopReason=TEXT("montage_rewind");StopSlash();return;}

    const auto Interval=blade::clip(PreviousNormalized,Normalized,State->ActiveOpen,State->ActiveClose);
    // Steel can meet during the committed wind-up; body damage still uses Interval.
    const auto SteelInterval=blade::clip(PreviousNormalized,Normalized,LSClashOpen(State->ActiveOpen,State->SwingDuration),State->ActiveClose);
    FLSBladeArc Arc(Prev,Current);
    if(SteelInterval&&S->HandSocket==TEXT("hand_r"))
        if(auto* Graph=Cast<ULSSwordAnimInstance>(Anim))
            Arc.Refine(Graph->SteelClip(),Sword->GetRelativeTransform(),PreviousNormalized,Normalized);
    FLSSteelImpact Steel,FollowSteel;
    auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>();
    const double PoseElapsed=(Normalized-PreviousNormalized)*State->SwingDuration;
    const double ActorTravel=FVector::Dist(PrevPawn.GetLocation(),CurrentPawn.GetLocation());
    const bool ValidSteelMotion=blade::continuous(DeltaTime,ActorTravel,Arc.MaxAngle())&&PoseElapsed<=.125;
    if(Armed)Armed->FindSteel(Pawn.Get(),State->SlashId,Arc,
        ValidSteelMotion&&SteelInterval?SteelInterval->begin:0.,ValidSteelMotion&&SteelInterval?SteelInterval->end:0.,Steel,
        Interval?Interval->begin:0.,Interval?Interval->end:0.,Normalized,State->SwingDuration,State->ActiveOpen,State->ActiveClose,ValidSteelMotion,CurrentPawn.GetLocation()-PrevPawn.GetLocation(),&FollowSteel);
    double GuardAt=Steel.Time;
    double GuardPosition=GuardAt<=1.?FMath::Lerp(PreviousNormalized,Normalized,GuardAt):2.;
    // A single cosmetic pulse per montage: never multiply shake by samples or targets.
    auto ImpactFeedback=[&](const TCHAR* Kind,int32 AudioGroup,const FVector& Contact)
    {
        if(State->bImpactFeedbackSent)return;
        State->bImpactFeedbackSent=true;
        PlayCombatSFX(AudioGroup,3,State->ImpactSFXVolume,&Contact);
        if(State->ImpactShakeIntensity>0.f)if(auto* Modifier=ImpactModifier(Controller.Get(),true))
        {
            Modifier->Trigger(State->ImpactShakeIntensity,State->ImpactShakeSeconds,State->bSkillSwing);
            UE_LOG(LogTemp,Log,TEXT("LSArena: impact shake %s intensity=%.2f duration=%.0fms"),Kind,State->ImpactShakeIntensity,State->ImpactShakeSeconds*1000.f);
        }
    };
    bool DeflectionHandled=false;
    auto CommitContact=[&](double Through)
    {
        if(!ValidSteelMotion||!Armed)return false;
        // At most one soft contact followed by one direct crossing. Never
        // consume the latter ahead of intervening body samples.
        for(;;)
        {
            if(DeflectionHandled)
            {
                if(FollowSteel.Time>Through||FollowSteel.Time>1.)return false;
                Steel=FollowSteel;FollowSteel=FLSSteelImpact{};
                GuardAt=Steel.Time;GuardPosition=FMath::Lerp(PreviousNormalized,Normalized,GuardAt);
            }
            if(GuardAt>1.||!Armed->CommitPlayerSteel(Pawn.Get(),Steel,GuardPosition,State->SlashId))return false;
            if(!Armed->SoftSteelDeflection()||Steel.bRebound||Steel.bInitiative)break;
            DeflectionHandled=true;
            SteelFeedback(Steel.Attacking,Steel.Point);
            DefenseHint(FString::Printf(TEXT("STEEL CLASH | %s | reduced damage%s"),Steel.Attacking?TEXT("mutual"):TEXT("enemy guard"),Steel.BacktrackMs>0.?*FString::Printf(TEXT(" | rewind %.0f ms"),Steel.BacktrackMs):TEXT("")),FColor::Yellow);
        }
        const double ContactNow=GetWorld()->GetTimeSeconds();
        if(Steel.bInitiative)State->ClashUntil=ContactNow+Steel.RecoveryA;
        State->SteelUntil=ContactNow+(Steel.bInitiative?FMath::Min(Steel.RecoveryA,Steel.Hold+.16):Steel.Hold+.16);
        Diag.StopReason=Steel.Attacking?TEXT("attack_steel"):TEXT("guard_steel");
        if(!DeflectionHandled)SteelFeedback(Steel.Attacking,Steel.Point);
        UE_LOG(LogTemp,Log,TEXT("LSArena: enemy steel intercepted slash at %.3f (%s)%s"),GuardPosition,Steel.Label,
            GuardPosition<State->ActiveOpen?TEXT(" [windup]"):TEXT(""));
        LSTraceEvent(GetWorld(),TEXT("player_steel_intercept"),Pawn.Get(),nullptr,State->SlashId,GuardPosition,Steel.Hold);
        StopSlash();
        return true;
    };
    // Before the body-damage window, only real steel contact may stop a swing.
    if(GuardAt<=1.&&(!Interval||GuardAt<=Interval->begin)&&CommitContact(Interval?Interval->begin:1.))return;
    if(!Interval)
    {
        if(Diag.Mode)
        {
            const bool Repeated=Normalized==PreviousNormalized;
            if(Repeated)++Diag.RepeatedFrames;else ++Diag.ClosedFrames;
            Diag.Draw(GetWorld(),Current.TransformPosition(State->BladeBaseLocal),Current.TransformPosition(State->BladeTipLocal),
                State->SweepRadius,Repeated?FColor(160,0,255):FColor(90,90,90));
        }
        return;
    }
    const double PoseAngle=Prev.GetRotation().AngularDistance(Current.GetRotation());
    if(Diag.Mode)
    {
        ++Diag.ActiveFrames;
        Diag.FirstActive=FMath::Min(Diag.FirstActive,FMath::Lerp(PreviousNormalized,Normalized,Interval->begin));
        Diag.LastActive=FMath::Max(Diag.LastActive,FMath::Lerp(PreviousNormalized,Normalized,Interval->end));
        Diag.ClipSeconds+=(Interval->end-Interval->begin)*PoseElapsed;
        Diag.MaxPoseAngle=FMath::Max(Diag.MaxPoseAngle,FMath::RadiansToDegrees(PoseAngle));
        Diag.MaxActorTravel=FMath::Max(Diag.MaxActorTravel,ActorTravel);
    }
    if(!blade::continuous(DeltaTime,ActorTravel,Arc.MaxAngle())||PoseElapsed>.125)
    {
        if(Diag.Mode)
        {
            ++Diag.Discontinuities;Diag.Draw(GetWorld(),Current.TransformPosition(State->BladeBaseLocal),Current.TransformPosition(State->BladeTipLocal),State->SweepRadius,FColor(160,0,255));
        }
        State->TrailSamples.Reset();
        UE_LOG(LogTemp,Verbose,TEXT("LSArena: skipped discontinuous blade sample"));
        return;
    }

    auto Blend=[](const FTransform& A,const FTransform& B,double Alpha)
    {
        return FTransform(FQuat::Slerp(A.GetRotation(),B.GetRotation(),Alpha),
            FMath::Lerp(A.GetLocation(),B.GetLocation(),Alpha),
            FMath::Lerp(A.GetScale3D(),B.GetScale3D(),Alpha));
    };
    const FTransform A=Arc.At(Interval->begin),B=Arc.At(Interval->end);
    const double Extent=FMath::Max(State->BladeBaseLocal.Size(),State->BladeTipLocal.Size());
    double Travel=0.;
    const int32 Steps=Arc.Steps(Interval->begin,Interval->end,Extent,State->SweepRadius,Travel);
    if(Diag.Mode)Diag.MaxTravel=FMath::Max(Diag.MaxTravel,Travel);
    if(!Steps){if(Diag.Mode){++Diag.BudgetSkips;Diag.Draw(GetWorld(),B.TransformPosition(State->BladeBaseLocal),B.TransformPosition(State->BladeTipLocal),State->SweepRadius,FColor(160,0,255));}State->TrailSamples.Reset();return;}
    if(Diag.Mode){++Diag.QueriedFrames;Diag.QueriedSeconds+=(Interval->end-Interval->begin)*PoseElapsed;}
    // The energy wave is released at the actual midpoint of the accepted
    // active slash, using its clipped evaluated blade motion rather than a
    // camera-fixed visual. Close and ranged contacts share the cast ledger.
    const double EmitAt=(State->ActiveOpen+State->ActiveClose)*.5;
    if((GuardAt>1.||EmitAt<GuardPosition)&&State->bSkillSwing&&!State->bProjectileLaunched&&State->SkillLedger&&PreviousNormalized<=EmitAt&&Normalized>=EmitAt)
    {
        State->bProjectileLaunched=true;
        FVector AimOrigin,Aim;FRotator AimRotation;
        int32 ViewW=0,ViewH=0;Controller->GetViewportSize(ViewW,ViewH);
        if(ViewW<=0||ViewH<=0||!Controller->DeprojectScreenPositionToWorld(ViewW*.5f,ViewH*.5f,AimOrigin,Aim))
        {
            Controller->GetPlayerViewPoint(AimOrigin,AimRotation);Aim=AimRotation.Vector();
        }
        if(State->SlashFlights.Launch(GetWorld(),Pawn.Get(),A.TransformPosition(State->BladeBaseLocal),
            A.TransformPosition(State->BladeTipLocal),B.TransformPosition(State->BladeBaseLocal),
            B.TransformPosition(State->BladeTipLocal),AimOrigin,Aim,
            S->TrailMaterial.LoadSynchronous(),S->SkillDamage,State->SkillLedger,BladeDamageable))
            Hint(TEXT("Charged slash released"),FColor::Cyan);
    }
    if(!State->bSwingSoundPlayed)
    {
        State->bSwingSoundPlayed=true;
        PlayCombatSFX(0,3,State->SwingSFXVolume);
    }

    FCollisionQueryParams Q(SCENE_QUERY_STAT(LSSwordSweep),false,Pawn.Get());
    Q.AddIgnoredComponent(Sword.Get());Q.bFindInitialOverlaps=true;
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    const auto Sphere=FCollisionShape::MakeSphere(State->SweepRadius);
    TArray<FHitResult> Hits;

    FCollisionQueryParams Sight(SCENE_QUERY_STAT(LSSwordSight),false,Pawn.Get());
    Sight.AddIgnoredComponent(Sword.Get());
    // Damageable combat actors may all be cut by the same swing, and must
    // not hide a real wall behind their first blocking visibility response.
    // The stock arena is small; gather them once per active frame, not per
    // subdivision or candidate. Other scene geometry remains in the trace.
    for(TActorIterator<AActor> It(GetWorld());It;++It)
        if(BladeDamageable(*It))Sight.AddIgnoredActor(*It);
    auto Obstructed=[&](const FVector& From,const FVector& To,FString& Detail)
    {
        FHitResult Block;
        // Same channels, ordering, geometry and short circuit as before.
        bool Hit=GetWorld()->LineTraceSingleByChannel(Block,From,To,ECC_Visibility,Sight);
        bool Visibility=Hit;
        if(!Hit)Hit=GetWorld()->LineTraceSingleByChannel(Block,From,To,ECC_Pawn,Sight);
        if(Hit&&Diag.Mode)Detail=FString::Printf(TEXT("blocker=%s channel=%s component=%s"),
            Block.GetActor()?*Block.GetActor()->GetName():TEXT("none"),Visibility?TEXT("Visibility"):TEXT("Pawn"),*HitComponentDescription(Block));
        return Hit;
    };

    auto* Original=State.Get();
    for(int32 Step=0;Step<=Steps;++Step)
    {
        const double Alpha=FMath::Lerp(Interval->begin,Interval->end,static_cast<double>(Step)/Steps);
        if(Alpha>=GuardAt&&CommitContact(Alpha))return;
        const FTransform Pose=Arc.At(Alpha);
        const FTransform Body=Blend(PrevPawn,CurrentPawn,Alpha);
        const FVector Base=Pose.TransformPosition(State->BladeBaseLocal),Tip=Pose.TransformPosition(State->BladeTipLocal);
        const FVector LocalBase=Body.InverseTransformPosition(Base),LocalTip=Body.InverseTransformPosition(Tip);
        if(State->ArcSamples++==0)
        {State->BaseMinY=State->BaseMaxY=LocalBase.Y;State->TipMinY=State->TipMaxY=LocalTip.Y;State->TipMinX=State->TipMaxX=LocalTip.X;}
        else
        {
            State->BaseMinY=FMath::Min(State->BaseMinY,static_cast<float>(LocalBase.Y));State->BaseMaxY=FMath::Max(State->BaseMaxY,static_cast<float>(LocalBase.Y));
            State->TipMinY=FMath::Min(State->TipMinY,static_cast<float>(LocalTip.Y));State->TipMaxY=FMath::Max(State->TipMaxY,static_cast<float>(LocalTip.Y));
            State->TipMinX=FMath::Min(State->TipMinX,static_cast<float>(LocalTip.X));State->TipMaxX=FMath::Max(State->TipMaxX,static_cast<float>(LocalTip.X));
        }
        const float Yaw=FMath::FindDeltaAngleDegrees(Body.Rotator().Yaw,(Tip-Base).Rotation().Yaw);
        State->ArcMin=FMath::Min(State->ArcMin,Yaw);State->ArcMax=FMath::Max(State->ArcMax,Yaw);
        // Same trail material/lifetime; just include the clipped entry/exit.
        if((Step==0&&State->TrailSamples.IsEmpty())||Step==Steps)
        {
            State->TrailSamples.Add({Base,Tip,0.f,State->bSkillSwing});
            if(State->TrailSamples.Num()>24)State->TrailSamples.RemoveAt(0);
        }

        // A capsule-sized volume along the entire blade at each bounded time
        // slice, unlike straight per-point chords that cut inside a turn.
        Hits.Reset();GetWorld()->SweepMultiByObjectType(Hits,Base,Tip,FQuat::Identity,Objects,Sphere,Q);
        const double SamplePos=FMath::Lerp(PreviousNormalized,Normalized,Alpha);
        bool HadBlocked=false,HadAccepted=false;
        if(Diag.Mode)
        {
            ++Diag.Samples;Diag.Candidates+=Hits.Num();if(Hits.IsEmpty())++Diag.EmptySamples;
            // Diagnostic-only broad probe: the same sample/radius against
            // all queryable object types on a bounded subset of empty
            // gameplay samples. NEVER use these results for damage.
            if(Diag.Mode==3&&Hits.IsEmpty()&&Diag.ProbeSamples<32)
            {
                ++Diag.ProbeSamples;
                TArray<FHitResult> Probe;
                const FCollisionObjectQueryParams All(FCollisionObjectQueryParams::AllObjects);
                GetWorld()->SweepMultiByObjectType(Probe,Base,Tip,FQuat::Identity,All,Sphere,Q);
                for(const auto& H:Probe)
                {
                    if(const auto* C=H.GetComponent())
                    {
                        const auto Type=C->GetCollisionObjectType();
                        const bool Included=Type==ECC_Pawn||Type==ECC_WorldDynamic||Type==ECC_PhysicsBody;
                        Diag.Note(Included?EBladeDiagReason::ProbeOther:EBladeDiagReason::ProbeExcluded,H,SamplePos,
                            H.bStartPenetrating?H.Location:H.ImpactPoint,TEXT("diagnostic-only; not damaged"));
                    }
                }
            }
        }
        for(const FHitResult& Hit:Hits)
        {
            AActor* T=Hit.GetActor();
            const FVector Point=Hit.bStartPenetrating?Hit.Location:Hit.ImpactPoint;
            if(Diag.Mode){if(Hit.bStartPenetrating)++Diag.InitialOverlaps;if(IsValid(T))Diag.CandidateActorIds.Add(T->GetUniqueID());}
            if(!IsValid(T)){Diag.Note(EBladeDiagReason::Invalid,Hit,SamplePos,Point);continue;}
            if(T==Pawn.Get()){Diag.Note(EBladeDiagReason::Self,Hit,SamplePos,Point);continue;}
            if(State->HitActors.Contains(T)||(State->SkillLedger&&State->SkillLedger->HitActors.Contains(T))){Diag.Note(EBladeDiagReason::Dedup,Hit,SamplePos,Point);continue;}
            if(!BladeDamageable(T))
            {
                const auto* C=Hit.GetComponent();
                if(State->bImpactShakeOnSurfaces&&IsValid(C)&&
                   (C->GetCollisionObjectType()==ECC_WorldDynamic||C->GetCollisionObjectType()==ECC_PhysicsBody)&&
                   C->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block)
                    ImpactFeedback(TEXT("solid prop"),3,Point); // cosmetic; still rejected for damage
                Diag.Note(EBladeDiagReason::UnknownClass,Hit,SamplePos,Point);continue;
            }
            if(!BladeTargetAlive(T))
            {
                if(Diag.Mode)Diag.Note(BladeHP(T).IsSet()?EBladeDiagReason::Dead:EBladeDiagReason::MissingHP,Hit,SamplePos,Point);
                continue;
            }
            // Historical body and grip, not the end-of-frame grip. The extra
            // body-to-grip test rejects arms penetrating wall geometry.
            FString BlockDetail;
            if(Obstructed(Body.GetLocation(),Pose.GetLocation(),BlockDetail))
            {HadBlocked=true;Diag.Note(EBladeDiagReason::BodyBlocked,Hit,SamplePos,Point,BlockDetail);continue;}
            if(Obstructed(Pose.GetLocation(),Point,BlockDetail))
            {HadBlocked=true;Diag.Note(EBladeDiagReason::GripBlocked,Hit,SamplePos,Point,BlockDetail);continue;}

            // SkillAccepted can only arrive after the shared clock pays its
            // cost. This adapter uses that one accepted montage and its
            // clipped authored window, even when a frame ends in recovery.
            // Its per-montage hit set is authoritative for both attack types;
            // a discrete phase-gated RegisterValidatedHit would drop the
            // closing part of a valid frame again.
            const bool bGrade=HasClass(T,TEXT("BP_CombatEnemy_C"));
            const auto Cut=bGrade?LSRateCut(T,Base,Tip,State->SweepRadius):larpsouls::combat::gameplay_cut::Result{};
            const float Scale=LSCutMultiplier(Cut);
            const float Damage=(State->bSkillSwing?S->SkillDamage:S->NormalDamage)*Scale*(Armed?Armed->OutgoingDeflectionScale(Pawn.Get(),T,State->SlashId):1.f);
            const FVector Away=T->GetActorLocation()-Body.GetLocation();
            FVector Impulse=Away.GetSafeNormal()*150.f;
            if(HasClass(T,TEXT("BP_CombatEnemy_C")))
            {
                // Estimate the local contact station's true movement in the
                // sampled active interval, not a fixed screen-side direction.
                const FVector Axis=Tip-Base;
                const double Along=Axis.SizeSquared()>1e-6?FMath::Clamp(FVector::DotProduct(Point-Base,Axis)/Axis.SizeSquared(),0.,1.):.5;
                const FVector Local=FMath::Lerp(State->BladeBaseLocal,State->BladeTipLocal,Along);
                const double H=FMath::Max(.001,(Interval->end-Interval->begin)/FMath::Max(1,Steps));
                const FVector Tangent=Arc.At(FMath::Min(Interval->end,Alpha+H)).TransformPosition(Local)-
                    Arc.At(FMath::Max(Interval->begin,Alpha-H)).TransformPosition(Local);
                const auto Direction=larpsouls::combat::knockback::melee({Away.X,Away.Y},{Tangent.X,Tangent.Y});
                Impulse=FVector(Direction.x,Direction.y,0.)*150.;
            }
            const TOptional<double> Before=Diag.Mode?BladeHP(T):TOptional<double>{};
            if(ApplySwordDamage(T,Pawn.Get(),Damage,Point,Impulse))
            {
                if(State.Get()!=Original||!State->AttackMontage.IsValid())return;
                State->HitActors.Add(T);if(State->SkillLedger)State->SkillLedger->HitActors.Add(T);HadAccepted=true;
                ImpactFeedback(TEXT("damageable"),HasClass(T,TEXT("BP_Combat_Dummy_C"))?3:HasClass(T,TEXT("BP_Combat_DamageableBox_C"))?6:9,Point);
                if(Diag.Mode)Diag.Note(EBladeDiagReason::Accepted,Hit,SamplePos,Point,FString::Printf(TEXT("dispatchedDamage=%.2f hpBefore=%s hpAfter=%s"),
                    Damage,*BladeHPText(Before),*BladeHPText(BladeHP(T))));
                if(bGrade)ShowCutFeedback(false,LSCutLabel(Cut.grade),Scale,Damage,float(Cut.coverage));
                LSTraceEvent(GetWorld(),TEXT("player_body_damage"),Pawn.Get(),T,State->SlashId,SamplePos,Damage);
                UE_LOG(LogTemp,Log,TEXT("LSArena: blade swept hit %s damage %.1f"),*T->GetName(),Damage);
            }
            else if(State.Get()==Original&&State->AttackMontage.IsValid())Diag.Note(EBladeDiagReason::DispatchRejected,Hit,SamplePos,Point);
            if(State.Get()!=Original||!State->AttackMontage.IsValid())return;
        }
        // Optional scenery contact probe: same blade and active interval, bounded
        // to 24 static sweeps, no object mask or hit dispatch changes.
        // A rejected damageable or unrelated sight blocker alone never shakes.
        if(!State->bImpactFeedbackSent&&State->bImpactShakeOnSurfaces&&(State->ImpactShakeIntensity>0.f||State->ImpactSFXVolume>0.f)&&
           State->SurfaceProbeCount<24&&(Step%FMath::Max(1,Steps/4)==0||Step==Steps))
        {
            ++State->SurfaceProbeCount;
            FHitResult Solid;
            FCollisionObjectQueryParams StaticObjects;StaticObjects.AddObjectTypesToQuery(ECC_WorldStatic);
            if(GetWorld()->SweepSingleByObjectType(Solid,Base,Tip,FQuat::Identity,StaticObjects,Sphere,Q))
            {
                const auto* Component=Solid.GetComponent();
                if(IsValid(Component)&&Component->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block)
                    ImpactFeedback(TEXT("scenery"),3,Solid.ImpactPoint);
            }
        }
        // Closed = gray; queried open = cyan (empty), yellow (rejected
        // candidates), red (wall veto), green (damage dispatch).
        Diag.Draw(GetWorld(),Base,Tip,State->SweepRadius,HadAccepted?FColor::Green:HadBlocked?FColor::Red:Hits.IsEmpty()?FColor::Cyan:FColor::Yellow);
    }
}


void ULSArenaBridge::StopGuard()
{
    if(!State)return;
    if(State->GuardMontage.IsValid()&&Pawn.IsValid())
        if(auto* A=Pawn->GetMesh()->GetAnimInstance())A->Montage_Stop(.10f,State->GuardMontage.Get());
    State->GuardMontage.Reset();
    if(Technique)Technique->SetMobilityExemptMontage(nullptr);
}
void ULSArenaBridge::UpdateGuard()
{
    if(!State||State->bSwordV5||!AliveAndControlled()||State->AttackMontage.IsValid()||!Pawn.IsValid()||!Sword)return;
    auto* A=Pawn->GetMesh()->GetAnimInstance();if(!A)return;
    auto* Current=Pawn->GetCurrentMontage();
    if(Current&&Current!=State->GuardMontage.Get())return;
    if(State->GuardMontage.IsValid()&&A->Montage_IsPlaying(State->GuardMontage.Get())&&State->bGuardCharging==State->bCharging)return;
    StopGuard();
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    UAnimSequence* Seq=State->bCharging?S->ChargeGuardAnimation.LoadSynchronous():S->GuardAnimation.LoadSynchronous();
    if(!Seq||!Seq->IsValidAdditive())return;
    auto* M=A->PlaySlotAnimationAsDynamicMontage(Seq,S->AnimationSlot,.14f,.12f,1.f,60,0.f,0.f);
    if(M){State->GuardMontage=M;State->bGuardCharging=State->bCharging;if(Technique)Technique->SetMobilityExemptMontage(M);}
}
void ULSArenaBridge::UpdateTrail(float DeltaTime)
{
    if(!State||!IsValid(Trail))return;
    const float Life=FMath::Clamp(GetDefault<ULSWeaponVisualSettings>()->TrailLifetime,.05f,.5f);
    for(auto& Sample:State->TrailSamples)Sample.Age+=FMath::Max(0.f,DeltaTime);
    State->TrailSamples.RemoveAll([&](const FTrailSample& X){return X.Age>=Life;});
    if(State->TrailSamples.Num()<2){Trail->ClearAllMeshSections();return;}
    TArray<FVector> V;TArray<int32> I;TArray<FVector> N;TArray<FVector2D> UV;TArray<FLinearColor> Colors;TArray<FProcMeshTangent> Tangents;
    for(int32 n=0;n<State->TrailSamples.Num();++n)
    {
        const auto& P=State->TrailSamples[n];V.Add(P.Base);V.Add(P.Tip);
        const float Alpha=FMath::Clamp(1.f-P.Age/Life,0.f,1.f);
        FLinearColor C=P.bSkill?FLinearColor(.03f,.65f,1.f,Alpha):FLinearColor(.55f,.8f,1.f,Alpha*.7f);
        Colors.Add(FLinearColor(C.R*.20f,C.G*.20f,C.B*.20f,C.A*.3f));Colors.Add(C);
        UV.Add(FVector2D(n*.1f,0));UV.Add(FVector2D(n*.1f,1));
        if(n>0){const int32 a=2*n-2,b=2*n-1,c=2*n,d=2*n+1;I.Append({a,b,c,b,d,c});}
    }
    Trail->CreateMeshSection_LinearColor(0,V,I,N,UV,Colors,Tangents,false);
}


