#include "LarpsoulsTechniqueComponent.h"
#include "GameFramework/Actor.h"
#include "Modules/ModuleManager.h"
#include "larpsouls/technique.hpp"
#include "larpsouls/charge_input.hpp"

IMPLEMENT_MODULE(FDefaultModuleImpl,LarpsoulsCombatLab)

using namespace larpsouls::combat;

struct FLSTechniqueRuntime
{
    FLSTechniqueRuntime(Technique InTechnique,Rules InRules,ChargeRules InCharge)
        : Spec(InTechnique), Clock(InRules), Input(InCharge) {}
    Technique Spec;
    Timeline Clock;
    ChargeInput Input;
    double FractionalMS=0;
};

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
    ChargeRules Charge{Tuning.MinimumChargeMS,Tuning.FullChargeMS,Tuning.ParryTapMaximumMS,Tuning.bReleaseLeftOnly};
    if(!valid(Spec)||!valid(Pool)||!valid(Charge)||Spec.cost>Pool.capacity)return false;
    Runtime=MakeUnique<FLSTechniqueRuntime>(Spec,Pool,Charge);
    SetComponentTickEnabled(true);
    return true;
}
void ULarpsoulsTechniqueComponent::DisableExperiment()
{
    if(!Runtime)return;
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
    if(!Runtime->Clock.advance(Whole)){Interrupt();return;}
    DrainBoundaries();
}
void ULarpsoulsTechniqueComponent::FeedMouseEdge(bool bLeft,bool bPressed)
{
    if(!Runtime)return;
    const auto Now=Runtime->Clock.now();
    const auto Intent=Runtime->Input.edge(bLeft?MouseButton::Left:MouseButton::Right,bPressed,Now);
    if(!Intent)return;
    switch(Intent->kind)
    {
        case MouseIntent::NormalAttack:
            if(Runtime->Clock.phase()==Phase::Ready)OnNormalAttackRequested.Broadcast();
            break;
        case MouseIntent::ParryRequested:
            if(Runtime->Clock.phase()==Phase::Ready)OnParryRequested.Broadcast();
            break;
        case MouseIntent::ChargeStarted:
            if(Runtime->Clock.phase()!=Phase::Ready){Runtime->Input.cancel(Now);OnChargeCancelled.Broadcast();}
            else OnChargeStarted.Broadcast();
            break;
        case MouseIntent::SkillReleased:
            // Cost is paid by Timeline only when the real technique starts.
            if(Runtime->Clock.phase()==Phase::Ready&&
               Runtime->Clock.request(Runtime->Spec)==RequestResult::Started)
            {
                const float Fraction=Intent->charge_permille/1000.f;
                OnSkillAccepted.Broadcast(Fraction); // visual strength only; not a damage formula
                DrainBoundaries();
            }
            else OnChargeCancelled.Broadcast();
            break;
        case MouseIntent::ChargeCancelled: OnChargeCancelled.Broadcast();break;
    }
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
    if(WasCharging)OnChargeCancelled.Broadcast();
    DrainBoundaries();
}
void ULarpsoulsTechniqueComponent::ResetAfterInputFlush()
{
    if(!Runtime)return;
    Interrupt();
    if(Runtime)Runtime->Input.reset_after_flush();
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
    return Runtime&&Runtime->Clock.try_spend_external(stamina_points(CostPoints));
}
void ULarpsoulsTechniqueComponent::SuspendReadyRegeneration(bool bSuspend)
{
    if(Runtime)Runtime->Clock.set_regeneration_suspended(bSuspend);
}
