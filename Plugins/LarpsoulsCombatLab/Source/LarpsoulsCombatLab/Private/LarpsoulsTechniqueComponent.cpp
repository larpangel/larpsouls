#include "LarpsoulsTechniqueComponent.h"
#include "LarpsoulsOptions.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/RootMotionSource.h"
#include "Engine/World.h"
#include "Modules/ModuleManager.h"
#include "larpsouls/technique.hpp"
#include "larpsouls/charge_input.hpp"
#include "larpsouls/evade_session.hpp"

IMPLEMENT_MODULE(FDefaultModuleImpl,LarpsoulsCombatLab)

using namespace larpsouls::combat;
namespace {
ChargeMode ToModelMode(ELSChargeInputMode Mode)
{
    switch(Mode)
    {
        case ELSChargeInputMode::DedicatedKey:return ChargeMode::DedicatedKey;
        case ELSChargeInputMode::LegacyChord:return ChargeMode::LegacyChord;
        default:return ChargeMode::HoldLeft;
    }
}
}

struct FLSTechniqueRuntime
{
    FLSTechniqueRuntime(Technique InTechnique,Rules InRules,ChargeRules InCharge,ChargeMode Mode,EvadeRules InEvade)
        : Spec(InTechnique), Clock(InRules), Input(InCharge,Mode), EvadeSpec(InEvade) {}
    Technique Spec;
    Timeline Clock;
    ChargeInput Input;
    EvadeRules EvadeSpec;
    EvadeSession Evade;
    uint16 MotionId=0;
    bool bExternalRegenSuspended=false;
    double FractionalMS=0;
};

void FLSTechniqueRuntimeDeleter::operator()(FLSTechniqueRuntime* Ptr) const { delete Ptr; }
ULarpsoulsTechniqueComponent::ULarpsoulsTechniqueComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}
ULarpsoulsTechniqueComponent::~ULarpsoulsTechniqueComponent()=default;

bool ULarpsoulsTechniqueComponent::EnableExperiment()
{
    if(Runtime)return false;
    Technique Spec{Tuning.WindupMS,Tuning.ActiveMS,Tuning.RecoveryMS,
        stamina_points(Tuning.CostPoints),Tuning.BufferWindowMS};
    Rules Pool{stamina_points(Tuning.CapacityPoints),Tuning.RegenPointsPerSecond,Tuning.RegenDelayMS};
    ChargeRules Charge{Tuning.MinimumChargeMS,Tuning.FullChargeMS,Tuning.ParryTapMaximumMS,Tuning.bReleaseLeftOnly,Tuning.HoldChargeThresholdMS};
    const ChargeMode Mode=ToModelMode(ULSOptionsLibrary::LoadOptions().ChargeInputMode);
    EvadeRules Evade{Tuning.EvadeDistanceCM,Tuning.EvadeDurationMS,Tuning.EvadeRecoveryMS,
        stamina_points(Tuning.EvadeCostPoints)};
    if(!valid(Spec)||!valid(Pool)||!valid(Mode,Charge)||!valid(Evade)||Spec.cost>Pool.capacity||
       Evade.cost>Pool.capacity||Evade.duration_ms<50||Evade.distance_cm<1)return false;
    Runtime.Reset(new FLSTechniqueRuntime(Spec,Pool,Charge,Mode,Evade));
    SetComponentTickEnabled(true);
    return true;
}
void ULarpsoulsTechniqueComponent::DisableExperiment()
{
    if(!Runtime)return;
    CancelEvadeMotion();
    Runtime.Reset();SetComponentTickEnabled(false);
    OnExperimentDisabled.Broadcast();
}
void ULarpsoulsTechniqueComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    DisableExperiment();Super::EndPlay(Reason);
}
void ULarpsoulsTechniqueComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime,TickType,TickFunction);
    if(!Runtime)return;
    const double ElapsedMS=static_cast<double>(DeltaTime)*1000.0;
    if(!FMath::IsFinite(ElapsedMS)||ElapsedMS<0||ElapsedMS>60000)
    {
        Interrupt();return;
    }
    Runtime->FractionalMS+=ElapsedMS;
    const auto Whole=static_cast<Millis>(Runtime->FractionalMS);
    Runtime->FractionalMS-=static_cast<double>(Whole);
    if(Runtime->MotionId)
    {
        const auto* Character=Cast<ACharacter>(GetOwner());
        auto* Move=Character?Character->GetCharacterMovement():nullptr;
        const auto* PC=Character?Cast<APlayerController>(Character->GetController()):nullptr;
        if(!IsValid(Move)||!IsValid(PC)||!PC->IsLocalController()||PC->IsPaused()||
           PC->IsMoveInputIgnored()||PC->GetViewTarget()!=Character||
           !Character->InputEnabled()||!Move->IsMovingOnGround()||(Character->GetCurrentMontage()&&Character->GetCurrentMontage()!=MobilityExemptMontage.Get()))
        {
            CancelEvadeMotion();Runtime->Evade.interrupt();
        }
        else if(!Move->GetRootMotionSourceByID(Runtime->MotionId).IsValid())
        {
            Runtime->MotionId=0;Runtime->Evade.interrupt();
        }
    }
    if(!Runtime->Evade.advance(Runtime->Clock,Whole,Runtime->bExternalRegenSuspended)){Interrupt();return;}
    if(!Runtime->Evade.active(Runtime->Clock.now()))CancelEvadeMotion();
    DrainBoundaries();
}
void ULarpsoulsTechniqueComponent::FeedMouseEdge(bool bLeft,bool bPressed)
{
    FeedChargeButton(bLeft?ELSChargeButton::Left:ELSChargeButton::Right,bPressed,true);
}
void ULarpsoulsTechniqueComponent::FeedSkillKeyEdge(bool bPressed)
{
    FeedChargeButton(ELSChargeButton::SkillKey,bPressed,true);
}
void ULarpsoulsTechniqueComponent::FeedChargeButton(ELSChargeButton Button,bool bPressed,bool bCanAct)
{
    if(!Runtime)return;
    const auto Now=Runtime->Clock.now();
    const auto B=Button==ELSChargeButton::Left?MouseButton::Left:
        Button==ELSChargeButton::Right?MouseButton::Right:MouseButton::SkillKey;
    const bool Eligible=bCanAct&&!Runtime->Evade.busy(Now)&&Runtime->Clock.phase()==Phase::Ready;
    if(const auto Action=Runtime->Input.edge(B,bPressed,Now,Eligible))HandleChargeIntent(*Action);
}
void ULarpsoulsTechniqueComponent::AdvanceChargeInput(bool bCanAct)
{
    if(!Runtime)return;
    const auto Now=Runtime->Clock.now();
    const bool Eligible=bCanAct&&!Runtime->Evade.busy(Now)&&Runtime->Clock.phase()==Phase::Ready;
    if(Runtime->Input.mode()==ChargeMode::HoldLeft)
    {
        const auto* Character=Cast<ACharacter>(GetOwner());
        const auto* PC=Character?Cast<APlayerController>(Character->GetController()):nullptr;
        if(PC&&PC->IsLocalController())
        {
            const bool Held=PC->IsInputKeyDown(EKeys::LeftMouseButton);
            if(const auto Action=Runtime->Input.poll_left(Held,Now,Eligible))HandleChargeIntent(*Action);
            return;
        }
    }
    if(const auto Action=Runtime->Input.advance(Now,Eligible))HandleChargeIntent(*Action);
}
bool ULarpsoulsTechniqueComponent::SetChargeInputMode(ELSChargeInputMode Mode)
{
    if(!Runtime)return false;
    const auto Model=ToModelMode(Mode);
    const auto Action=Runtime->Input.set_mode(Model,Runtime->Clock.now());
    if(Runtime->Input.mode()!=Model)return false;
    if(Action)HandleChargeIntent(*Action);
    return true;
}
bool ULarpsoulsTechniqueComponent::SetChargeTiming(int32 MinimumMS,int32 FullMS)
{
    if(!Runtime||MinimumMS<160||MinimumMS>600||FullMS<300||FullMS>1600||FullMS<MinimumMS+40||
        Runtime->Clock.phase()!=Phase::Ready)return false;
    if(MinimumMS==Tuning.MinimumChargeMS&&FullMS==Tuning.FullChargeMS)return true;
    const ChargeRules Rules{MinimumMS,FullMS,Tuning.ParryTapMaximumMS,Tuning.bReleaseLeftOnly,Tuning.HoldChargeThresholdMS};
    if(!Runtime->Input.set_rules(Rules,Runtime->Clock.now()))return false;
    Tuning.MinimumChargeMS=MinimumMS;Tuning.FullChargeMS=FullMS;
    UE_LOG(LogTemp,Log,TEXT("LSArena: charge timing minimum=%d full=%d ms"),MinimumMS,FullMS);
    return true;
}
void ULarpsoulsTechniqueComponent::ResetChargeInputAfterFlush()
{
    if(!Runtime)return;
    const auto Action=Runtime->Input.cancel(Runtime->Clock.now());
    Runtime->Input.reset_after_flush();
    if(Action)HandleChargeIntent(*Action);
}
void ULarpsoulsTechniqueComponent::HandleChargeIntent(const Intent& Action)
{
    if(!Runtime)return;
    switch(Action.kind)
    {
        case MouseIntent::NormalAttack:
            if(Runtime->Clock.phase()==Phase::Ready)OnNormalAttackRequested.Broadcast();
            break;
        case MouseIntent::ParryRequested:
            if(Runtime->Clock.phase()==Phase::Ready)OnParryRequested.Broadcast();
            break;
        case MouseIntent::ChargeStarted:
            if(Runtime->Clock.phase()!=Phase::Ready){Runtime->Input.cancel(Runtime->Clock.now());OnChargeCancelled.Broadcast();}
            else OnChargeStarted.Broadcast();
            break;
        case MouseIntent::SkillReleased:
            // The existing timeline remains the only stamina/action authority.
            if(Runtime->Clock.phase()==Phase::Ready&&
               Runtime->Clock.request(Runtime->Spec)==RequestResult::Started)
            {
                const float Fraction=Action.charge_permille/1000.f;
                OnSkillAccepted.Broadcast(Fraction);
                DrainBoundaries();
            }
            else OnChargeCancelled.Broadcast();
            break;
        case MouseIntent::ChargeCancelled:OnChargeCancelled.Broadcast();break;
    }
}
// Reconciled from the directional dodge contribution. Root motion is applied
// once, via character movement's collision-aware path, never an actor teleport.
bool ULarpsoulsTechniqueComponent::FeedEvadeEdge(bool bPressed,FVector2D MovementInput,bool bCanAct)
{
    if(!Runtime)return false;
    auto* Character=Cast<ACharacter>(GetOwner());
    auto* Move=Character?Character->GetCharacterMovement():nullptr;
    auto* PC=Character?Cast<APlayerController>(Character->GetController()):nullptr;
    const bool bGrounded=IsValid(Move)&&Move->IsMovingOnGround();
    const bool bEligible=bCanAct&&bGrounded&&IsValid(PC)&&PC->IsLocalController()&&
        GetWorld()&&GetWorld()->GetNetMode()==NM_Standalone&&!PC->IsPaused()&&
        !PC->IsMoveInputIgnored()&&PC->GetViewTarget()==Character&&Character->InputEnabled()&&
        (!Character->GetCurrentMontage()||Character->GetCurrentMontage()==MobilityExemptMontage.Get())&&!Move->HasRootMotionSources()&&!Runtime->MotionId&&
        !Runtime->Input.charging();
    // Copy the current preference for each new intent; in-flight root motion
    // and the existing recovery timeline remain unchanged.
    auto EvadeSpec=Runtime->EvadeSpec;
    const auto Options=ULSOptionsLibrary::LoadOptions();
    EvadeSpec.distance_cm=Options.DashDistanceCM;
    EvadeSpec.cost=stamina_points(Options.DashStaminaCost);
    const bool Started=Runtime->Evade.edge(bPressed,EvadeSpec,{MovementInput.X,MovementInput.Y},
        bGrounded,bEligible,Runtime->Clock,[&](const EvadeIntent& Intent)
    {
        // Direction is captured once from camera-yaw-relative axes.
        const FRotator Yaw(0,PC->GetControlRotation().Yaw,0);
        const FVector Direction=(Yaw.RotateVector(FVector::RightVector)*Intent.local_direction.x+
            Yaw.RotateVector(FVector::ForwardVector)*Intent.local_direction.y).GetSafeNormal2D();
        if(Direction.ContainsNaN()||Direction.IsNearlyZero())return false;
        auto Source=MakeShared<FRootMotionSource_ConstantForce>();
        Source->InstanceName=TEXT("LarpsoulsUnifiedEvade");
        Source->Priority=500;
        Source->AccumulateMode=ERootMotionAccumulateMode::Override;
        Source->Duration=static_cast<float>(Intent.duration_ms)/1000.f;
        Source->Force=Direction*(Intent.requested_distance_cm/Source->Duration);
        Source->FinishVelocityParams.Mode=ERootMotionFinishVelocityMode::ClampVelocity;
        Source->FinishVelocityParams.ClampVelocity=Move->GetMaxSpeed();
        Runtime->MotionId=Move->ApplyRootMotionSource(Source);
        if(Runtime->MotionId)
            UE_LOG(LogTemp,Log,TEXT("LSMovement: dash requested %.0f cm, %lld ms, stamina %.1f"),Intent.requested_distance_cm,static_cast<long long>(Intent.duration_ms),double(Intent.cost)/1000.);
        return Runtime->MotionId!=0;
    });
    // Disarm pre-existing right-click tap/held input at accepted evade start.
    if(Started)Runtime->Input.pause_for_action(Runtime->Clock.now());
    return Started;
}

bool ULarpsoulsTechniqueComponent::IsEvadeBusy() const
{
    return Runtime&&Runtime->Evade.busy(Runtime->Clock.now());
}
bool ULarpsoulsTechniqueComponent::IsEvadeActive() const
{
    return Runtime&&Runtime->Evade.active(Runtime->Clock.now());
}
void ULarpsoulsTechniqueComponent::CancelEvadeMotion()
{
    if(!Runtime||!Runtime->MotionId)return;
    if(auto* Character=Cast<ACharacter>(GetOwner()))
        if(auto* Move=Character->GetCharacterMovement())Move->RemoveRootMotionSourceByID(Runtime->MotionId);
    Runtime->MotionId=0;
}
void ULarpsoulsTechniqueComponent::DrainBoundaries()
{
    if(!Runtime)return;
    const auto Events=Runtime->Clock.take_events();
    const auto* Original=Runtime.Get();
    for(const auto& E:Events)
    {
        // Blueprint delegate bindings may disable the experiment during dispatch.
        if(!Runtime||Runtime.Get()!=Original)return;
        OnTechniqueBoundary.Broadcast(static_cast<ELSCombatEvent>(E.kind),static_cast<int64>(E.action));
    }
}
void ULarpsoulsTechniqueComponent::Interrupt()
{
    if(!Runtime)return;
    const bool WasCharging=Runtime->Input.cancel(Runtime->Clock.now()).has_value();
    Runtime->Clock.cancel();
    CancelEvadeMotion();Runtime->Evade.interrupt();
    if(WasCharging)OnChargeCancelled.Broadcast();
    DrainBoundaries();
}
void ULarpsoulsTechniqueComponent::ResetAfterInputFlush()
{
    if(!Runtime)return;
    Interrupt();
    if(Runtime){Runtime->Input.reset_after_flush();Runtime->Evade.reset_input_after_flush();}
}
ELSCombatPhase ULarpsoulsTechniqueComponent::GetPhase() const
{
    return Runtime?static_cast<ELSCombatPhase>(Runtime->Clock.phase()):ELSCombatPhase::Ready;
}
float ULarpsoulsTechniqueComponent::GetStaminaPoints() const
{
    return Runtime?Runtime->Clock.stamina()/1000.f:0.f;
}
float ULarpsoulsTechniqueComponent::GetChargeFraction() const
{
    return Runtime?Runtime->Input.charge_permille(Runtime->Clock.now())/1000.f:0.f;
}
bool ULarpsoulsTechniqueComponent::RegisterValidatedHit(AActor* Target)
{
    return Runtime&&IsValid(Target)&&Target!=GetOwner()&&
        Runtime->Clock.accept_hit(static_cast<EntityId>(Target->GetUniqueID()));
}
bool ULarpsoulsTechniqueComponent::TrySpendMobilityStamina(int32 CostPoints)
{
    return Runtime&&!IsEvadeBusy()&&Runtime->Clock.try_spend_external(stamina_points(CostPoints));
}
void ULarpsoulsTechniqueComponent::SuspendReadyRegeneration(bool bSuspend)
{
    if(Runtime)Runtime->bExternalRegenSuspended=bSuspend;
}

void ULarpsoulsTechniqueComponent::SetMobilityExemptMontage(UAnimMontage* Montage){MobilityExemptMontage=Montage;}

