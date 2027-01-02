#include "LSArmedEnemies.h"
#include "LSBladeArc.h"
#include "larpsouls/clash_initiative.hpp"
#include "Engine/Engine.h"
#include "LSNormalSlashSpeed.h"
#include "DrawDebugHelpers.h"
#include "LSHitReaction.h"
#include "LSArenaBridge.h"
#include "LSSwordAnimInstance.h"
#include "LSWeaponVisualSettings.h"
#include "larpsouls/armed_enemy.hpp"
#include "larpsouls/enemy_reflex.hpp"
#include "larpsouls/tapered_steel.hpp"
#include "larpsouls/gameplay_steel.hpp"
#include "larpsouls/blade_bind.hpp"
#include "LSGameplayCut.h"
#include "LSAdaptiveGuard.h"
#include "LSAnimationTrace.h"
#include "HAL/IConsoleManager.h"
#include "larpsouls/arena_boss.hpp"
#include "LarpsoulsOptions.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Engine/SkeletalMesh.h"
#include "BrainComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogLSArmed,Log,All);

struct FLSArmedBot
{
    TWeakObjectPtr<ACharacter> Pawn;
    TWeakObjectPtr<AAIController> AI;
    TWeakObjectPtr<UBrainComponent> Brain;
    TWeakObjectPtr<ULSSwordAnimInstance> Graph;
    TWeakObjectPtr<UStaticMeshComponent> Sword;
    TWeakObjectPtr<UAnimMontage> Swing;
    TWeakObjectPtr<ACharacter> Victim;
    TSubclassOf<UAnimInstance> Original;
    EVisibilityBasedAnimTickOption OldVisibility{};
    bool OldPawnTick=false, OldOrient=false, OldControllerYaw=false, OldDesired=false;
    bool OldBrainTick=false, OldRate=false, OldAITick=false;
    larpsouls::enemy::Duel Duel;
    larpsouls::enemy::Reflex Reflex;
    uint64 GuardSampleId=0;
    double SteelStop=2.; // normalized cutoff for the current post-actor sample only
    double SteelUntil=0.,InitiativeUntil=0.;
    larpsouls::initiative::History Motion;
    larpsouls::initiative::Gate ClashGate;
    TWeakObjectPtr<ACharacter> MotionOwner;
#if ENABLE_DRAW_DEBUG
    FVector RecoveryOrigin=FVector::ZeroVector;
    double DebugAt=-10.,DebugA=0.,DebugB=0.;
#endif
    double NextForecastAt=0.,LastAnimationTrace=-100.;
    TArray<FLSBladeHistorySample> GripHistory;
    uint64 DeflectSerial=0,DeflectPlayerSwing=0;
    TWeakObjectPtr<ACharacter> DeflectPlayer;
    FLSSteelImpact PlayerGuardHit,FollowThrough;
    double PaidPress=-1.;
    double PlayerGuardAt=-1.;
    double GuardSampleTime=-1.;
    uint64 ReflexPlanSwing=0;
    FTransform ReflexPlanLocal=FTransform::Identity;
    FTransform GuardGrip=FTransform::Identity;
    TWeakObjectPtr<ACharacter> GuardTarget;
    larpsouls::enemy::boss::Cycle BossCycle;
    bool bBoss=false,bBossGlow=false;
    double ChargeUntil=-1.,ActiveDuration=1.12,ActiveCooldown=.26,ActiveDamageScale=1.,SwingStartedAt=0.;
    bool bRetimeNormal=false;
    FVector ActiveBladeBase=FVector(0,0,13),ActiveBladeTip=FVector(0,0,90);
    double ActiveContactLimit=215.;float ActiveSweepRadius=5.f;
    TWeakObjectPtr<UMaterialInterface> OriginalBlade;
    TWeakObjectPtr<UPointLightComponent> BossLight;
    int32 BladeSlot=INDEX_NONE;
    double PathAt=0, SampleTime=0;
    FTransform LastGrip=FTransform::Identity;
    FVector LastBody=FVector::ZeroVector;
};

struct FLSBladeBindState
{
    larpsouls::combat::bind::Contest Contest;
    larpsouls::combat::bind::EscapeKeys Escape;
    TWeakPtr<FLSArmedBot> Bot;
    TWeakObjectPtr<ACharacter> Player;
    TWeakObjectPtr<ULSSwordAnimInstance> PlayerGraph,EnemyGraph;
    FVector PlayerStart=FVector::ZeroVector,EnemyStart=FVector::ZeroVector;
    FVector Direction=FVector::ZeroVector,Normal=FVector::ZeroVector;
    FVector LocalA=FVector::ZeroVector,LocalB=FVector::ZeroVector;
    float PreviousWalkSpeed=0.f;
    double BadSince=-1.;
};

namespace LSArmed
{
uint16 BindMovementMask(const APlayerController* PC)
{
    if(!PC)return 0;
    const FKey Keys[]={EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::Up,EKeys::Left,EKeys::Down,EKeys::Right,EKeys::LeftShift};
    uint16 Mask=0;for(int32 I=0;I<int32(UE_ARRAY_COUNT(Keys));++I)if(PC->IsInputKeyDown(Keys[I]))Mask|=uint16(1u<<I);
    return Mask;
}
using namespace larpsouls::enemy;
static TAutoConsoleVariable<int32> Taper(TEXT("ls.TaperedSteel"),1,
    TEXT("1 uses the test sword diamond profile on steel contacts, 0 uses round blades."));
static TAutoConsoleVariable<int32> Clashes(TEXT("ls.SteelClash"),1,
    TEXT("0 disables attack clashes, 1 enables, 2 adds a contact log. Guards are independent."));
static TAutoConsoleVariable<int32> ClashDebug(TEXT("ls.ClashDebug"),0,
    TEXT("0 event log only, 1 outcome overlay, 2 blade snapshots and recoil, 3 forecast and soft-contact diagnostics."));
static TAutoConsoleVariable<float> ClashDebugSeconds(TEXT("ls.ClashDebugSeconds"),2.f,
    TEXT("Clash diagnostic lifetime in game seconds (0.2 to 8)."));
static TAutoConsoleVariable<int32> BindEnabled(TEXT("ls.BladeBind"),0,
    TEXT("1 enables timed blade lock; 0 uses initiative or soft steel depending on Experimental settings."));
static TAutoConsoleVariable<float> BindSeconds(TEXT("ls.BindSeconds"),1.4f,
    TEXT("Bind struggle duration in game seconds. 0.6-2.0."));
static TAutoConsoleVariable<float> BindEnemyCPS(TEXT("ls.BindEnemyCPS"),5.f,
    TEXT("Normal enemy mash cadence, 1-8.5 presses per game second; Warden +1.5."));
static TAutoConsoleVariable<int32> GuardDelay(TEXT("ls.EnemyGuardMS"),55,
    TEXT("Reaction before raising guard in ms, plus 55 ms pose blend. Negative disables."));
namespace blade = larpsouls::combat::blade;
namespace boss = larpsouls::enemy::boss;

FString Key(const FString& Name)
{
    FString Out;
    for (TCHAR C : Name) if (FChar::IsAlnum(C)) Out.AppendChar(FChar::ToLower(C));
    return Out;
}

bool Alive(ACharacter* P,const TCHAR* Expected)
{
    if (!IsValid(P)||P->IsActorBeingDestroyed()) return false;
    const UClass* Type=P->GetClass();
    while (Type && Type->GetName()!=Expected) Type=Type->GetSuperClass();
    if (!Type) return false;
    for (TFieldIterator<FProperty> It(P->GetClass());It;++It)
    {
        if (Key(It->GetName())!=TEXT("currenthp")) continue;
        const auto* N=CastField<FNumericProperty>(*It);
        if (!N) return false;
        const void* V=N->ContainerPtrToValuePtr<void>(P);
        return N->IsFloatingPoint()?N->GetFloatingPointPropertyValue(V)>0:N->GetSignedIntPropertyValue(V)>0;
    }
    return false;
}

// Stock game and HUD use these fields. No separate boss damage pool.
bool PromoteBoss(FLSArmedBot& B,const ULSWeaponVisualSettings* S)
{
    auto* P=B.Pawn.Get(); auto* Sword=B.Sword.Get();
    if(!P||!Sword)return false;
    FNumericProperty* Current=nullptr;FNumericProperty* Maximum=nullptr;
    for(TFieldIterator<FNumericProperty> It(P->GetClass());It;++It)
    {
        const FString Name=Key(It->GetName());
        if(Name==TEXT("currenthp"))Current=*It;
        if(Name==TEXT("maxhp")||(!Maximum&&Name==TEXT("maxhealth")))Maximum=*It;
    }
    if(!Current||!Maximum||Current->IsEnum()||Maximum->IsEnum())return false;
    void* C=Current->ContainerPtrToValuePtr<void>(P);void* M=Maximum->ContainerPtrToValuePtr<void>(P);
    auto Read=[](FNumericProperty* N,const void* V){return N->IsFloatingPoint()?N->GetFloatingPointPropertyValue(V):double(N->GetSignedIntPropertyValue(V));};
    auto Fits=[](FNumericProperty* N,double V){return N->IsFloatingPoint()?N->CanHoldValue(V):N->CanHoldValue(FMath::RoundToInt64(V));};
    auto Write=[](FNumericProperty* N,void* V,double X)
    {
        if(N->IsFloatingPoint())N->SetFloatingPointPropertyValue(V,X);
        else N->SetIntPropertyValue(V,FMath::RoundToInt64(X));
    };
    const double OldMax=Read(Maximum,M), OldHP=Read(Current,C);
    if(!FMath::IsFinite(OldMax)||!FMath::IsFinite(OldHP)||OldMax<=0.||OldHP<=0.||OldMax>10000.)return false;
    const bool Tagged=P->ActorHasTag(FName(TEXT("LSMiniBoss")));
    double NewMax=Tagged?OldMax:FMath::Clamp(OldMax*4.,12.,10000.);
    if(Maximum->IsInteger())NewMax=double(FMath::RoundToInt64(NewMax));
    double NewHP=Tagged?OldHP:NewMax*FMath::Clamp(OldHP/OldMax,0.,1.);
    if(Current->IsInteger())NewHP=FMath::Clamp(double(FMath::RoundToInt64(NewHP)),1.,NewMax);
    if(!Fits(Maximum,NewMax)||!Fits(Current,NewHP))return false;
    Write(Maximum,M,NewMax);Write(Current,C,NewHP);
    P->Tags.AddUnique(FName(TEXT("LSMiniBoss")));
    B.bBoss=true;
    B.BladeSlot=Sword->GetMaterialIndex(S->BladeSlot);
    if(B.BladeSlot!=INDEX_NONE)B.OriginalBlade=Sword->GetMaterial(B.BladeSlot);
    auto* Light=NewObject<UPointLightComponent>(P,TEXT("LS_BossSkillLight"));
    P->AddInstanceComponent(Light);Light->SetupAttachment(Sword);
    Light->SetRelativeLocation(FVector(0,0,48));Light->SetLightColor(FLinearColor(.02f,.8f,1.f));
    Light->SetIntensity(0.f);Light->SetAttenuationRadius(180.f);Light->SetCastShadows(false);Light->RegisterComponent();
    B.BossLight=Light;
    UE_LOG(LogLSArmed,Log,TEXT("Ashen Warden: %s promoted HP %.2f/%.2f"),*P->GetName(),NewHP,NewMax);
    return true;
}
void BossGlow(FLSArmedBot& B,const ULSWeaponVisualSettings* S,float Fraction)
{
    if(!B.bBoss)return;
    auto* Sword=B.Sword.Get();if(!Sword)return;
    const float Glow=FMath::Clamp(Fraction,0.f,1.f)*FMath::Max(0.f,S->MaxGlow);
    if(Glow>0.f&&B.BladeSlot!=INDEX_NONE&&B.OriginalBlade.IsValid())
    {
        if(!B.bBossGlow)
            if(auto* Material=S->ChargeBladeMaterial.LoadSynchronous())
                if(auto* MID=UMaterialInstanceDynamic::Create(Material,Sword)){Sword->SetMaterial(B.BladeSlot,MID);B.bBossGlow=true;}
        if(B.bBossGlow)
            if(auto* MID=Cast<UMaterialInstanceDynamic>(Sword->GetMaterial(B.BladeSlot)))MID->SetScalarParameterValue(TEXT("GlowStrength"),FMath::Max(2.f,Glow));
    }
    else if(B.bBossGlow)
    {
        Sword->SetMaterial(B.BladeSlot,B.OriginalBlade.Get());B.bBossGlow=false;
    }
    if(auto* Light=B.BossLight.Get())Light->SetIntensity(Glow*8.f);
}
// Bind only the existing Blueprint damage event. No second generic damage path.
struct FDamageCall
{
    UFunction* Fn=nullptr;
    FNumericProperty* Amount=nullptr;
    FObjectPropertyBase* Source=nullptr;
    FStructProperty* Location=nullptr;
    FStructProperty* Impulse=nullptr;

    bool Bind(ACharacter* P)
    {
        for (TFieldIterator<UFunction> It(P->GetClass());It;++It)
            if (It->NumParms==4 && Key(It->GetName())==TEXT("applydamage")) { Fn=*It; break; }
        if (!Fn) return false;
        for (TFieldIterator<FProperty> It(Fn);It;++It)
        {
            if (!It->HasAnyPropertyFlags(CPF_Parm)) continue;
            if (It->HasAnyPropertyFlags(CPF_ReturnParm)) return false;
            const FString Name=Key(It->GetName());
            if (Name==TEXT("damage")) Amount=CastField<FNumericProperty>(*It);
            if (Name==TEXT("damagecauser")) Source=CastField<FObjectPropertyBase>(*It);
            if (Name==TEXT("damagelocation")) Location=CastField<FStructProperty>(*It);
            if (Name==TEXT("damageimpulse")) Impulse=CastField<FStructProperty>(*It);
        }
        return Amount && Amount->IsFloatingPoint() && Source && Location && Impulse &&
            Location->Struct==TBaseStructure<FVector>::Get() && Impulse->Struct==Location->Struct;
    }
};

bool Clear(UWorld* W,ACharacter* Enemy,ACharacter* Player,const FVector& A,const FVector& B)
{
    FCollisionQueryParams Q(SCENE_QUERY_STAT(LSArmedSight),false,Enemy);
    Q.AddIgnoredActor(Player);
    return !W->LineTraceTestByChannel(A,B,ECC_Visibility,Q) &&
           !W->LineTraceTestByChannel(A,B,ECC_Pawn,Q);
}

void Finish(FLSArmedBot& B,const larpsouls::enemy::Rules& R,double Now,bool Perfect)
{
    if (!B.Duel.running) return;
    auto Used=R;Used.cooldown=B.ActiveCooldown;
    if(Perfect)
        Used.stagger=FMath::Clamp(ULSOptionsLibrary::LoadOptions().ParryStunMS,200,2000)/1000.;
    if(B.bBoss)B.BossCycle.finished(Perfect,B.Duel.previous>=B.Duel.close);
    B.Duel.finish(Used,Now,Perfect);
    if(!Perfect&&B.InitiativeUntil>Now)B.Duel.ready_at=B.InitiativeUntil;
    B.InitiativeUntil=0.;
    B.Motion.reset();
    B.SteelStop=2.;
    if(Perfect)UE_LOG(LogLSArmed,Log,TEXT("Perfect parry: enemy stagger %.3f sec"),Used.stagger);
    BossGlow(B,GetDefault<ULSWeaponVisualSettings>(),0.f);
    if (auto* Graph=B.Graph.Get())
    {
        Graph->SetCombatVisualState(false,false,false);
        if (B.Swing.IsValid() && Graph->Montage_IsPlaying(B.Swing.Get()))
            Graph->Montage_Stop(.08f,B.Swing.Get());
    }
    B.Swing.Reset();
    B.Victim.Reset();
}

void Release(FLSArmedBot& B,bool Resume)
{
    if(auto* Light=B.BossLight.Get())Light->DestroyComponent();
    if (auto* Sword=B.Sword.Get()) Sword->DestroyComponent();
    auto* P=B.Pawn.Get();
    if (!P) return;
    auto* Mesh=P->GetMesh();
    P->SetActorTickEnabled(B.OldPawnTick);
    P->bUseControllerRotationYaw=B.OldControllerYaw;
    if (auto* Move=P->GetCharacterMovement())
    {
        Move->RemoveRootMotionSource(FName(TEXT("LSEnemyKnockback")));
        Move->bOrientRotationToMovement=B.OldOrient;
        Move->bUseControllerDesiredRotation=B.OldDesired;
    }
    if (Mesh)
    {
        Mesh->VisibilityBasedAnimTickOption=B.OldVisibility;
        Mesh->bEnableUpdateRateOptimizations=B.OldRate;
        if (Resume && B.Graph.IsValid() && Mesh->GetAnimInstance()==B.Graph.Get())
            Mesh->SetAnimInstanceClass(B.Original);
    }
    // A corpse keeps its existing reaction and never gets a restarted AI.
    if (Resume && B.AI.IsValid() && P->GetController()==B.AI.Get() && B.Brain.IsValid())
    {
        B.AI->SetActorTickEnabled(B.OldAITick);
        B.Brain->SetComponentTickEnabled(B.OldBrainTick);
        B.Brain->RestartLogic();
    }
}

TSharedPtr<FLSArmedBot> Claim(ACharacter* P,const ULSWeaponVisualSettings* S)
{
    auto* AI=Cast<AAIController>(P->GetController());
    auto* Brain=AI?AI->GetBrainComponent():nullptr;
    if (AI && !Brain) Brain=AI->FindComponentByClass<UBrainComponent>();
    auto* Mesh=P->GetMesh();
    auto* Move=P->GetCharacterMovement();
    if (!Brain || !Mesh || !Move || !Move->IsMovingOnGround() || !Mesh->GetAnimInstance() ||
        Mesh->GetAnimInstance()->IsAnyMontagePlaying() || !Mesh->DoesSocketExist(S->HandSocket) ||
        !S->bPreferAuthoredSword || !S->AuthoredIdle.StartsWith(TEXT("GS_")) ||
        !S->AuthoredNormal.StartsWith(TEXT("GS_")) || !S->AuthoredSkill.StartsWith(TEXT("GS_")) ||
        !S->AuthoredCharge.StartsWith(TEXT("GS_")) || !Mesh->GetSkeletalMeshAsset()) return {};
    // Refuse an ongoing template action and preflight the entire local set
    // before changing the pawn. Preflight() alone also accepts the v5 fallback.
    for (TFieldIterator<FBoolProperty> It(P->GetClass());It;++It)
    {
        const FString Field=Key(It->GetName());
        if ((Field==TEXT("isattacking") || Field==TEXT("ischargingattack")) &&
            It->GetPropertyValue_InContainer(P)) return {};
    }
    TArray<FString> Clips={S->AuthoredIdle,S->AuthoredCharge,S->AuthoredNormal,S->AuthoredSkill};
    for (auto* Gait : {TEXT("Jog"),TEXT("TravelMode")})
        for (auto* Dir : {TEXT("Fwd"),TEXT("Right"),TEXT("Bwd"),TEXT("Left")})
            Clips.Add(FString::Printf(TEXT("GS_%s_%s"),Gait,Dir));
    for (const FString& Name : Clips)
    {
        const FString Path=FString::Printf(TEXT("/Game/Larpsouls/Animations/AuthoredLocal/%s.%s"),*Name,*Name);
        auto* Seq=LoadObject<UAnimSequence>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        if (!Seq || Seq->GetSkeleton()!=Mesh->GetSkeletalMeshAsset()->GetSkeleton() ||
            Seq->IsValidAdditive() || Seq->HasRootMotion() || Seq->GetPlayLength()<=0) return {};
    }
    UStaticMesh* Asset=S->SwordMesh.LoadSynchronous();
    if (!Asset) return {};
    auto B=MakeShared<FLSArmedBot>();
    B->Pawn=P; B->AI=AI; B->Brain=Brain;
    B->Original=Mesh->GetAnimInstance()->GetClass();
    B->OldVisibility=Mesh->VisibilityBasedAnimTickOption;
    B->OldRate=Mesh->bEnableUpdateRateOptimizations;
    B->OldPawnTick=P->IsActorTickEnabled();
    B->OldOrient=Move->bOrientRotationToMovement;
    B->OldControllerYaw=P->bUseControllerRotationYaw;
    B->OldDesired=Move->bUseControllerDesiredRotation;
    B->OldBrainTick=Brain->IsComponentTickEnabled();
    B->OldAITick=AI->IsActorTickEnabled();
    Mesh->SetAnimInstanceClass(ULSSwordAnimInstance::StaticClass());
    auto* Graph=Cast<ULSSwordAnimInstance>(Mesh->GetAnimInstance());
    if (!Graph || !Graph->IsAuthored() || !Graph->AttackClip(false))
    {
        Mesh->SetAnimInstanceClass(B->Original);
        return {};
    }
    auto* Sword=NewObject<UStaticMeshComponent>(P);
    Sword->SetStaticMesh(Asset);
    Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sword->SetGenerateOverlapEvents(false);
    Sword->SetCanEverAffectNavigation(false);
    Sword->SetupAttachment(Mesh,S->HandSocket);
    Sword->SetRelativeLocationAndRotation(S->HandOffset,S->HandRotation);
    Sword->SetRelativeScale3D(FVector(S->HandScale));
    P->AddInstanceComponent(Sword);
    Sword->RegisterComponent();
    if (!Sword->IsRegistered() || Sword->GetAttachParent()!=Mesh)
    {
        Sword->DestroyComponent();
        Mesh->SetAnimInstanceClass(B->Original);
        return {};
    }
    B->Graph=Graph; B->Sword=Sword;
    Brain->StopLogic(TEXT("LSArmed owns combat"));
    Brain->SetComponentTickEnabled(false);
    AI->SetActorTickEnabled(false);
    AI->StopMovement();
    Move->StopMovementImmediately();
    P->SetActorTickEnabled(false);
    Move->bOrientRotationToMovement=false;
    Move->bUseControllerDesiredRotation=false;
    P->bUseControllerRotationYaw=false;
    Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Mesh->bEnableUpdateRateOptimizations=false;
    UE_LOG(LogLSArmed,Log,TEXT("Armed %s with %s"),*P->GetName(),*Asset->GetName());
    return B;
}

FTransform Grip(const FLSArmedBot& B,const ULSWeaponVisualSettings* S)
{
    return B.Sword->GetRelativeTransform()*B.Pawn->GetMesh()->GetSocketTransform(S->HandSocket,RTS_World);
}

// All authored variants within the same named game animation family
// share the corresponding virtual guard silhouette.
larpsouls::combat::adaptive_guard::GuardClipFamily GuardFamily(const UAnimSequence* Clip)
{
    return Clip?larpsouls::combat::adaptive_guard::guard_clip_family(TCHAR_TO_UTF8(*Clip->GetName())):
        larpsouls::combat::adaptive_guard::GuardClipFamily::Unknown;
}

// Search authored virtual guard alternatives in component space. The animation
// worker scores the actual solved mannequin pose before it commits a candidate.
bool BuildGuardSearch(ACharacter* Defender,ULSSwordAnimInstance* Graph,const FTransform& Attachment,
    const FLSBladeArc& Future,double FirstFraction,const ULSWeaponVisualSettings* S,
    TArray<FLSGuardPoseCandidate>& Plans,FTransform& Fallback,bool Wide)
{
    namespace c=larpsouls::contact;
    namespace ag=larpsouls::combat::adaptive_guard;
    if(!Defender||!Defender->GetMesh()||!Graph)return false;
    const auto* Mesh=Defender->GetMesh();const FTransform Space=Mesh->GetComponentTransform();
    FTransform Hand=Mesh->GetSocketTransform(S->HandSocket,RTS_World);
    const FTransform Original=Hand;
    if(Graph->GetGuardReferenceHand(Hand)&&FVector::Dist(Hand.GetLocation(),Original.GetLocation())>45.)Hand=Original;
    const FTransform Grip=Attachment*Hand;
    const FVector A=Grip.TransformPosition(S->BladeBaseLocal),Z=Grip.TransformPosition(S->BladeTipLocal);
    const auto V=[](const FVector& P){return c::V{P.X,P.Y,P.Z};};
    const auto UE=[](c::V P){return FVector(P.x,P.y,P.z);};
    double Best=1.e20;
    for(int32 I=0;I<=6;++I)
    {
        const double Start=FMath::Clamp(FirstFraction,0.,1.);
        const auto E=Future.At(FMath::Lerp(Start,1.,double(I)/6));
        const auto Next=Future.At(FMath::Lerp(Start,1.,double(FMath::Min(I+1,6))/6));
        auto RecordInterval=[&]()
        {
            if(GLSSteelAI.GetValueOnGameThread()==0)return;
            auto& Plan=Plans.Last();
            Plan.NextBase=Space.InverseTransformPosition(Next.TransformPosition(S->BladeBaseLocal));
            Plan.NextTip=Space.InverseTransformPosition(Next.TransformPosition(S->BladeTipLocal));
            Plan.ForecastPhase=double(I)/6.;
        };
        const FVector EA=E.TransformPosition(S->BladeBaseLocal),EZ=E.TransformPosition(S->BladeTipLocal);
        const auto Near=c::segments(V(A),V(Z),V(EA),V(EZ));
        const FVector Axis=(EZ-EA).GetSafeNormal(),Dir=(Z-A).GetSafeNormal();
        if(Axis.IsNearlyZero()||Dir.IsNearlyZero())continue;
        if(Wide&&Mesh->GetBoneIndex(TEXT("upperarm_r"))!=INDEX_NONE)
        {
            // User-selected high diagonal A guard silhouette, in avatar space.
            // All rotations are solved through the game mannequin's arm bones.
            const FRotator Facing(0.,Defender->GetControlRotation().Yaw,0.);
            const FVector Forward=Facing.Vector(),Right=FRotationMatrix(Facing).GetUnitAxis(EAxis::Y),Up=FVector::UpVector;
            const FVector Shoulder=Mesh->GetSocketLocation(TEXT("upperarm_r"));
            for(double Height:{14.,30.})for(double Ahead:{20.,34.})for(double Lateral:{-14.,8.})for(double Down:{.65,1.05})
            {
                const FVector Style=(-Right*.85-Up*Down+Forward*.16).GetSafeNormal();
                const FQuat Turn=FQuat::FindBetweenNormals(Dir,Style).GetNormalized();
                const FVector Wrist=Shoulder+Up*Height+Forward*Ahead+Right*Lateral;
                const FTransform Goal((Turn*Hand.GetRotation()).GetNormalized(),Wrist,Hand.GetScale3D());
                if(Goal.ContainsNaN())continue;
                const auto CG=Attachment*Goal;
                const auto Pair=c::segments(V(CG.TransformPosition(S->BladeBaseLocal)),V(CG.TransformPosition(S->BladeTipLocal)),V(EA),V(EZ));
                const double Gap=(Pair.a-Pair.b).length();
                Plans.Add({Goal.GetRelativeTransform(Space),Space.InverseTransformPosition(EA),Space.InverseTransformPosition(EZ),
                    true,true,Space.InverseTransformVectorNoScale(Style),Space.InverseTransformVectorNoScale(Up)});
                RecordInterval();
                if(Gap<Best){Best=Gap;Fallback=Goal;}
            }
            continue;
        }
        // Search both sides of the avatar's blade silhouette. A single
        // projected orientation was biased toward the original guard clip.
        FVector Desired=FVector::VectorPlaneProject(Dir,Axis).GetSafeNormal();
        if(Desired.IsNearlyZero())Desired=FVector::VectorPlaneProject(FVector::UpVector,Axis).GetSafeNormal();
        if(Desired.IsNearlyZero())Desired=FVector::VectorPlaneProject(FVector::RightVector,Axis).GetSafeNormal();
        if(Desired.IsNearlyZero())continue;
        const FVector Directions[]={Dir,Desired,-Desired,FQuat(Axis,PI/2.).RotateVector(Desired),FQuat(Axis,-PI/2.).RotateVector(Desired)};
        FQuat OriginalTurn=FQuat::FindBetweenNormals(Dir,Desired).GetNormalized();
        const double OriginalAngle=OriginalTurn.AngularDistance(FQuat::Identity);
        if(OriginalAngle>FMath::DegreesToRadians(70.))OriginalTurn=FQuat::Slerp(FQuat::Identity,OriginalTurn,FMath::DegreesToRadians(70.)/OriginalAngle).GetNormalized();
        for(int32 K=0;K<(Wide?5:3);++K)
        {
            FQuat Turn=Wide?FQuat::FindBetweenNormals(Dir,Directions[K].GetSafeNormal()).GetNormalized():FQuat::Slerp(FQuat::Identity,OriginalTurn,double(K)*.5).GetNormalized();
            const double Angle=Turn.AngularDistance(FQuat::Identity);
            if(Wide&&Angle>FMath::DegreesToRadians(135.))Turn=FQuat::Slerp(FQuat::Identity,Turn,FMath::DegreesToRadians(135.)/Angle).GetNormalized();
            for(int32 Variant=0;Variant<2;++Variant)
            {
                const double Station=Variant==0?Near.u:(Wide?.55:.5);
                const FVector Contact=Variant==0||!Wide?UE(Near.b):FMath::Lerp(EA,EZ,.5);
                const FVector Point=FMath::Lerp(A,Z,Station);
                const FVector Shift=UE(ag::limited_offset(V(Contact-Hand.GetLocation()-Turn.RotateVector(Point-Hand.GetLocation())),55.));
                FTransform Goal((Turn*Hand.GetRotation()).GetNormalized(),Hand.GetLocation()+Shift,Hand.GetScale3D());
                if(Goal.ContainsNaN())continue;
                const auto CG=Attachment*Goal;
                const auto Pair=c::segments(V(CG.TransformPosition(S->BladeBaseLocal)),V(CG.TransformPosition(S->BladeTipLocal)),V(EA),V(EZ));
                const double Gap=(Pair.a-Pair.b).length();
                Plans.Add({Goal.GetRelativeTransform(Space),Space.InverseTransformPosition(EA),Space.InverseTransformPosition(EZ),Wide});
                RecordInterval();
                if(Gap<Best){Best=Gap;Fallback=Goal;}
            }
        }
    }
    return !Plans.IsEmpty()&&(Wide||Best<85.);
}

void Sample(FLSArmedBot& B,ACharacter* Player,const FDamageCall& Call,const larpsouls::enemy::Rules& R,
            const ULSWeaponVisualSettings* S,double Now,float Damage,FLSHitReactionTracker* Reactions)
{
    auto* Enemy=B.Pawn.Get();
    auto* W=Enemy->GetWorld();
    auto* Graph=B.Graph.Get();
    auto* Montage=B.Swing.Get();
    if (!Montage || !Graph->Montage_IsPlaying(Montage) || B.Victim.Get()!=Player ||
        Graph->GetCurrentActiveMontage()!=Montage)
    {
        Finish(B,R,Now,false);
        return;
    }
    const double T=Graph->Montage_GetPosition(Montage)/Montage->GetPlayLength();
    const double Prev=B.Duel.previous;
    if(FMath::IsFinite(T)&&B.ActiveDuration>0.)Graph->Montage_SetPlayRate(Montage,float(Montage->GetPlayLength()/B.ActiveDuration*LSPhaseClock(B.bRetimeNormal,B.Duel.open,B.Duel.close).rate_for_elapsed(T,Now-B.SwingStartedAt,W->GetDeltaSeconds(),B.ActiveDuration)));
    if (!FMath::IsFinite(T) || T<Prev || T>1) { Finish(B,R,Now,false); return; }
    const FTransform A=B.LastGrip, Z=Grip(B,S);
    const FVector Start=B.LastBody, End=Enemy->GetActorLocation();
    const double Elapsed=Now-B.SampleTime;
    B.LastGrip=Z; B.LastBody=End; B.SampleTime=Now; B.Duel.previous=T;
    LSTracePose(Enemy,TEXT("enemy_swing"),Graph->SteelClip()?static_cast<const UObject*>(Graph->SteelClip()):Montage,
        B.Duel.serial,T,Z,Z.TransformPosition(B.ActiveBladeBase),Z.TransformPosition(B.ActiveBladeTip),B.LastAnimationTrace);
    const auto Span=blade::clip(Prev,T,B.Duel.open,B.Duel.close);
    FLSBladeArc Arc(A,Z);
    if(Span&&S->HandSocket==TEXT("hand_r"))
        Arc.Refine(Graph->SteelClip(),B.Sword->GetRelativeTransform(),Prev,T);
    if (B.Duel.spent || A.ContainsNaN() || Z.ContainsNaN() ||
        !blade::continuous(Elapsed,FVector::Dist(Start,End),Arc.MaxAngle()) ||
        (T-Prev)*B.ActiveDuration>.125) return;
    // Keep evaluated poses, never predicted positions, in a bounded game-time history.
    if(B.GripHistory.IsEmpty()||Now-B.GripHistory.Last().At>=.018)
        B.GripHistory.Add({Z,Now,T,B.Duel.serial});
    while(B.GripHistory.Num()>1&&(B.GripHistory.Num()>32||Now-B.GripHistory[0].At>.205))B.GripHistory.RemoveAt(0);
    auto* Bridge=W->GetSubsystem<ULSArenaBridge>();
    auto* Armed=W->GetSubsystem<ULSArmedEnemies>();
    auto TryGuardContact=[&]()
    {
        const auto Hit=B.PlayerGuardHit;B.PlayerGuardHit=FLSSteelImpact{};
        if(Hit.Time>1.||Hit.Time>=B.SteelStop||!Bridge||!Armed||
            !Bridge->IsAdaptiveGuardActive(Player))return false;
        if(!larpsouls::combat::adaptive_guard::guard_swing_started(Hit.EnemyPhase,B.Duel.open,B.Duel.close))
        {
            UE_LOG(LogLSArmed,Log,TEXT("guard rejected outside authored swing phase %.4f [%.4f,%.4f]"),Hit.EnemyPhase,B.Duel.open,B.Duel.close);
            return false;
        }
        const bool Follow=Hit.bRebound&&B.DeflectSerial==Hit.Serial&&B.DeflectPlayer.Get()==Player;
        if(Follow&&(!Bridge->CanContinueSteelGuard(Enemy,Player,B.PaidPress)||B.Duel.spent))return false;
        const float Factor=Follow?float(larpsouls::combat::adaptive_guard::deflect_scale(true)):
            Bridge->ResolveIncomingSword(Enemy,Player,Hit.Point,true,B.PlayerGuardAt,Hit.bTimedAssist);
        if(Factor==0.f)
        {
            Armed->CommitSteel(Player,Hit,-1.,false);
            Finish(B,R,Now,true);
            if(Reactions)Reactions->BeginParry(Enemy,Now,FMath::Clamp(ULSOptionsLibrary::LoadOptions().ParryStunMS,200,2000));
            LSTraceEvent(W,TEXT("guard_perfect"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,0.);
            UE_LOG(LogLSArmed,Log,TEXT("adaptive guard: confirmed steel perfect parry"));
            return true;
        }
        if(Factor>0.f&&Factor<1.f)
        {
            if(Armed->SoftSteelDeflection())
            {
                if(Hit.bRebound&&!B.Duel.spent)
                {
                    auto Bounce=Hit;
                    Bounce.Label=TEXT("guard_rebound");
                    Bounce.Hold=.085f;
                    Bounce.ShiftB=-Hit.Normal*11.;
                    if(Armed->CommitSteel(Player,Bounce,-1.,false))
                    {
                        Finish(B,R,Now,false);
                        LSTraceEvent(W,TEXT("guard_rebound"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,Hit.Time);
                        return true;
                    }
                }
                if(Follow)return false;
                if(Armed->CommitSteel(Player,Hit,-1.,true)&&Hit.bMargin)
                {
                    B.PaidPress=Bridge->GuardPressAt(Player);
                    B.PlayerGuardHit=B.FollowThrough;
                    B.FollowThrough=FLSSteelImpact{};
                }
                LSTraceEvent(W,TEXT("guard_late_steel"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,Factor);
                return false; // only a later measured body hit may deal reduced damage
            }
            Armed->CommitSteel(Player,Hit,-1.,true);
            Finish(B,R,Now,false);
            LSTraceEvent(W,TEXT("guard_late_steel"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,Factor);
            UE_LOG(LogLSArmed,Log,TEXT("adaptive guard: confirmed late steel intercept"));
            return true;
        }
        // Not facing / insufficient stamina: there is no defensive steel outcome.
        return false;
    };
    // The outer margin and a subsequent real impact may share a body sample.
    auto ResolveThrough=[&](double U)
    {
        for(int Pass=0;Pass<2&&larpsouls::combat::adaptive_guard::contact_before_sample(B.PlayerGuardHit.Time,U);++Pass)
            if(TryGuardContact())return true;
        return false;
    };
    if(!Span){ResolveThrough(1.);return;}
    if(ResolveThrough(Span->begin))return;

    const double Extent=FMath::Max(B.ActiveBladeBase.Size(),B.ActiveBladeTip.Size());
    double Travel=0.;
    const int Steps=Arc.Steps(Span->begin,Span->end,Extent,B.ActiveSweepRadius,Travel);
    if (!Steps) return;
    if (!Bridge || !Enemy->IsA(Call.Source->PropertyClass)) return;
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(LSArmedBlade),false,Enemy);
    Query.bFindInitialOverlaps=true;
    const auto Shape=FCollisionShape::MakeSphere(B.ActiveSweepRadius);
    const auto Serial=B.Duel.serial;
    TArray<FHitResult> Hits;
    for (int I=0;I<=Steps;++I)
    {
        const double U=FMath::Lerp(Span->begin,Span->end,double(I)/Steps);
        if(U>=B.SteelStop)return;
        if(ResolveThrough(U))return;
        const double SampleTime=FMath::Lerp(Prev,T,U);
        const FVector Body=FMath::Lerp(Start,End,U);
        const FTransform Pose=Arc.At(U);
        const FVector Base=Pose.TransformPosition(B.ActiveBladeBase);
        const FVector Tip=Pose.TransformPosition(B.ActiveBladeTip);
        const double Distance=FVector::Dist(Body,Player->GetActorLocation());
        if (Distance>B.ActiveContactLimit) continue;
        Hits.Reset();
        W->SweepMultiByObjectType(Hits,Base,Tip,FQuat::Identity,Objects,Shape,Query);
        for (const auto& Hit : Hits)
        {
            if (Hit.GetActor()!=Player) continue;
            const FVector Point=Hit.bStartPenetrating?Hit.Location:Hit.ImpactPoint;
            if (Point.ContainsNaN() || !Clear(W,Enemy,Player,Body,Pose.GetLocation()) ||
                !Clear(W,Enemy,Player,Pose.GetLocation(),Point) ||
                !Clear(W,Enemy,Player,Body,Player->GetActorLocation())) continue;
            FStructOnScope Data(Call.Fn);
            void* Addr=Data.GetStructMemory();
            Call.Source->SetObjectPropertyValue_InContainer(Addr,Enemy);
            *Call.Location->ContainerPtrToValuePtr<FVector>(Addr)=Point;
            *Call.Impulse->ContainerPtrToValuePtr<FVector>(Addr)=FVector::ZeroVector;
            if (!B.Duel.accept(Serial,SampleTime,Distance,B.ActiveContactLimit,true,true)) continue;
            const float Factor=B.DeflectSerial==Serial&&B.DeflectPlayer.Get()==Player?float(larpsouls::combat::adaptive_guard::deflect_scale(true)):
                Bridge->ResolveIncomingSword(Enemy,Player,Point,false,Now-Elapsed*(1.-U));
            UE_LOG(LogLSArmed,Log,TEXT("%s strike %llu contact t=%.3f factor=%.2f"),
                *Enemy->GetName(),static_cast<unsigned long long>(Serial),SampleTime,Factor);
            if (Factor==0.f)
            {
                Finish(B,R,Now,true);
                if(Reactions)Reactions->BeginParry(Enemy,Now,FMath::Clamp(ULSOptionsLibrary::LoadOptions().ParryStunMS,200,2000));
                return;
            }
            if (Factor>0.f && Factor<=1.f && IsValid(Player))
            {
                const auto Cut=LSRateCut(Player,Base,Tip,B.ActiveSweepRadius);
                const float Scale=LSCutMultiplier(Cut);
                const float Applied=Damage*Factor*B.ActiveDamageScale*Scale;
                Call.Amount->SetFloatingPointPropertyValue(Call.Amount->ContainerPtrToValuePtr<void>(Addr),Applied);
                Player->ProcessEvent(Call.Fn,Addr);
                Bridge->ShowCutFeedback(true,LSCutLabel(Cut.grade),Scale,Applied,float(Cut.coverage));
                LSTraceEvent(W,TEXT("enemy_body_damage"),Enemy,Player,Serial,SampleTime,Applied);
            }
            return;
        }
    }
}

bool StartStrike(FLSArmedBot& B,ACharacter* Player,const larpsouls::enemy::Rules& R,const ULSWeaponVisualSettings* S,double Now)
{
    auto* P=B.Pawn.Get();auto* Graph=B.Graph.Get();
    const auto Move=B.BossCycle.peek();const auto Spec=boss::profile(Move);
    const bool Medium=B.bBoss&&Spec.medium;
    const bool Alt=!Medium&&(B.bBoss?Spec.alternate:(B.Duel.serial%2)!=0)&&Graph->HasAlternateAttack()&&
        S->AuthoredNormalAlternate.StartsWith(TEXT("GS_"));
    auto* Clip=Graph->AttackClip(Medium,Alt);
    const double Open=Medium?boss::medium_open:(Alt?S->AuthoredAlternateOpen:S->AuthoredNormalOpen);
    const double Close=Medium?boss::medium_close:(Alt?S->AuthoredAlternateClose:S->AuthoredNormalClose);
    const double Duration=larpsouls::combat::adaptive_guard::enemy_clip_base(Medium)/LSNormalSlashSpeed();
    if(!Clip||!(Open>0&&Open<Close&&Close<1))return false;
    auto* M=Graph->PlaySlotAnimationAsDynamicMontage(Clip,ULSSwordAnimInstance::SwordSlot,
        .10f,.14f,float(Clip->GetPlayLength()/Duration*LSPhaseClock(!Medium,Open,Close).rate(0.)),1,0.f,0.f);
    if(!M)return false;
    if(!B.Duel.begin(Now,Open,Close)){Graph->Montage_Stop(.04f,M);return false;}
    B.SteelStop=2.;
    Graph->SetSteelSource(Clip);
    B.LastAnimationTrace=-100.;
    LSTraceEvent(P->GetWorld(),TEXT("enemy_swing_start"),P,Player,B.Duel.serial,0.,Duration);
    B.bRetimeNormal=!Medium;B.SwingStartedAt=Now;B.ActiveDuration=Duration;B.ActiveCooldown=B.bBoss?Spec.cooldown:R.cooldown;B.ActiveDamageScale=B.bBoss?Spec.damage:1.;
    const auto Options=ULSOptionsLibrary::LoadOptions();
    B.ActiveBladeBase=S->BladeBaseLocal;
    B.ActiveBladeTip=blade::extended_tip(S->BladeBaseLocal,S->BladeTipLocal,Options.SwordReachMultiplier);
    B.ActiveSweepRadius=float(blade::hit_radius(Options.SwordHitboxRadiusCM));
    B.ActiveContactLimit=R.limit;
    if(B.bBoss)B.BossCycle.started();
    B.Swing=M;B.Victim=Player;
    B.LastGrip=Grip(B,S);B.LastBody=P->GetActorLocation();B.SampleTime=Now;
    B.GripHistory.Reset();B.GripHistory.Add({B.LastGrip,Now,0.,B.Duel.serial});
    Graph->SetCombatVisualState(false,false,true);
    UE_LOG(LogLSArmed,Log,TEXT("%s strike %llu %s windup %.3f sec%s"),
        *P->GetName(),static_cast<unsigned long long>(B.Duel.serial),*Clip->GetName(),Open*Duration,
        B.bBoss?TEXT(" (Ashen Warden)"):TEXT(""));
    return true;
}

void Think(FLSArmedBot& B,ACharacter* Player,const FDamageCall& Call,const larpsouls::enemy::Rules& R,
           const ULSWeaponVisualSettings* S,double Now,float Dt,float Damage,FLSHitReactionTracker* Reactions)
{
    auto* P=B.Pawn.Get();
    auto* AI=B.AI.Get();
    auto* Graph=B.Graph.Get();
    auto* W=P->GetWorld();
    if(B.GuardTarget.Get()!=Player)
    {
        B.Reflex={};B.GuardTarget=Player;B.GuardSampleId=0;
    }
    if(!Player||B.Duel.stage(Now)!=Stage::Ready||B.ChargeUntil>=0.||
       Graph->IsAnyMontagePlaying()||B.Brain->IsRunning()||!P->GetCharacterMovement()->IsMovingOnGround())
    {
        B.Reflex.cancel();
        Graph->SetDefenseVisualState(false,100.f);
    }
    if (!Player || !P->GetCharacterMovement()->IsMovingOnGround() ||
        B.Brain->IsRunning())
    {
        if (B.Brain->IsRunning()) B.Brain->StopLogic(TEXT("LSArmed exclusive control"));
        AI->StopMovement();
        Finish(B,R,Now,false);
        if(B.ChargeUntil>=0.){B.ChargeUntil=-1.;Graph->SetCombatVisualState(false,false,false);BossGlow(B,S,0.f);}
        return;
    }
    if (B.Duel.running)
    {
        const uint64 Serial=B.Duel.serial;
        const bool Interrupted=B.SteelStop<=1.;
        Sample(B,Player,Call,R,S,Now,Damage,Reactions);
        if(Interrupted&&B.Duel.running&&Serial==B.Duel.serial&&B.Pawn.IsValid())
            Finish(B,R,Now,false);
        return;
    }
    if(Now<B.SteelUntil)
    {
        AI->StopMovement();
        return;
    }
    if(B.ChargeUntil>=0.)
    {
        AI->StopMovement();
        if(Graph->IsAnyMontagePlaying()||B.Victim.Get()!=Player)
        {
            B.ChargeUntil=-1.;Graph->SetCombatVisualState(false,false,false);BossGlow(B,S,0.f);
            return;
        }
        if(Now<B.ChargeUntil)
        {
            BossGlow(B,S,float(.25+.75*(1.-(B.ChargeUntil-Now)/boss::charge_seconds)));
            return;
        }
        B.ChargeUntil=-1.;
        if(!StartStrike(B,Player,R,S,Now)){Graph->SetCombatVisualState(false,false,false);BossGlow(B,S,0.f);}
        else BossGlow(B,S,1.f);
        return;
    }
    if (Graph->IsAnyMontagePlaying() || B.Duel.stage(Now)==Stage::Stagger)
    {
        AI->StopMovement();
        return;
    }
    const FVector Delta=Player->GetActorLocation()-P->GetActorLocation();
    const double Distance=Delta.Size();
    const bool Visible=Distance<=R.acquire &&
        Clear(W,P,Player,P->GetActorLocation(),Player->GetActorLocation());
    const int32 Delay=GuardDelay.GetValueOnGameThread();
    auto* Arena=W->GetSubsystem<ULSArenaBridge>();
    const FVector Direction=Delta.GetSafeNormal2D();
    const bool Free=Delay>=0&&Graph->HasDefensePose()&&B.Duel.stage(Now)==Stage::Ready&&
        !P->GetMesh()->IsAnySimulatingPhysics()&&
        !P->GetCharacterMovement()->GetRootMotionSource(FName(TEXT("LSEnemyKnockback"))).IsValid();
    const bool Defending=B.Reflex.step(Now,Arena?Arena->VisibleSlash(Player):0,Free,Visible,Distance,
        FVector::DotProduct(P->GetActorForwardVector(),Direction),
        FVector::DotProduct(Player->GetActorForwardVector(),-Direction),FMath::Clamp(Delay,0,500)/1000.);
    Graph->SetDefenseVisualState(B.Reflex.raised(Now),100.f);
    if(!Defending){Graph->ClearAdaptiveGuardTarget();B.ReflexPlanSwing=0;}
    if(Defending)
    {
        AI->StopMovement();B.PathAt=0;
        Graph->SetCombatVisualState(false,false,false);
        return;
    }
    const Plan Task=B.Duel.decide(R,Now,Distance,
        FVector::DotProduct(P->GetActorForwardVector(),Delta.GetSafeNormal2D()),Visible);
    if (Task==Plan::Wait) { AI->StopMovement(); B.PathAt=0; return; }
    // Track during approach, then lock facing for the committed cut.
    if (!Delta.IsNearlyZero())
    {
        const double Yaw=FMath::FixedTurn(P->GetActorRotation().Yaw,Delta.Rotation().Yaw,360.*Dt);
        const FRotator Facing(0,Yaw,0);
        P->SetActorRotation(Facing);
        AI->SetControlRotation(Facing);
    }
    if (Task==Plan::Pursue)
    {
        Graph->SetCombatVisualState(Distance>450.,false,false);
        if (Now>=B.PathAt)
        {
            B.PathAt=Now+.28;
            const auto Status=AI->MoveToActor(Player,Visible?float(R.commit*.78):20.f,false,true,true);
            if (Status==EPathFollowingRequestResult::Failed && Visible)
                B.PathAt=Now;
        }
        if (Visible && B.PathAt<=Now) P->AddMovementInput(Delta.GetSafeNormal2D(),1.f,true);
        return;
    }
    AI->StopMovement();
    B.PathAt=0;
    Graph->SetCombatVisualState(false,false,false);
    if (Task==Plan::Separate)
    {
        P->AddMovementInput(-Delta.GetSafeNormal2D(),.45f,true);
        return;
    }
    if (Task!=Plan::Strike) return;
    if(B.bBoss&&boss::profile(B.BossCycle.peek()).charge)
    {
        B.ChargeUntil=Now+boss::charge_seconds;B.Victim=Player;
        Graph->SetCombatVisualState(false,true,false);BossGlow(B,S,.25f);
        UE_LOG(LogLSArmed,Log,TEXT("Ashen Warden: charged sword skill windup %.2f sec"),boss::charge_seconds);
        return;
    }
    StartStrike(B,Player,R,S,Now);
}
} // namespace LSArmed

bool ULSArmedEnemies::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type==EWorldType::Game || Type==EWorldType::PIE;
}

void ULSArmedEnemies::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    HitReactions=MakeShared<FLSHitReactionTracker>();
    TickHandle=FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&ULSArmedEnemies::AfterActors);
}

void ULSArmedEnemies::Deinitialize()
{
    if (TickHandle.IsValid()) FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
    FinishBladeBind(true);ClearPlayerGuard();
    for (const auto& B:Bots)
        LSArmed::Release(*B,LSArmed::Alive(B->Pawn.Get(),TEXT("BP_CombatEnemy_C")));
    Bots.Reset();HitReactions.Reset();
    Super::Deinitialize();
}

void ULSArmedEnemies::AfterActors(UWorld* World,ELevelTick TickType,float DeltaSeconds)
{
    if (World!=GetWorld() || !World || World->GetNetMode()!=NM_Standalone ||
        TickType!=LEVELTICK_All || DeltaSeconds<=0.f || !World->HasBegunPlay()) return;
    if(LSArmed::Clashes.GetValueOnGameThread()>=2)
    {
        if(auto* Local=World->GetFirstPlayerController())
            if(auto* Pawn=Cast<ACharacter>(Local->GetPawn());Pawn&&Pawn->GetMesh())
                if(auto* Graph=Cast<ULSSwordAnimInstance>(Pawn->GetMesh()->GetAnimInstance()))
                    Graph->DrawSteelError();
        for(const auto& Bot:Bots)if(Bot->Graph.IsValid())Bot->Graph->DrawSteelError();
    }
#if ENABLE_DRAW_DEBUG
    // Two recovery strips on a common time scale beside the contact.
    if(LSArmed::ClashDebug.GetValueOnGameThread()>=2)
    {
        const auto* PCView=World->GetFirstPlayerController();
        const FVector Right=PCView?FRotationMatrix(PCView->GetControlRotation()).GetUnitAxis(EAxis::Y):FVector::RightVector;
        for(const auto& Bot:Bots)
        {
            const double Age=World->GetTimeSeconds()-Bot->DebugAt;
            const double Longest=FMath::Max(Bot->DebugA,Bot->DebugB);
            if(Age<0.||Age>Longest+.12||Longest<=0.)continue;
            auto Bar=[&](double Height,double Duration,FColor Color)
            {
                const FVector From=Bot->RecoveryOrigin+FVector(0,0,Height)-Right*18.;
                const FVector Width=Right*36.;
                DrawDebugLine(World,From,From+Width,FColor(48,48,48),false,0.f,0,3.f);
                if(Duration>Age)DrawDebugLine(World,From,From+Width*((Duration-Age)/Longest),Color,false,0.f,0,2.f);
                else DrawDebugPoint(World,From,6.f,FColor::Green,false,0.f);
            };
            Bar(26.,Bot->DebugA,FColor::Cyan);
            Bar(22.,Bot->DebugB,FColor::Orange);
        }
    }
#endif
    // One post-actor coordinator. Both freshly evaluated poses must be read
    // before any bot consumes its interval. Player dispatch remains on even
    // if armed AI is disabled.
    if(auto* Bridge=World->GetSubsystem<ULSArenaBridge>())
        Bridge->SampleSlashAfterActors(World,TickType,DeltaSeconds);
    const auto Saved=ULSOptionsLibrary::LoadOptions();
    if(HitReactions)HitReactions->Update(World,World->GetTimeSeconds(),Saved.HitReactionMS);
    if(!bEnabled){FinishBladeBind(true);ClearPlayerGuard();return;}
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    const double Extra=larpsouls::combat::blade::reach_extension((S->BladeTipLocal-S->BladeBaseLocal).Size(),
        S->HandScale,Saved.SwordReachMultiplier,Saved.SwordHitboxRadiusCM,S->BladeSweepRadius);
    const larpsouls::enemy::Rules R{PursuitCm,CommitCm+Extra,ContactLimitCm+Extra,CrowdCm,FacingCos,
                                  CooldownSeconds,StaggerSeconds,SwingSeconds};
    const double Now=World->GetTimeSeconds();
    auto* PC=World->GetFirstPlayerController();
    auto* Player=IsValid(PC)?Cast<ACharacter>(PC->GetPawn()):nullptr;
    LSArmed::FDamageCall Call;
    const bool Eligible=R.valid() && Damage>0 && FMath::IsFinite(Damage) &&
        S->BladeSweepRadius>0 && S->BladeSweepRadius<=15 && S->HandScale>0 &&
        !S->BladeBaseLocal.ContainsNaN() && !S->BladeTipLocal.ContainsNaN() &&
        !S->BladeBaseLocal.Equals(S->BladeTipLocal) &&
        LSArmed::Alive(Player,TEXT("BP_CombatCharacter_C")) && PC->IsLocalController() &&
        !PC->IsPaused() && Call.Bind(Player) && World->GetSubsystem<ULSArenaBridge>();
    if (Eligible && Now>=NextScan)
    {
        NextScan=Now+.4;
        for (TActorIterator<ACharacter> It(World);It;++It)
        {
            auto* Candidate=*It;
            if (!LSArmed::Alive(Candidate,TEXT("BP_CombatEnemy_C")) ||
                Bots.ContainsByPredicate([Candidate](const TSharedPtr<FLSArmedBot>& Item)
                    { return Item->Pawn.Get()==Candidate; })) continue;
            if (auto Bot=LSArmed::Claim(Candidate,S))
            {
                if(bMiniBossEnabled&&(!bBossClaimed||Candidate->ActorHasTag(FName(TEXT("LSMiniBoss"))))&&LSArmed::PromoteBoss(*Bot,S))bBossClaimed=true;
                Bots.Add(Bot);
            }
            else if (!bWarned)
            {
                bWarned=true;
                UE_LOG(LogLSArmed,Warning,TEXT("Stock enemy retained: check idle AI brain, montage, hand socket and authored local assets"));
            }
        }
    }
    PreparePlayerGuard(Eligible?Player:nullptr,DeltaSeconds);
    for (int32 I=Bots.Num()-1;I>=0;--I)
    {
        auto& B=*Bots[I];
        auto* P=B.Pawn.Get();
        const bool LivingBot=LSArmed::Alive(P,TEXT("BP_CombatEnemy_C"));
        if (!LivingBot || !B.AI.IsValid() || !B.Brain.IsValid() || P->GetController()!=B.AI.Get() ||
            !B.Sword.IsValid() || !B.Graph.IsValid() || !P->GetMesh() ||
            P->GetMesh()->GetAnimInstance()!=B.Graph.Get() || !P->GetCharacterMovement())
        {
            LSArmed::Release(B,LivingBot);
            Bots.RemoveAtSwap(I);
            continue;
        }
        // First contact frame still samples strictly earlier enemy body events.
        // Once that swing is finished, the bound participant must not start another.
        if(BladeBind&&BladeBind->Bot.Pin()==Bots[I]&&!B.Duel.running)
        { B.AI->StopMovement();P->GetCharacterMovement()->StopMovementImmediately();continue; }
        // Recheck the target after each synchronous Blueprint damage callback.
        const bool Live=Eligible && LSArmed::Alive(Player,TEXT("BP_CombatCharacter_C"));
        LSArmed::Think(B,Live?Player:nullptr,Call,R,S,Now,DeltaSeconds,Damage,HitReactions.Get());
    }
    AdvanceBladeBind(Eligible?Player:nullptr,Now);
}

void ULSArmedEnemies::FindSteel(ACharacter* Player,uint64 Swing,const FLSBladeArc& Arc,
    double From,double To,FLSSteelImpact& Out,
    double GuardFrom,double GuardTo,double PlayerPhase,double PlayerDuration,double PlayerOpen,double PlayerClose,bool PlayerMotionValid,FVector PlayerTravel,FLSSteelImpact* Follow)
{
    namespace c=larpsouls::contact;
    if(!bEnabled||!IsValid(Player)||!Player->GetMesh())return;
    const bool CanClash=LSArmed::Clashes.GetValueOnGameThread()>0;
    const bool CanGuard=LSArmed::GuardDelay.GetValueOnGameThread()>=0;
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    const double Now=GetWorld()->GetTimeSeconds();
    auto Blade=[S](const FTransform& A,const FTransform& B,c::Rod& Out)
    {
        if(A.ContainsNaN()||B.ContainsNaN()||!A.GetScale3D().Equals(B.GetScale3D())||
           FVector::Dist(A.GetLocation(),B.GetLocation())>200.)return false;
        auto Vec=[](FVector V){return c::V{V.X,V.Y,V.Z};};
        FQuat Q=(B.GetRotation()*A.GetRotation().Inverse()).GetNormalized();
        if(Q.W<0.)Q=Q*(-1.);
        FVector Axis;double Angle;
        Q.ToAxisAndAngle(Axis,Angle);
        if(Angle>2.094396)return false;
        if(Angle<1.e-7){Axis=FVector::UpVector;Angle=0.;}
        Out={{Vec(A.GetLocation()),Vec(B.GetLocation()-A.GetLocation()),Vec(Axis.GetSafeNormal()),Angle},
             Vec(A.TransformPosition(S->BladeBaseLocal)),Vec(A.TransformPosition(S->BladeTipLocal)),1.15};
        return true;
    };
    const bool Profile=LSArmed::Taper.GetValueOnGameThread()!=0&&
        S->SwordMesh.ToSoftObjectPath().GetAssetName()==TEXT("LS_TestSword")&&
        S->BladeBaseLocal.Equals(FVector(0,0,13))&&S->BladeTipLocal.Equals(FVector(0,0,90));
    auto Edge=[](const FTransform& T,const c::Rod& R)
    {
        const FVector X=T.GetRotation().GetAxisX();
        return c::EdgeBlade{R,{X.X,X.Y,X.Z},T.GetScale3D().X};
    };
    const bool Active=PlayerMotionValid&&From<To&&Arc.MaxAngle()<=2.094396;
    if(PlayerHistoryOwner.Get()!=Player||PlayerHistorySwing!=Swing){PlayerGripHistory.Reset();PlayerHistoryOwner=Player;PlayerHistorySwing=Swing;}
    const auto CurrentGrip=Arc.At(1.);
    if(Active&&!CurrentGrip.ContainsNaN()&&(PlayerGripHistory.IsEmpty()||Now-PlayerGripHistory.Last().At>=.018))
        PlayerGripHistory.Add({CurrentGrip,Now,PlayerPhase,Swing});
    while(PlayerGripHistory.Num()>1&&(PlayerGripHistory.Num()>32||Now-PlayerGripHistory[0].At>.205))PlayerGripHistory.RemoveAt(0);
    const auto Options=ULSOptionsLibrary::LoadOptions();
    const bool Initiative=Options.bClashInitiative&&SoftSteelDeflection();
    const double Backtrack=SoftSteelDeflection()?Options.ExperimentalBacktrackMS:0.;
    for(const auto& Bot:Bots)
    {
        auto& B=*Bot;
        auto* P=B.Pawn.Get();
        if(!P||!P->GetMesh()||!B.Sword.IsValid()||!B.Graph.IsValid())continue;
        if(auto* Bridge=GetWorld()->GetSubsystem<ULSArenaBridge>();Bridge&&SoftSteelDeflection()&&Bridge->SlashAlreadyHit(Player,P,Swing))continue;
        const auto Start=B.GuardGrip;
        const double Dt=Now-B.GuardSampleTime;
        const bool Same=B.GuardSampleId==Swing;
        B.GuardGrip=LSArmed::Grip(B,S);
        B.GuardSampleTime=Now;B.GuardSampleId=Swing;
        if(!Same||!(Dt>0&&Dt<=.125)||B.ChargeUntil>=0.||
           P->GetMesh()->GetAnimInstance()!=B.Graph.Get()||P->GetMesh()->IsAnySimulatingPhysics()||
           !P->GetCharacterMovement()||!P->GetCharacterMovement()->IsMovingOnGround()||
           P->GetCharacterMovement()->GetRootMotionSource(FName(TEXT("LSEnemyKnockback"))).IsValid()||
           !LSArmed::Alive(P,TEXT("BP_CombatEnemy_C")))continue;
        FLSBladeArc Other(Start,B.GuardGrip);
        double Lo=From,Hi=To,EndPhase=-1.;
        bool EnemyActive=false;
        const bool Attacking=B.Duel.running;
        const bool Prior=B.DeflectSerial==B.Duel.serial&&B.DeflectPlayer.Get()==Player&&B.DeflectPlayerSwing==Swing;
        const bool Track=Initiative&&Attacking;
        // Translation of the avatar is not animated blade speed.
        const FVector Station=FMath::Lerp(S->BladeBaseLocal,S->BladeTipLocal,.70);
        auto Travel=[&](const FLSBladeArc& Path,FVector RootDelta,double Until)
        {
            FVector Last=Path.At(0.).TransformPosition(Station);
            double Distance=0.;
            for(int32 J=1;J<=Path.N;++J)
            {
                const double U=FMath::Min(Until,double(J)/Path.N);
                const FVector Point=Path.At(U).TransformPosition(Station)-RootDelta*U;
                Distance+=FVector::Dist(Last,Point);Last=Point;
                if(U>=Until)break;
            }
            return Distance;
        };
        auto Measure=[&](double Until)
        {
            return larpsouls::initiative::History::Step{Dt*Until,Travel(Arc,PlayerTravel,Until),
                Travel(Other,P->GetActorLocation()-B.LastBody,Until)};
        };
        if(Attacking)
        {
            auto* M=B.Swing.Get();
            if(!CanClash||!M||M->GetPlayLength()<=0||B.Victim.Get()!=Player||B.Duel.spent||
               !B.Graph->Montage_IsPlaying(M)||B.Graph->GetCurrentActiveMontage()!=M||
               (Prior&&!Track)||
               FMath::Abs((Now-B.SampleTime)-Dt)>.0001)continue;
            const double T=B.Graph->Montage_GetPosition(M)/M->GetPlayLength();
            const auto Span=LSArmed::blade::clip(B.Duel.previous,T,LSClashOpen(B.Duel.open,B.ActiveDuration),B.Duel.close);
            // Bounded forward authored-pose forecast, diagnostic only. Actual steel
            // response is still based on the measured sweep below.
            if((LSArmed::Clashes.GetValueOnGameThread()>=3||GLSClashChoreo.GetValueOnGameThread()!=0)&&Now>=B.NextForecastAt&&
               PlayerDuration>0.&&PlayerPhase>=0.&&PlayerPhase<1.&&T>=0.&&T<1.&&
               FVector::DistSquared(P->GetActorLocation(),Player->GetActorLocation())<FMath::Square(350.))
            {
                B.NextForecastAt=Now+.08;
                auto* GraphA=Cast<ULSSwordAnimInstance>(Player->GetMesh()->GetAnimInstance());
                const bool NormalA=GraphA&&GraphA->SteelClip()&&(GraphA->SteelClip()->GetFName()==TEXT("GS_Attack_A_Fast")||GraphA->SteelClip()->GetFName()==TEXT("GS_Attack_B_Fast"));
                const auto ClockA=LSPhaseClock(NormalA,PlayerOpen,PlayerClose),ClockB=LSPhaseClock(B.bRetimeNormal,B.Duel.open,B.Duel.close);
                const double Horizon=FMath::Min(ClockA.horizon(PlayerPhase,PlayerDuration,1.,FMath::Clamp(GLSClashForecastMs.GetValueOnGameThread(),100,350)/1000.),
                    ClockB.horizon(T,B.ActiveDuration,1.,.35));
                const double EndA=ClockA.advance(PlayerPhase,Horizon,PlayerDuration),EndB=ClockB.advance(T,Horizon,B.ActiveDuration);
                if(Horizon>.01)
                {
                    const auto PA=LSArmed::blade::clip(ClockA.time(PlayerPhase),ClockA.time(EndA),ClockA.time(LSClashOpen(PlayerOpen,PlayerDuration)),ClockA.time(PlayerClose));
                    const auto PB=LSArmed::blade::clip(ClockB.time(T),ClockB.time(EndB),ClockB.time(LSClashOpen(B.Duel.open,B.ActiveDuration)),ClockB.time(B.Duel.close));
                    if(PA&&PB&&GraphA)
                    {
                        const double L=FMath::Max(PA->begin,PB->begin),R=FMath::Min(PA->end,PB->end);
                        FLSBladeArc FutureA(Arc.At(1.),Arc.At(1.)),FutureB(B.GuardGrip,B.GuardGrip);
                        const FTransform PlayerAttach=Arc.At(1.).GetRelativeTransform(Player->GetMesh()->GetSocketTransform(S->HandSocket,RTS_World));
                        if(L<R&&FutureA.Forecast(GraphA->SteelClip(),PlayerAttach,PlayerPhase,EndA,Player->GetVelocity()*Horizon,ClockA)&&
                           FutureB.Forecast(B.Graph->SteelClip(),B.Sword->GetRelativeTransform(),T,EndB,P->GetVelocity()*Horizon,ClockB))
                        {
                            if(GLSClashChoreo.GetValueOnGameThread()!=0&&GraphA->CanPlanClashBias()&&B.Graph->CanPlanClashBias()&&
                               LSArmed::Clear(GetWorld(),P,Player,Player->GetActorLocation(),P->GetActorLocation()))
                            {
                                larpsouls::steel_assist::Window Window;
                                const bool Smart=GLSSteelAI.GetValueOnGameThread()!=0;
                                double BestGap=14.,BestETA=0.;FVector Offset=FVector::ZeroVector;
                                const auto V=[](const FVector& X){return c::V{X.X,X.Y,X.Z};};
                                for(int32 J=0;J<=12;++J)
                                {
                                    const double U=FMath::Lerp(L,R,double(J)/12),ETA=U*Horizon;
                                    if(!Smart&&(ETA<.055||ETA>.35))continue;
                                    const auto XA=FutureA.At(U),XB=FutureB.At(U);
                                    const auto Near=c::segments(V(XA.TransformPosition(S->BladeBaseLocal)),V(XA.TransformPosition(S->BladeTipLocal)),
                                        V(XB.TransformPosition(S->BladeBaseLocal)),V(XB.TransformPosition(S->BladeTipLocal)));
                                    const auto Delta=Near.b-Near.a;const double Gap=Delta.length();
                                    if(Smart)Window.add(Delta,ETA);
                                    else if(Gap<BestGap&&Gap>2.8)
                                    {BestGap=Gap;BestETA=ETA;Offset=FVector(Delta.x,Delta.y,Delta.z)*.5;}
                                }
                                if(Smart)
                                {
                                    const auto Plan=Window.choose();
                                    BestETA=Plan.eta;BestGap=Plan.gap;
                                    Offset=FVector(Plan.shift.x,Plan.shift.y,Plan.shift.z);
                                }
                                if(BestETA>0.)
                                {
                                    if(LSArmed::ClashDebug.GetValueOnGameThread()>=3)
                                        UE_LOG(LogLSArmed,Log,TEXT("LSClashPlan swing=%llu enemy=%s etaMs=%.1f gap=%.2f shift=%.2f predictionOnly=1"),
                                            static_cast<unsigned long long>(Swing),*P->GetName(),BestETA*1000.,BestGap,Offset.Size());
                                    GraphA->SetClashBias(Offset,BestETA);B.Graph->SetClashBias(-Offset,BestETA);
                                    LSTraceEvent(GetWorld(),TEXT("clash_choreo_plan"),Player,P,Swing,PlayerPhase,BestGap);
                                    UE_LOG(LogLSArmed,Log,TEXT("clash choreography plan gap=%.2f eta=%.0fms (animation only)"),BestGap,BestETA*1000.);
                                }
                            }
                            for(int32 I=0;I<8;++I)
                            {
                                const double A=FMath::Max(0.,L*8-I),Z=FMath::Min(1.,R*8-I);
                                if(A>=Z)continue;
                                c::Rod RA,RB;
                                if(!Blade(FutureA.At(double(I)/8),FutureA.At(double(I+1)/8),RA)||
                                   !Blade(FutureB.At(double(I)/8),FutureB.At(double(I+1)/8),RB))break;
                                const c::Query Q{Horizon/8,A,Z};
                                const auto H=c::sweep(RA,RB,Q);
                                if(c::closingContact(H).status==c::Status::Impact)
                                {
                                    UE_LOG(LogLSArmed,Log,TEXT("forecast (not confirmed) %s ahead=%.1fms playerPhase=%.3f enemyPhase=%.3f"),*P->GetName(),1000.*Horizon*(I+H.time)/8.,PlayerPhase,T);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if(!PlayerMotionValid)continue;
            if(Span&&S->HandSocket==TEXT("hand_r"))
                Other.Refine(B.Graph->SteelClip(),B.Sword->GetRelativeTransform(),B.Duel.previous,T);
            if((T-B.Duel.previous)*B.ActiveDuration>.125||
               !LSArmed::blade::continuous(Dt,FVector::Dist(B.LastBody,P->GetActorLocation()),Other.MaxAngle()))continue;
            EnemyActive=bool(Span);
            Lo=Span&&Active?FMath::Max(From,Span->begin):0.;Hi=Span&&Active?FMath::Min(To,Span->end):0.;
            if(Track)
            {
                if(B.MotionOwner.Get()!=Player){B.Motion.reset();B.ClashGate={};B.MotionOwner=Player;}
                B.Motion.begin({Swing,B.Duel.serial},Now-Dt);
            }
            if(Lo>=Hi&&!(Backtrack>0.&&!Prior&&(Active||EnemyActive)))
            {
                if(Track)B.Motion.append(Measure(1.));
                continue;
            }
            EndPhase=T;
        }
        else
        {
            if(B.Reflex.pending&&B.Reflex.seen==Swing&&PlayerDuration>0.&&PlayerPhase>=0.&&PlayerPhase<1.&&B.Graph->HasDefensePose())
            {
                auto* GraphA=Cast<ULSSwordAnimInstance>(Player->GetMesh()->GetAnimInstance());
                const bool NormalA=GraphA&&GraphA->SteelClip()&&(GraphA->SteelClip()->GetFName()==TEXT("GS_Attack_A_Fast")||GraphA->SteelClip()->GetFName()==TEXT("GS_Attack_B_Fast"));
                const auto Clock=LSPhaseClock(NormalA,PlayerOpen,PlayerClose);
                if(B.ReflexPlanSwing!=Swing&&GraphA)
                {
                    const double Horizon=Clock.horizon(PlayerPhase,PlayerDuration,PlayerClose,.45);
                    const double End=Clock.advance(PlayerPhase,Horizon,PlayerDuration);
                    FLSBladeArc Future(Arc.At(1.),Arc.At(1.));
                    const FTransform Attach=Arc.At(1.).GetRelativeTransform(Player->GetMesh()->GetSocketTransform(S->HandSocket,RTS_World));
                    if(Horizon>.01&&End>=PlayerOpen-.025&&Future.Forecast(GraphA->SteelClip(),Attach,PlayerPhase,End,Player->GetVelocity()*Horizon,Clock))
                    {
                        TArray<FLSGuardPoseCandidate> Plans;FTransform Target;
                        const double First=FMath::Clamp((Clock.time(FMath::Max(PlayerPhase,PlayerOpen-.025))-Clock.time(PlayerPhase))*PlayerDuration/Horizon,0.,1.);
                        if(LSArmed::BuildGuardSearch(P,B.Graph.Get(),B.Sword->GetRelativeTransform(),Future,First,S,Plans,Target,LSArmed::GuardFamily(GraphA->SteelClip())==larpsouls::combat::adaptive_guard::GuardClipFamily::A))
                        {
                            B.ReflexPlanSwing=Swing;B.ReflexPlanLocal=Target.GetRelativeTransform(P->GetMesh()->GetComponentTransform());
                            B.Graph->SetGuardPoseCandidates(Plans,B.Sword->GetRelativeTransform());
                            UE_LOG(LogLSArmed,Log,TEXT("enemy guard pose search planned %d candidates"),Plans.Num());
                        }
                    }
                }
                if(B.ReflexPlanSwing==Swing)B.Graph->SetAdaptiveGuardTarget(B.ReflexPlanLocal*P->GetMesh()->GetComponentTransform(),float(Dt));
            }
            Lo=FMath::Max(Lo,GuardFrom);Hi=FMath::Min(Hi,GuardTo);
            if(!Active||Lo>=Hi||!CanGuard||!B.Reflex.pending||B.GuardTarget.Get()!=Player||
               (B.DeflectPlayer.Get()==Player&&B.DeflectPlayerSwing==Swing)||
               B.Duel.stage(Now)!=larpsouls::enemy::Stage::Ready||B.Graph->IsAnyMontagePlaying())continue;
            const FVector Delta=Player->GetActorLocation()-P->GetActorLocation();
            if(FVector::DotProduct(P->GetActorForwardVector(),Delta.GetSafeNormal2D())<.5)continue;
        }
        if(Other.MaxAngle()>2.094396)continue;
        const int32 Count=FMath::Max(Arc.N,Other.N);
        auto FindContact=[&](FLSSteelImpact& Candidate,bool Strict)
        {
            bool UsedPlayerHistory=false,UsedEnemyHistory=false,GuardRebound=false;
            double BacktrackUsed=0.;
            c::SteelPair Pair{};
            double Time=2.;
            c::EdgeScore ScoreA,ScoreB;
            bool UsedTaper=false,Assisted=false;
            for(int32 I=0;I<Count;++I)
            {
                const double L=FMath::Max(0.,Lo*Count-I),R=FMath::Min(1.,Hi*Count-I);
                if(L>=R)continue;
                const double L0=double(I)/Count,L1=double(I+1)/Count;
                c::Rod Attack,Defense;
                if(!Blade(Arc.At(L0),Arc.At(L1),Attack)||!Blade(Other.At(L0),Other.At(L1),Defense))break;
                c::Query Q{Dt/Count,L,R};
                if(!Attacking)
                {
                    const double Begin=Now-Dt*(1.-L0);
                    if(!B.Reflex.pending||B.Reflex.seen!=Swing)continue;
                    Q.begin=FMath::Max(L,(B.Reflex.ready-Begin)/Q.seconds);
                    Q.end=FMath::Min(R,(B.Reflex.end-Begin)/Q.seconds);
                    if(Q.begin>=Q.end)continue;
                }
                const auto E1=Edge(Arc.At(L0),Attack),E2=Edge(Other.At(L0),Defense);
                auto Uniform=[](const FVector& Scale)
                {
                    return Scale.X>0.&&Scale.Equals(FVector(Scale.X),.0001);
                };
                UsedTaper=Profile&&E1.valid()&&E2.valid()&&Uniform(Arc.At(L0).GetScale3D())&&
                    Uniform(Other.At(L0).GetScale3D());
                const auto Result=c::gameplaySteel(E1,E2,Q,UsedTaper,Strict?0.:GLSSteelAssistRadius.GetValueOnGameThread());
                const auto H=Result.hit;
                Assisted=Result.assisted;
                if(Result.assisted){UsedTaper=false;UE_LOG(LogLSArmed,Log,TEXT("steel measured tolerance contact %s"),*P->GetName());}
                if(LSArmed::Clashes.GetValueOnGameThread()>=3&&(H.status!=c::Status::Miss||Result.rawStatus!=c::Status::Miss))
                    UE_LOG(LogLSArmed,Log,TEXT("steel candidate %s attack=%d status=%d closing=%.2f playerPhase=%.3f enemyPhase=%.3f"),
                    *P->GetName(),int32(Attacking),int32(Result.rawStatus),H.closing,PlayerPhase,EndPhase);
                if(H.status!=c::Status::Impact||H.closing<=0.)continue;
                if(Attacking)
                {
                    Pair=c::respond(Attack,Defense,Q,H);
                    if(Pair.result==c::Result::Rest)continue;
                }
                else
                {
                    if(GLSSteelAI.GetValueOnGameThread()!=0&&SoftSteelDeflection()&&!Result.assisted)
                    {
                        auto GuardHit=H;
                        Swap(GuardHit.alongA,GuardHit.alongB);
                        GuardRebound=larpsouls::steel_assist::rebound(GuardHit,E2.axis(H.time),E1.axis(H.time));
                    }
                    Pair.hit=H;
                    Pair.hold=.045;Pair.retreatA=FMath::Clamp(H.closing*.005,1.,7.);
                    Pair.retreatB=Pair.retreatA*.32;
                }
                ScoreA=c::scoreEdge(E1,H,false);
                ScoreB=c::scoreEdge(E2,H,true);
                Time=(I+H.time)/Count;
                break;
            }
            // Temporal leniency for virtual steel only: compare a measured current
            // sweep with an earlier measured pose from the same committed action.
            // Never apply historical body hits, undo damage, or create lock/IK holds.
            if(!Strict&&Time>1.&&Attacking&&PlayerMotionValid&&(Active||EnemyActive)&&Backtrack>0.&&EndPhase>=0.)
            {
                namespace ag=larpsouls::combat::adaptive_guard;
                auto Probe=[&](const FLSBladeHistorySample& Sample,bool OldPlayer)
                {
                    if(!ag::history_window(OldPlayer?EnemyActive:Active,Attacking,B.Duel.spent,Backtrack))return;
                    const double Age=Now-Sample.At;
                    if(Sample.Grip.ContainsNaN()||Sample.Serial!=(OldPlayer?Swing:B.Duel.serial)||
                        !ag::history_sample(Age,Backtrack,Sample.Phase,
                            OldPlayer?LSClashOpen(PlayerOpen,PlayerDuration):LSClashOpen(B.Duel.open,B.ActiveDuration),
                            OldPlayer?PlayerClose:B.Duel.close))return;
                    // Rewind is small and requires the actors to remain near.
                    if(FVector::DistSquared(Player->GetActorLocation(),P->GetActorLocation())>FMath::Square(260.))return;
                    const auto CurrentSpan=OldPlayer?LSArmed::blade::clip(B.Duel.previous,EndPhase,LSClashOpen(B.Duel.open,B.ActiveDuration),B.Duel.close):LSArmed::blade::clip(0.,1.,From,To);
                    if(!CurrentSpan)return;
                    const FLSBladeArc& CurrentArc=OldPlayer?Other:Arc;
                    for(int32 J=0;J<CurrentArc.N;++J)
                    {
                        const double Q0=FMath::Max(CurrentSpan->begin,double(J)/CurrentArc.N),Q1=FMath::Min(CurrentSpan->end,double(J+1)/CurrentArc.N);
                        if(Q0>=Q1)continue;
                        const auto XA=CurrentArc.At(Q0),XB=CurrentArc.At(Q1);
                        c::Rod Moving,Old;
                        if(!Blade(XA,XB,Moving)||!Blade(Sample.Grip,Sample.Grip,Old))continue;
                        const c::Query Q{Dt*(Q1-Q0),0.,1.};
                        Moving.radius=Old.radius=FMath::Clamp(double(GLSSteelAssistRadius.GetValueOnGameThread()),1.15,6.);
                        const auto Result=c::closingContact(OldPlayer?c::sweep(Old,Moving,Q):c::sweep(Moving,Old,Q));
                        if(Result.status!=c::Status::Impact)continue;
                        const double At=FMath::Lerp(Q0,Q1,Result.time);
                        if(At>=Time)continue;
                        const FVector Point(Result.point.x,Result.point.y,Result.point.z);
                        const FVector OldOrigin=(OldPlayer?Player:P)->GetActorLocation(),OldGrip=Sample.Grip.GetLocation();
                        if(!LSArmed::Clear(GetWorld(),P,Player,OldOrigin,OldGrip)||!LSArmed::Clear(GetWorld(),P,Player,OldGrip,Point))continue;
                        Time=At;Pair.hit=Result;Pair.result=c::Result::Glance;Pair.hold=0.;
                        UsedPlayerHistory=OldPlayer;UsedEnemyHistory=!OldPlayer;BacktrackUsed=Age*1000.;
                        UsedTaper=false;
                    }
                };
                for(int32 J=B.GripHistory.Num()-1;J>=0;--J)Probe(B.GripHistory[J],false);
                for(int32 J=PlayerGripHistory.Num()-1;J>=0;--J)Probe(PlayerGripHistory[J],true);
            }
            if(Time>=Candidate.Time)return false;
            const auto& H=Pair.hit;
            const FVector Contact(H.point.x,H.point.y,H.point.z);
            auto ClearPath=[&](ACharacter* Owner,const FLSBladeArc& Path)
            {
                const FVector GripPoint=Path.At(Time).GetLocation();
                return LSArmed::Clear(GetWorld(),P,Player,Owner->GetActorLocation(),GripPoint)&&
                    LSArmed::Clear(GetWorld(),P,Player,GripPoint,Contact);
            };
            if((!UsedPlayerHistory&&!ClearPath(Player,Arc))||(!UsedEnemyHistory&&!ClearPath(P,Other)))return false;
            auto HandAt=[&](ACharacter* Owner,const FLSBladeArc& Path)
            {
                const FTransform Hand=Owner->GetMesh()->GetSocketTransform(TEXT("hand_r"),RTS_World);
                return Hand.GetRelativeTransform(Path.P[Path.N])*Path.At(Time);
            };
            Candidate=FLSSteelImpact{};
            Candidate.bAssisted=Assisted;
            Candidate.bMeasured=!Assisted&&!UsedPlayerHistory&&!UsedEnemyHistory;
            if(Track&&!Assisted&&!UsedPlayerHistory&&!UsedEnemyHistory)
            {
                const auto Speed=B.Motion.measure(Measure(Time));
                Candidate.SpeedA=Speed.player;Candidate.SpeedB=Speed.enemy;Candidate.WindowSeconds=Speed.seconds;
                Candidate.BladeA0=Arc.At(Time).TransformPosition(S->BladeBaseLocal);
                Candidate.BladeA1=Arc.At(Time).TransformPosition(S->BladeTipLocal);
                Candidate.BladeB0=Other.At(Time).TransformPosition(S->BladeBaseLocal);
                Candidate.BladeB1=Other.At(Time).TransformPosition(S->BladeTipLocal);
            }
            Candidate.EnemyPhase=Attacking?FMath::Lerp(B.Duel.previous,EndPhase,Time):-1.;
            Candidate.Bot=Bot;Candidate.Serial=B.Duel.serial;Candidate.Time=Time;Candidate.Attacking=Attacking;Candidate.BacktrackMs=BacktrackUsed;
            Candidate.HandA=HandAt(Player,Arc);Candidate.HandB=HandAt(P,Other);
            Candidate.Normal=FVector(H.normal.x,H.normal.y,H.normal.z);Candidate.Point=Contact;
            Candidate.Hold=float(Pair.hold);
            Candidate.QualityA=ScoreA.quality;Candidate.QualityB=ScoreB.quality;Candidate.AlongA=H.alongA;Candidate.AlongB=H.alongB;
            Candidate.ZoneA=FMath::Clamp(int32(H.alongA*12.)+1,1,12);
            Candidate.ZoneB=FMath::Clamp(int32(H.alongB*12.)+1,1,12);
            Candidate.Tapered=UsedTaper;
            Candidate.bRebound=GuardRebound;
            Candidate.ShiftA=Candidate.Normal*Pair.retreatA+FVector(Pair.slipA.x,Pair.slipA.y,Pair.slipA.z);
            Candidate.ShiftB=-Candidate.Normal*Pair.retreatB+FVector(Pair.slipB.x,Pair.slipB.y,Pair.slipB.z);
            Candidate.Label=BacktrackUsed>0.?TEXT("backtrack"):!Attacking?TEXT("guard"):Pair.result==c::Result::Arrest?TEXT("arrest"):
                Pair.result==c::Result::Bind?TEXT("bind"):
                Pair.result==c::Result::Glance?TEXT("glance"):Pair.result==c::Result::Displaced?TEXT("displace"):TEXT("rebound");
            if(GuardRebound)
            {
                Candidate.Hold=.085f;Candidate.ShiftA=Candidate.Normal*11.;Candidate.ShiftB=-Candidate.Normal*3.;
                Candidate.Label=TEXT("enemy_guard_rebound");
            }
            return true;
        };
        if(Track&&LSArmed::ClashDebug.GetValueOnGameThread()>=3&&Lo<Hi)
        {
            const auto ToV=[](const FVector& Point){return c::V{Point.X,Point.Y,Point.Z};};
            const auto A=Arc.At(Hi),Z=Other.At(Hi);
            const auto Near=c::segments(ToV(A.TransformPosition(S->BladeBaseLocal)),ToV(A.TransformPosition(S->BladeTipLocal)),
                ToV(Z.TransformPosition(S->BladeBaseLocal)),ToV(Z.TransformPosition(S->BladeTipLocal)));
            UE_LOG(LogLSArmed,Log,TEXT("LSClashProbe swing=%llu enemy=%s serial=%llu dtMs=%.3f interval=%.4f,%.4f endGapCM=%.2f priorSoft=%d subdivisions=%d"),
                static_cast<unsigned long long>(Swing),*P->GetName(),static_cast<unsigned long long>(B.Duel.serial),Dt*1000.,Lo,Hi,
                (Near.b-Near.a).length(),int32(Prior),Count);
        }
        if(FindContact(Out,Track&&Prior)&&Follow)
        {
            *Follow=FLSSteelImpact{};
            // Preserve the earlier margin event and its damage ordering. Only
            // a later exact contact in the same pair can upgrade it.
            if(Track&&Out.bAssisted&&FindContact(*Follow,true)&&Follow->Time<Out.Time)*Follow=FLSSteelImpact{};
        }
        if(Track)B.Motion.append(Measure(1.));
    }
}

// Called from the player's chronological hit loop, never the forecast loop.
bool ULSArmedEnemies::CommitPlayerSteel(ACharacter* Player,FLSSteelImpact& Hit,double PlayerPhase,uint64 Swing)
{
    namespace ci=larpsouls::initiative;
    const auto Bot=Hit.Bot.Pin();
    if(!Bot||!IsValid(Player)||Hit.Time<0.||Hit.Time>1.)return false;
    auto& B=*Bot;
    auto* Enemy=B.Pawn.Get();
    auto* Bridge=GetWorld()->GetSubsystem<ULSArenaBridge>();
    if(!Enemy||!Bridge)return false;
    const auto O=ULSOptionsLibrary::LoadOptions();
    const int32 Debug=LSArmed::ClashDebug.GetValueOnGameThread();
    if(!Hit.Attacking||!SoftSteelDeflection()||!O.bClashInitiative||Hit.bAssisted||Hit.BacktrackMs>0.)
    {
        const bool Accepted=CommitSteel(Player,Hit,PlayerPhase,!Hit.bRebound);
        if(Accepted&&Debug>=3&&Hit.Attacking)
            UE_LOG(LogLSArmed,Log,TEXT("LSClashSkip swing=%llu enemy=%s enabled=%d bindMode=%d margin=%d rewindMs=%.2f"),
                static_cast<unsigned long long>(Swing),*Enemy->GetName(),int32(O.bClashInitiative),int32(!SoftSteelDeflection()),int32(Hit.bAssisted),Hit.BacktrackMs);
        return Accepted;
    }

    const ci::Action Key{Swing,Hit.Serial};
    const bool Live=Bridge->IsLiveSlash(Player,Swing)&&!Bridge->SlashAlreadyHit(Player,Enemy,Swing)&&
        B.Duel.running&&!B.Duel.spent&&B.Duel.serial==Hit.Serial&&B.Victim.Get()==Player&&
        B.Swing.IsValid()&&B.Graph.IsValid()&&B.Graph->Montage_IsPlaying(B.Swing.Get())&&B.SteelStop>1.;
    if(!B.ClashGate.accepts(Key,O.bClashInitiative,Live,Hit.bMeasured,Hit.bAssisted,Hit.BacktrackMs))return false;
    const ci::Rules Rules{O.ClashPlayerMass,O.ClashEnemyMass,O.ClashMomentum,O.ClashPhase,O.ClashDead,O.ClashRecoil,
        O.ClashFastMS*.001,O.ClashNeutralMS*.001,O.ClashSlowMS*.001};
    const auto D=ci::resolve({Hit.SpeedA,Hit.SpeedB,Hit.WindowSeconds},PlayerPhase,Hit.EnemyPhase,Rules);
    const TCHAR* Outcome=D.outcome==ci::Outcome::Player?TEXT("PLAYER"):D.outcome==ci::Outcome::Enemy?TEXT("ENEMY"):TEXT("MUTUAL");
    Hit.bInitiative=true;
    Hit.Label=TEXT("clash_initiative");
    Hit.RecoveryA=D.delayA;Hit.RecoveryB=D.delayB;
    Hit.Hold=float(FMath::Clamp(D.delayA-.16,.035,.18));
    Hit.EnemyHold=float(FMath::Clamp(D.delayB-.16,.035,.18));
    Hit.ShiftA=Hit.Normal*D.kickA;
    Hit.ShiftB=-Hit.Normal*D.kickB;
    if(!CommitSteel(Player,Hit,PlayerPhase,false))return false;
    B.ClashGate.last=Key;
    UE_LOG(LogLSArmed,Log,TEXT("LSClashV1 t=%.6f player=%s swing=%llu enemy=%s serial=%llu profile=%s windowMs=%.3f reliable=%d speedCMs=%.3f,%.3f mass=%.3f,%.3f phase=%.5f,%.5f score=%.5f,%.5f gap=%.5f dead=%.3f outcome=%s recoveryMs=%.1f,%.1f kickCM=%.2f,%.2f at=%.5f"),
        GetWorld()->GetTimeSeconds(),*Player->GetName(),static_cast<unsigned long long>(Swing),*Enemy->GetName(),static_cast<unsigned long long>(Hit.Serial),
        Hit.Tapered?TEXT("taper"):TEXT("rod"),Hit.WindowSeconds*1000.,int32(D.reliable),Hit.SpeedA,Hit.SpeedB,
        Rules.playerMass,Rules.enemyMass,PlayerPhase,Hit.EnemyPhase,D.a,D.b,D.a-D.b,Rules.dead,Outcome,
        D.delayA*1000.,D.delayB*1000.,D.kickA,D.kickB,Hit.Time);
    LSTraceEvent(GetWorld(),TEXT("clash_initiative"),Player,Enemy,Swing,PlayerPhase,D.a-D.b);
#if ENABLE_DRAW_DEBUG
    const float Life=FMath::Clamp(LSArmed::ClashDebugSeconds.GetValueOnGameThread(),.2f,8.f);
    const FColor Tint=D.outcome==ci::Outcome::Player?FColor::Cyan:D.outcome==ci::Outcome::Enemy?FColor::Orange:FColor::Yellow;
    if(Debug>=1&&GEngine)
    {
        GEngine->AddOnScreenDebugMessage(739501,Life,Tint,FString::Printf(
            TEXT("CLASH %s  |  YOU %.1f%%  %.0f cm/s  %.0f ms   vs   FOE %.1f%%  %.0f cm/s  %.0f ms%s"),
            Outcome,D.a*100.,Hit.SpeedA,D.delayA*1000.,D.b*100.,Hit.SpeedB,D.delayB*1000.,D.reliable?TEXT(""):TEXT("  [no speed]")));
    }
    if(Debug>=2)
    {
        auto* World=GetWorld();
        B.DebugAt=World->GetTimeSeconds();B.DebugA=D.delayA;B.DebugB=D.delayB;B.RecoveryOrigin=Hit.Point;
        DrawDebugLine(World,Hit.BladeA0,Hit.BladeA1,FColor::Cyan,false,Life,0,1.4f);
        DrawDebugLine(World,Hit.BladeB0,Hit.BladeB1,FColor::Orange,false,Life,0,1.4f);
        DrawDebugSphere(World,Hit.Point,3.f,12,Tint,false,Life,0,.8f);
        auto DrawKick=[&](const FTransform& Hand,const FVector& Delta,FColor Color)
        {
            if(!Delta.IsNearlyZero())DrawDebugDirectionalArrow(World,Hand.GetLocation(),Hand.GetLocation()+Delta,4.f,Color,false,Life,0,1.5f);
        };
        DrawKick(Hit.HandA,Hit.ShiftA,FColor::Cyan);
        DrawKick(Hit.HandB,Hit.ShiftB,FColor::Orange);
        DrawDebugString(World,Hit.Point+FVector(0,0,15),FString::Printf(TEXT("%s  %.1f / %.1f"),Outcome,D.a*100.,D.b*100.),nullptr,Tint,Life,true);
    }
#endif
    return true;
}

bool ULSArmedEnemies::CommitSteel(ACharacter* Player,const FLSSteelImpact& Hit,double PlayerPhase,bool bAllowBind)
{
    const auto Bot=Hit.Bot.Pin();
    if(!Bot||!IsValid(Player)||!Player->GetMesh())return false;
    auto& B=*Bot;
    auto* P=B.Pawn.Get();
    if(!B.Graph.IsValid()||!LSArmed::Alive(P,TEXT("BP_CombatEnemy_C"))||
       !P->GetMesh()||P->GetMesh()->GetAnimInstance()!=B.Graph.Get()||
       B.Duel.serial!=Hit.Serial||B.Duel.running!=Hit.Attacking)return false;
    if(bAllowBind&&SoftSteelDeflection())
    {
        auto* Bridge=GetWorld()->GetSubsystem<ULSArenaBridge>();
        const uint64 PlayerSwing=Bridge?Bridge->VisibleSlash(Player):0;
        if(B.DeflectSerial==B.Duel.serial&&B.DeflectPlayer.Get()==Player&&B.DeflectPlayerSwing==PlayerSwing)return false;
        B.PaidPress=-1.;
        B.DeflectSerial=B.Duel.serial;B.DeflectPlayer=Player;B.DeflectPlayerSwing=PlayerSwing;
        if(!Hit.Attacking){B.Reflex.cancel();B.Graph->SetDefenseVisualState(false,100.f);}
        LSTraceEvent(GetWorld(),TEXT("steel_deflect"),Player,P,Hit.Serial,PlayerPhase,Hit.BacktrackMs);
        UE_LOG(LogLSArmed,Log,TEXT("steel deflection %s serial=%llu rewind=%.1fms damage factor=.35"),
            *P->GetName(),static_cast<unsigned long long>(Hit.Serial),Hit.BacktrackMs);
        return true;
    }
    if(Hit.Attacking)B.SteelStop=Hit.Time;
    else
    {
        B.Reflex.cancel();
        B.Graph->SetDefenseVisualState(false,100.f);
    }
    const double Now=GetWorld()->GetTimeSeconds();
    B.SteelUntil=Now+Hit.Hold+.16;
    if(Hit.bInitiative)
    {
        B.InitiativeUntil=Now+Hit.RecoveryB;
        B.SteelUntil=B.InitiativeUntil;
    }
    // Only a measured mutual attack collision may enter the match.
    auto* Bridge=GetWorld()->GetSubsystem<ULSArenaBridge>();
    auto* PG=Cast<ULSSwordAnimInstance>(Player->GetMesh()->GetAnimInstance());
    auto* EG=B.Graph.Get();
    auto* Move=Player->GetCharacterMovement();
    const auto* Settings=GetDefault<ULSWeaponVisualSettings>();
    if(bAllowBind&&Hit.Attacking&&LSArmed::BindEnabled.GetValueOnGameThread()!=0&&!BladeBind&&Bridge&&PG&&EG&&Move&&
        Bridge->Sword&&Move->IsMovingOnGround()&&P->GetCharacterMovement()&&P->GetCharacterMovement()->IsMovingOnGround())
    {
        const float Seconds=FMath::Clamp(LSArmed::BindSeconds.GetValueOnGameThread(),.6f,2.f);
        const float Rate=FMath::Clamp(LSArmed::BindEnemyCPS.GetValueOnGameThread(),1.f,8.5f)+(B.bBoss?1.5f:0.f);
        const auto* PC=Cast<APlayerController>(Player->GetController());
        auto Match=MakeShared<FLSBladeBindState>();
        if(PC&&Match->Contest.start(Now,Seconds,Rate,B.Duel.serial,PC->IsInputKeyDown(EKeys::LeftMouseButton),
            FMath::Clamp(double(GetWorld()->GetDeltaSeconds()),0.,.075)))
        {
            PG->BeginSteelContact(Hit.HandA,Hit.Normal,Seconds+.12f,0.f,PlayerPhase,true);
            EG->BeginSteelContact(Hit.HandB,-Hit.Normal,Seconds+.12f,0.f,Hit.EnemyPhase,true);
            if(PG->IsSteelBindPoseActive()&&EG->IsSteelBindPoseActive())
            {
                Match->Bot=Bot;Match->Player=Player;Match->PlayerGraph=PG;Match->EnemyGraph=EG;
                Match->Escape.reset(LSArmed::BindMovementMask(PC));
                Match->PlayerStart=Player->GetActorLocation();Match->EnemyStart=P->GetActorLocation();
                Match->Normal=Hit.Normal;
                Match->Direction=(Match->EnemyStart-Match->PlayerStart).GetSafeNormal2D();
                Match->LocalA=FMath::Lerp(Settings->BladeBaseLocal,Settings->BladeTipLocal,FMath::Clamp(Hit.AlongA,0.,1.));
                Match->LocalB=FMath::Lerp(Settings->BladeBaseLocal,Settings->BladeTipLocal,FMath::Clamp(Hit.AlongB,0.,1.));
                Match->PreviousWalkSpeed=Move->MaxWalkSpeed;
                Move->StopMovementImmediately();Move->MaxWalkSpeed=0.f;
                if(B.AI.IsValid())B.AI->StopMovement();
                P->GetCharacterMovement()->StopMovementImmediately();
                B.SteelUntil=Now+Seconds+.16;
                BladeBind=Match;
                Bridge->OnBladeBindStarted();
                LSTraceEvent(GetWorld(),TEXT("bind_start"),Player,P,Hit.Serial,PlayerPhase,Seconds);
                UE_LOG(LogLSArmed,Log,TEXT("BladeBind start %s seconds=%.2f cadence=%.2f playerPhase=%.3f enemyPhase=%.3f"),
                    *P->GetName(),Seconds,Rate,PlayerPhase,Hit.EnemyPhase);
            }
        }
    }
    auto Respond=[&](ACharacter* Owner,const FTransform& Hand,const FVector& Shift,double Phase)
    {
        auto* Mesh=Owner->GetMesh();
        if(Mesh->GetBoneIndex(TEXT("hand_r"))==INDEX_NONE)return;
        if(auto* Anim=Cast<ULSSwordAnimInstance>(Mesh->GetAnimInstance()))
        {
            const bool MatchedPlan=GuardPlanEnemy.Get()==P&&GuardPlanSerial==Hit.Serial;
            const bool High=Owner==Player&&Phase<0.&&((MatchedPlan&&bGuardPlanHigh)||
                LSArmed::GuardFamily(B.Graph->SteelClip())==larpsouls::combat::adaptive_guard::GuardClipFamily::A);
            FTransform Visual;const FTransform* VisualPtr=nullptr;
            if(High&&Bridge&&Bridge->Sword&&MatchedPlan&&bGuardPlanHigh)
            {
                const FTransform Grip=Bridge->Sword->GetRelativeTransform()*Hand;
                const FVector Base=Grip.TransformPosition(Settings->BladeBaseLocal),Tip=Grip.TransformPosition(Settings->BladeTipLocal);
                const bool AlreadyHigh=Hand.GetLocation().Z>Mesh->GetSocketLocation(TEXT("upperarm_r")).Z+5.&&Tip.Z<Base.Z-10.;
                if(!AlreadyHigh)
                {
                    Visual=GuardPlanLocal*Mesh->GetComponentTransform();
                    if(!Visual.ContainsNaN())VisualPtr=&Visual;
                }
            }
            // Preserve the high virtual pose in the post-contact visual.
            // Measured collision remains the only gameplay authority.
            const float Hold=Hit.bInitiative&&Owner==P?Hit.EnemyHold:Hit.Hold;
            const float Recovery=Hit.bInitiative?float(Owner==P?Hit.RecoveryB:Hit.RecoveryA):0.f;
            Anim->BeginSteelContact(Hand,Shift.GetSafeNormal(),Hold,float(Shift.Size()),Phase,false,High,VisualPtr,Recovery);
        }
    };
    if(!BladeBind||BladeBind->Bot.Pin()!=Bot)
    {Respond(Player,Hit.HandA,Hit.ShiftA,PlayerPhase);Respond(P,Hit.HandB,Hit.ShiftB,Hit.EnemyPhase);}
    LSTraceEvent(GetWorld(),TEXT("steel_commit"),Player,P,Hit.Serial,PlayerPhase,Hit.Time);
    if(LSArmed::Clashes.GetValueOnGameThread()>=2)
    {
#if ENABLE_DRAW_DEBUG
        DrawDebugString(GetWorld(),Hit.Point,FString::Printf(TEXT("Edge  You %.0f  |  Enemy %.0f"),
            Hit.QualityA,Hit.QualityB),nullptr,FColor::Yellow,.65f,true);
#endif
        UE_LOG(LogLSArmed,Log,TEXT("steel %s vs %s t=%.4f hold=%.3f wrist cm=%.2f/%.2f tapered=%d zones=%d/%d quality=%.1f/%.1f"),
            Hit.Label,*P->GetName(),Hit.Time,Hit.Hold,Hit.ShiftA.Size(),Hit.ShiftB.Size(),
            int32(Hit.Tapered),Hit.ZoneA,Hit.ZoneB,Hit.QualityA,Hit.QualityB);
    }
    return true;
}


bool ULSArmedEnemies::SoftSteelDeflection() const
{return LSArmed::BindEnabled.GetValueOnGameThread()==0;}
float ULSArmedEnemies::OutgoingDeflectionScale(const ACharacter* Player,const AActor* Target,uint64 Swing) const
{
    if(!SoftSteelDeflection()||!Swing)return 1.f;
    for(const auto& Bot:Bots)
        if(Bot->Pawn.Get()==Target&&Bot->DeflectPlayer.Get()==Player&&Bot->DeflectPlayerSwing==Swing)return .35f;
    return 1.f;
}
bool ULSArmedEnemies::IsBladeBindActive(const ACharacter* Player) const
{
    return BladeBind&&Player&&BladeBind->Player.Get()==Player;
}
bool ULSArmedEnemies::ConsumeBladeBindEdge(ACharacter* Player,bool bDown)
{
    if(!IsBladeBindActive(Player))return false;
    BladeBind->Contest.edge(bDown,GetWorld()->GetTimeSeconds());
    return true; // both edges are consumed; never also trigger a slash
}
bool ULSArmedEnemies::PollBladeBindEscape(ACharacter* Player)
{
    if(!IsBladeBindActive(Player))return false;
    const auto* PC=Cast<APlayerController>(Player->GetController());
    if(PC&&BladeBind->Escape.update(LSArmed::BindMovementMask(PC)))
    {FinishBladeBind(true,true);return true;}
    return false;
}
bool ULSArmedEnemies::GetBladeBindStatus(const ACharacter* Player,int32& PlayerPresses,int32& EnemyPresses,float& Seconds) const
{
    if(!IsBladeBindActive(Player))return false;
    PlayerPresses=BladeBind->Contest.player;EnemyPresses=BladeBind->Contest.enemy;
    Seconds=float(BladeBind->Contest.remaining(GetWorld()->GetTimeSeconds()));
    return true;
}
void ULSArmedEnemies::CancelBladeBind(const ACharacter* Player)
{
    if(IsBladeBindActive(Player))FinishBladeBind(true);
}
void ULSArmedEnemies::AdvanceBladeBind(ACharacter* Player,double Now)
{
    if(!BladeBind)return;
    auto Match=BladeBind;const auto Bot=Match->Bot.Pin();auto* P=Bot?Bot->Pawn.Get():nullptr;
    auto* PG=Match->PlayerGraph.Get();auto* EG=Match->EnemyGraph.Get();
    auto* Bridge=GetWorld()->GetSubsystem<ULSArenaBridge>();
    if(!Player||Match->Player.Get()!=Player||!LSArmed::Alive(P,TEXT("BP_CombatEnemy_C"))||!PG||!EG||!Bridge||!Bridge->Sword||
        !Player->GetMesh()||!P->GetMesh()||!Bot->Sword.IsValid()||
        Player->GetMesh()->GetAnimInstance()!=PG||P->GetMesh()->GetAnimInstance()!=EG||
        !Player->GetCharacterMovement()||!P->GetCharacterMovement()||
        !Player->GetCharacterMovement()->IsMovingOnGround()||!P->GetCharacterMovement()->IsMovingOnGround()||
        Player->GetMesh()->IsAnySimulatingPhysics()||P->GetMesh()->IsAnySimulatingPhysics()||
        !PG->IsSteelBindPoseActive()||!EG->IsSteelBindPoseActive()||
        FVector::DistSquared(Player->GetActorLocation(),Match->PlayerStart)>225.||
        FVector::DistSquared(P->GetActorLocation(),Match->EnemyStart)>225.)
    {FinishBladeBind(true);return;}
    if(PollBladeBindEscape(Player))return;
    Match->Contest.update(Now);
    if(Match->Contest.result!=larpsouls::combat::bind::Result::Running)
    {FinishBladeBind(false);return;}
    const double Age=Now-Match->Contest.start_at;
    const FVector Offset=Match->Direction*(3.*Match->Contest.pressure())+FVector::UpVector*(.45*FMath::Sin(Age*19.));
    PG->SetSteelBindOffset(Offset);EG->SetSteelBindOffset(Offset);
    // Neither weapon is teleported. Cancel a visibly separated or obstructed bind.
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    const FTransform GripA=Bridge->Sword->GetRelativeTransform()*Player->GetMesh()->GetSocketTransform(S->HandSocket,RTS_World);
    const FTransform GripB=LSArmed::Grip(*Bot,S);
    const FVector A=GripA.TransformPosition(Match->LocalA),B=GripB.TransformPosition(Match->LocalB);
    const bool Clear=LSArmed::Clear(GetWorld(),P,Player,Player->GetActorLocation(),A)&&
        LSArmed::Clear(GetWorld(),P,Player,P->GetActorLocation(),B);
    if(Age>.12&&(!Clear||FVector::DistSquared(A,B)>144.))
    {
        if(Match->BadSince<0.)Match->BadSince=Now;
        else if(Now-Match->BadSince>.12)
        {UE_LOG(LogLSArmed,Warning,TEXT("BladeBind separated (%.2fcm or obstruction); cancelling"),FVector::Dist(A,B));FinishBladeBind(true);}
    }
    else Match->BadSince=-1.;
}
void ULSArmedEnemies::FinishBladeBind(bool bCancelled,bool bEscaped)
{
    if(!BladeBind)return;
    auto Match=MoveTemp(BladeBind);
    if(bCancelled)Match->Contest.cancel();
    using Result=larpsouls::combat::bind::Result;
    const bool PlayerWon=!bCancelled&&Match->Contest.result==Result::Player;
    const bool PlayerLost=!bCancelled&&Match->Contest.result==Result::Enemy;
    const double Now=GetWorld()?GetWorld()->GetTimeSeconds():0.;
    auto* Player=Match->Player.Get();
    if(Player&&Player->GetCharacterMovement()&&FMath::IsNearlyZero(Player->GetCharacterMovement()->MaxWalkSpeed))
        Player->GetCharacterMovement()->MaxWalkSpeed=Match->PreviousWalkSpeed;
    if(auto* PG=Match->PlayerGraph.Get())
    {
        if(bCancelled&&!bEscaped)PG->CancelSteelContact();
        else PG->EndSteelBind(Match->Normal,PlayerLost?8.f:3.f);
    }
    if(auto* EG=Match->EnemyGraph.Get())
    {
        if(bCancelled&&!bEscaped)EG->CancelSteelContact();
        else EG->EndSteelBind(-Match->Normal,PlayerWon?8.f:3.f);
    }
    if(const auto Bot=Match->Bot.Pin())
    {
        Bot->SteelUntil=Now+(bEscaped?.35:PlayerWon?.75:.16);
        LSTraceEvent(GetWorld(),bEscaped?TEXT("bind_escape"):bCancelled?TEXT("bind_cancel"):PlayerWon?TEXT("bind_win"):PlayerLost?TEXT("bind_loss"):TEXT("bind_draw"),
            Player,Bot->Pawn.Get(),Bot->Duel.serial,-1.,Match->Contest.player-Match->Contest.enemy);
        if(PlayerWon)
        {
            Bot->Duel.ready_at=FMath::Max(Bot->Duel.ready_at,Now+.75);
            Bot->Duel.stunned=true;
            if(HitReactions&&LSArmed::Alive(Bot->Pawn.Get(),TEXT("BP_CombatEnemy_C")))
                HitReactions->BeginParry(Bot->Pawn.Get(),Now,600);
        }
    }
    if(GetWorld())if(auto* Bridge=GetWorld()->GetSubsystem<ULSArenaBridge>())
    {
        Bridge->OnBladeBindEnded(Match->Contest.player,Match->Contest.enemy,PlayerLost,bCancelled);
        if(bEscaped)Bridge->Hint(TEXT("BLADE LOCK | Disengaged"),FColor::Cyan);
    }
    UE_LOG(LogLSArmed,Log,TEXT("BladeBind end result=%s player=%d enemy=%d"),
        bEscaped?TEXT("disengaged"):bCancelled?TEXT("cancelled"):PlayerWon?TEXT("player"):PlayerLost?TEXT("enemy"):TEXT("draw"),
        Match->Contest.player,Match->Contest.enemy);
}


void ULSArmedEnemies::ClearPlayerGuard()
{
    if(auto* P=GuardTrackPlayer.Get())if(auto* Mesh=P->GetMesh())
        if(auto* G=Cast<ULSSwordAnimInstance>(Mesh->GetAnimInstance()))G->ClearAdaptiveGuardTarget();
    GuardTrackPlayer.Reset();GuardGripHistory.Reset();GuardPlanEnemy.Reset();GuardPlanSerial=0;bGuardPlanHigh=false;NextGuardPlanAt=-1.;PreviousGuardAt=-1.;LastGuardPoseTrace=LastGuardPlanTrace=-100.;
}

TSharedPtr<FLSArmedBot> ULSArmedEnemies::FindCommittedAttacker(ACharacter* Player) const
{
    namespace ag=larpsouls::combat::adaptive_guard;
    auto* World=GetWorld();
    if(!World||!Player)return {};
    // Nearest living, visible, committed attacker in the existing front cone.
    const FVector Forward=FRotator(0,Player->GetControlRotation().Yaw,0).Vector();
    ag::Threat Best{};TSharedPtr<FLSArmedBot> Selected;
    for(const auto& Bot:Bots)
    {
        auto& B=*Bot;auto* Enemy=B.Pawn.Get();auto* M=B.Swing.Get();
        if(!LSArmed::Alive(Enemy,TEXT("BP_CombatEnemy_C"))||!Enemy->GetMesh()||!B.Graph.IsValid()||
           !B.Sword.IsValid()||!M||M->GetPlayLength()<=0.||!B.Duel.running||B.Duel.spent||
           B.Victim.Get()!=Player||!B.Graph->Montage_IsPlaying(M)||!Enemy->GetCharacterMovement()||
           !Enemy->GetCharacterMovement()->IsMovingOnGround()||Enemy->GetMesh()->IsAnySimulatingPhysics())continue;
        const FVector Dir=Enemy->GetActorLocation()-Player->GetActorLocation();
        const double Phase=B.Graph->Montage_GetPosition(M)/M->GetPlayLength();
        if(!FMath::IsFinite(Phase)||Phase<0.||Phase>B.Duel.close)continue;
        const double D2=Dir.SizeSquared();
        const bool Facing=FVector::DotProduct(Forward,Dir.GetSafeNormal2D())>=.3420201433;
        if(D2>240.*240.||!Facing)continue;
        const ag::Threat Candidate{std::uint64_t(Enemy->GetUniqueID()),D2,true,
            LSArmed::Clear(World,Enemy,Player,Player->GetActorLocation(),Enemy->GetActorLocation()),Facing};
        if(ag::better(Candidate,Best,240.*240.)){Best=Candidate;Selected=Bot;}
    }
    return Selected;
}

int32 ULSArmedEnemies::PredictedOpeningSlash(ACharacter* Player,ACharacter*& OutEnemy,uint64& OutSerial) const
{
    OutEnemy=nullptr;OutSerial=0;
    if(!GLSPredictOpeningSlash.GetValueOnGameThread())return -1;
    const auto Selected=FindCommittedAttacker(Player);
    if(!Selected||!Selected->Graph.IsValid())return -1;
    const auto* Graph=Selected->Graph.Get();
    const auto* Clip=Graph->SteelClip();
    if(!Clip||!Graph->IsAuthored())return -1;
    int32 Side=-1;
    if(Clip==Graph->AttackClip(false,false))Side=0;
    else if(Graph->HasAlternateAttack()&&Clip==Graph->AttackClip(false,true))Side=1;
    // A charged/medium clip has no A/B equivalent: don't invent one.
    if(Side>=0){OutEnemy=Selected->Pawn.Get();OutSerial=Selected->Duel.serial;}
    return Side;
}

void ULSArmedEnemies::PreparePlayerGuard(ACharacter* Player,float DeltaSeconds)
{
    namespace ag=larpsouls::combat::adaptive_guard;
    namespace c=larpsouls::contact;
    for(const auto& Bot:Bots){Bot->PlayerGuardHit=Bot->FollowThrough=FLSSteelImpact{};Bot->PlayerGuardAt=-1.;}
    auto* World=GetWorld();
    auto* Bridge=World?World->GetSubsystem<ULSArenaBridge>():nullptr;
    auto* Mesh=Player?Player->GetMesh():nullptr;
    auto* Graph=Mesh?Cast<ULSSwordAnimInstance>(Mesh->GetAnimInstance()):nullptr;
    if(!World||!Player||!Bridge||!Bridge->Sword||!Graph||!Bridge->IsAdaptiveGuardActive(Player)||
       !Player->GetCharacterMovement()||!Player->GetCharacterMovement()->IsMovingOnGround())
    {ClearPlayerGuard();return;}
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    if(S->HandSocket!=TEXT("hand_r")){ClearPlayerGuard();return;}
    const double Now=World->GetTimeSeconds();
    const FTransform Hand=Mesh->GetSocketTransform(S->HandSocket,RTS_World);
    const FTransform Current=Bridge->Sword->GetRelativeTransform()*Hand;
    if(Current.ContainsNaN()||Hand.ContainsNaN()){ClearPlayerGuard();return;}
    const bool Same=GuardTrackPlayer.Get()==Player&&PreviousGuardAt>=0.;
    const FTransform Last=Same?PreviousPlayerGuardGrip:Current;
    double Dt=Now-PreviousGuardAt;
    if(GuardTrackPlayer.Get()!=Player)ClearPlayerGuard();
    GuardTrackPlayer=Player;PreviousPlayerGuardGrip=Current;PreviousGuardAt=Now;
    if(GuardGripHistory.IsEmpty()||Now-GuardGripHistory.Last().At>=.018)GuardGripHistory.Add({Current,Now,0.,0});
    while(GuardGripHistory.Num()>1&&(GuardGripHistory.Num()>32||Now-GuardGripHistory[0].At>.205))GuardGripHistory.RemoveAt(0);
    LSTracePose(Player,TEXT("player_guard"),nullptr,0,0.,Current,Current.TransformPosition(S->BladeBaseLocal),Current.TransformPosition(S->BladeTipLocal),LastGuardPoseTrace);

    const auto Selected=FindCommittedAttacker(Player);
    if(!Selected){GuardPlanEnemy.Reset();GuardPlanSerial=0;bGuardPlanHigh=false;Graph->ClearAdaptiveGuardTarget();return;}
    auto& B=*Selected;auto* Enemy=B.Pawn.Get();auto* M=B.Swing.Get();
    const double Phase=B.Graph->Montage_GetPosition(M)/M->GetPlayLength();
    const FTransform EnemyCurrent=LSArmed::Grip(B,S);
    if(!FMath::IsFinite(Phase)||Phase<0.||Phase>1.||EnemyCurrent.ContainsNaN())
    {Graph->ClearAdaptiveGuardTarget();return;}
    const auto V=[](const FVector& P){return c::V{P.X,P.Y,P.Z};};
    const auto UE=[](c::V P){return FVector(P.x,P.y,P.z);};
    const bool Latch=GLSGuardPlanLatch.GetValueOnGameThread()!=0;
    const bool SamePlan=Latch&&GuardPlanEnemy.Get()==Enemy&&GuardPlanSerial==B.Duel.serial;
    const auto* IncomingClip=B.Graph->SteelClip();
    const auto Family=LSArmed::GuardFamily(IncomingClip);
    const bool IsA=Family==ag::GuardClipFamily::A||(IncomingClip&&B.Graph->IsAuthored()&&IncomingClip==B.Graph->AttackClip(false,false));
    const bool IsB=Family==ag::GuardClipFamily::B||(IncomingClip&&B.Graph->HasAlternateAttack()&&IncomingClip==B.Graph->AttackClip(false,true));
    const bool KnownHigh=ag::prefer_high_guard(IsA,IsB,0.,0.);
    if(SamePlan)
    {
        // Reapply the same component-space target while the source action is live.
        const FTransform Target=GuardPlanLocal*Mesh->GetComponentTransform();
        if(LSArmed::Clear(World,Enemy,Player,Player->GetActorLocation(),Target.GetLocation()))
            Graph->SetAdaptiveGuardTarget(Target,DeltaSeconds);
        else Graph->ClearAdaptiveGuardTarget();
    }
    else if(!Latch||ag::begin_guard_plan(SamePlan,KnownHigh&&(!GuardPlanEnemy.IsValid()||GuardPlanEnemy.Get()==Enemy),Now,NextGuardPlanAt))
    {
    NextGuardPlanAt=Now+.075;
    GuardPlanEnemy.Reset();GuardPlanSerial=0;bGuardPlanHigh=false;
    FTransform ReferenceHand=Hand;
    if(Latch&&Graph->GetGuardReferenceHand(ReferenceHand)&&
       (FVector::Dist(ReferenceHand.GetLocation(),Hand.GetLocation())>45.||ReferenceHand.GetRotation().AngularDistance(Hand.GetRotation())>FMath::DegreesToRadians(90.)))ReferenceHand=Hand;
    const FTransform ReferenceGrip=Bridge->Sword->GetRelativeTransform()*ReferenceHand;
    const FVector Base=ReferenceGrip.TransformPosition(S->BladeBaseLocal),Tip=ReferenceGrip.TransformPosition(S->BladeTipLocal);

    // Non-authoritative animation forecast from the current authored grip.
    // Choose a reachable future contact station, then guide the existing arm IK.
    FLSBladeArc Future(EnemyCurrent,EnemyCurrent);
    const auto Tuning=ag::pose_tuning(GLSGuardPoseResponsive.GetValueOnGameThread()!=0);
    const auto GuardClock=LSPhaseClock(B.bRetimeNormal,B.Duel.open,B.Duel.close);
    const double Horizon=GuardClock.horizon(Phase,B.ActiveDuration,B.Duel.close,Tuning.horizon);
    const double ForecastEnd=GuardClock.advance(Phase,Horizon,B.ActiveDuration);
    const double ForecastOpen=FMath::Max(Phase,B.Duel.open-.025);
    const bool Forecast=Horizon>.01&&Future.Forecast(IncomingClip,B.Sword->GetRelativeTransform(),
        Phase,ForecastEnd,Enemy->GetVelocity()*Horizon,GuardClock);
    // For other authored clips, only a clearly left-originating avatar
    // animation earns the high silhouette; the known B remains unchanged.
    const FVector Right=FRotationMatrix(FRotator(0.,Player->GetControlRotation().Yaw,0.)).GetUnitAxis(EAxis::Y);
    const FVector InitialTip=EnemyCurrent.TransformPosition(S->BladeTipLocal);
    const double FirstFraction=Forecast&&Horizon>.001?FMath::Clamp((GuardClock.time(ForecastOpen)-GuardClock.time(Phase))*B.ActiveDuration/Horizon,0.,1.):0.;
    const FVector StartTip=Forecast?Future.At(FirstFraction).TransformPosition(S->BladeTipLocal)-Enemy->GetVelocity()*(Horizon*FirstFraction):InitialTip;
    const FVector FutureTip=Forecast?Future.At(1.).TransformPosition(S->BladeTipLocal)-Enemy->GetVelocity()*Horizon:InitialTip;
    const double LeftStart=FVector::DotProduct(StartTip-Player->GetActorLocation(),Right),TravelRight=FVector::DotProduct(FutureTip-StartTip,Right);
    const bool High=ag::prefer_high_guard(IsA,IsB,LeftStart,TravelRight);
    double BestGap=1.e20;c::Pair Pair;FVector EnemyAxis=FVector::ZeroVector;
    const int32 Count=Forecast?8:1;
    for(int32 I=0;I<=Count;++I)
    {
        const double PredictedPhase=Forecast?GuardClock.advance(Phase,Horizon*double(I)/Count,B.ActiveDuration):Phase;
        if(PredictedPhase<ForecastOpen)continue; // don't latch onto the wind-up
        const auto Pose=Forecast?Future.At(double(I)/Count):EnemyCurrent;
        const FVector A=Pose.TransformPosition(S->BladeBaseLocal),Z=Pose.TransformPosition(S->BladeTipLocal);
        const auto P=c::segments(V(Base),V(Tip),V(A),V(Z));
        const double D=(P.a-P.b).length();
        if(D<BestGap){BestGap=D;Pair=P;EnemyAxis=(Z-A).GetSafeNormal();}
    }

    // Do not wait for the forecast to enter the active interval before
    // raising the known high guard. This is presentation only.
    if(High&&EnemyAxis.IsNearlyZero())
    {
        const FVector EBase=EnemyCurrent.TransformPosition(S->BladeBaseLocal),ETip=InitialTip;
        Pair=c::segments(V(Base),V(Tip),V(EBase),V(ETip));BestGap=(Pair.a-Pair.b).length();
        EnemyAxis=(ETip-EBase).GetSafeNormal();
    }
    if((BestGap<=Tuning.gap||High)&&!EnemyAxis.IsNearlyZero())
    {
        const FVector CurrentDir=(Tip-Base).GetSafeNormal();
        const FVector Desired=(CurrentDir-EnemyAxis*FVector::DotProduct(CurrentDir,EnemyAxis)).GetSafeNormal();
        FQuat Turn=Desired.IsNearlyZero()?FQuat::Identity:FQuat::FindBetweenNormals(CurrentDir,Desired).GetNormalized();
        const double Angle=Turn.AngularDistance(FQuat::Identity);
        if(Angle>FMath::DegreesToRadians(Tuning.turn))
            Turn=FQuat::Slerp(FQuat::Identity,Turn,FMath::DegreesToRadians(Tuning.turn)/Angle).GetNormalized();
        const FVector AdjustedStation=ReferenceHand.GetLocation()+Turn.RotateVector(UE(Pair.a)-ReferenceHand.GetLocation());
        const FVector Shift=UE(ag::limited_offset(V(UE(Pair.b)-AdjustedStation),Tuning.shift));
        FTransform Target((Turn*ReferenceHand.GetRotation()).GetNormalized(),ReferenceHand.GetLocation()+Shift,ReferenceHand.GetScale3D());
        TArray<FLSGuardPoseCandidate> Search;FTransform Fallback=Target;
        const double First=FirstFraction;
        // For high A, build and use the high target before the generic
        // target's clearance test. Previously the generic target could
        // suppress the entire high pose, even though the high one was clear.
        if(High&&Latch&&LSArmed::BuildGuardSearch(Player,Graph,Bridge->Sword->GetRelativeTransform(),Future,First,S,Search,Fallback,true))
            Target=Fallback;
        if(LSArmed::Clear(World,Enemy,Player,Player->GetActorLocation(),Target.GetLocation()))
        {
            if(Latch)
            {
                if(!High)LSArmed::BuildGuardSearch(Player,Graph,Bridge->Sword->GetRelativeTransform(),Future,First,S,Search,Fallback,false);
                Graph->SetGuardPoseCandidates(Search,Bridge->Sword->GetRelativeTransform());
                GuardPlanEnemy=Enemy;GuardPlanSerial=B.Duel.serial;bGuardPlanHigh=High&&!Search.IsEmpty();
                GuardPlanLocal=Target.GetRelativeTransform(Mesh->GetComponentTransform());
                UE_LOG(LogLSArmed,Log,TEXT("guard plan latched %s action=%llu high=%d forecast=%d candidates=%d phase=%.3f clip=%s leftStart=%.1f travelRight=%.1f"),*Enemy->GetName(),
                    static_cast<unsigned long long>(B.Duel.serial),int32(High),int32(Forecast),Search.Num(),Phase,
                    IncomingClip?*IncomingClip->GetName():TEXT("none"),LeftStart,TravelRight);
            }
            Graph->SetAdaptiveGuardTarget(Target,DeltaSeconds);
            LSTraceGuardPlan(Player,Enemy,Phase,Hand,Target,BestGap,Forecast,B.Duel.serial,LastGuardPlanTrace);
#if ENABLE_DRAW_DEBUG
            if(LSArmed::Clashes.GetValueOnGameThread()>=3)
                DrawDebugSphere(World,UE(Pair.b),2.3f,8,FColor::Blue,false,0.f);
#endif
        }
        else Graph->ClearAdaptiveGuardTarget();
    }
    else Graph->ClearAdaptiveGuardTarget();
    }

    // Confirmation uses two measured world blade trajectories only. A forecast
    // never awards parry, damage reduction, bind, or hit suppression.
    const bool Paid=B.DeflectSerial==B.Duel.serial&&B.DeflectPlayer.Get()==Player;
    const bool Smart=GLSSteelAI.GetValueOnGameThread()!=0&&SoftSteelDeflection();
    if(Paid&&(!Smart||B.PaidPress<0.||!FMath::IsNearlyEqual(B.PaidPress,Bridge->GuardPressAt(Player),1.e-5)))return;
    if(GLSAnimationTrace.GetValueOnGameThread()>=2)
    {
        const auto Gap=c::segments(V(Current.TransformPosition(S->BladeBaseLocal)),V(Current.TransformPosition(S->BladeTipLocal)),V(EnemyCurrent.TransformPosition(S->BladeBaseLocal)),V(EnemyCurrent.TransformPosition(S->BladeTipLocal)));
        UE_LOG(LogLSArmed,Log,TEXT("guard diagnostic serial=%llu phase=%.4f active=[%.3f,%.3f] actual gap=%.2fcm plan=%d"),static_cast<unsigned long long>(B.Duel.serial),Phase,B.Duel.open,B.Duel.close,(Gap.a-Gap.b).length(),int32(GuardPlanEnemy.Get()==Enemy));
    }
    const double PressAt=Bridge->GuardPressAt(Player);
    if(!Same)
    {
        // A fresh RMB may intercept in its very first evaluated frame; use
        // the actual current guard pose, never synthesize a pre-press path.
        if(Bridge->TimedParryRadius(Player,Now,GLSGuardAssistRadius.GetValueOnGameThread())<=GLSGuardAssistRadius.GetValueOnGameThread())return;
        Dt=Now-B.SampleTime;
    }
    if(!(Dt>0.&&Dt<=.125)||FMath::Abs((Now-B.SampleTime)-Dt)>.0001||Phase<=B.Duel.previous)return;
    // Forecast may still raise the guard early, but the incoming attack
    // must reach its authored active interval before any guard can pay off.
    const auto Span=LSArmed::blade::clip(B.Duel.previous,Phase,B.Duel.open,B.Duel.close);
    if(!Span)return;
    FLSBladeArc PlayerArc(Last,Current),EnemyArc(B.LastGrip,EnemyCurrent);
    if(S->HandSocket==TEXT("hand_r"))EnemyArc.Refine(B.Graph->SteelClip(),B.Sword->GetRelativeTransform(),B.Duel.previous,Phase);
    if(!LSArmed::blade::continuous(Dt,FVector::Dist(B.LastBody,Enemy->GetActorLocation()),EnemyArc.MaxAngle())||
       PlayerArc.MaxAngle()>2.094396||FVector::Dist(Last.GetLocation(),Current.GetLocation())>200.)return;
    auto Rod=[&](const FTransform& A,const FTransform& Z,c::Rod& Out)
    {
        if(A.ContainsNaN()||Z.ContainsNaN()||!A.GetScale3D().Equals(Z.GetScale3D()))return false;
        FQuat Q=(Z.GetRotation()*A.GetRotation().Inverse()).GetNormalized();
        if(Q.W<0.)Q=Q*(-1.);
        FVector Axis;double Angle;Q.ToAxisAndAngle(Axis,Angle);
        if(Angle>2.094396)return false;
        if(Angle<1.e-7){Axis=FVector::UpVector;Angle=0.;}
        Out={{V(A.GetLocation()),V(Z.GetLocation()-A.GetLocation()),V(Axis.GetSafeNormal()),Angle},
             V(A.TransformPosition(S->BladeBaseLocal)),V(A.TransformPosition(S->BladeTipLocal)),1.15};
        return true;
    };
    const bool Taper=LSArmed::Taper.GetValueOnGameThread()!=0&&
        S->SwordMesh.ToSoftObjectPath().GetAssetName()==TEXT("LS_TestSword")&&
        S->BladeBaseLocal.Equals(FVector(0,0,13))&&S->BladeTipLocal.Equals(FVector(0,0,90));
    const int32 N=FMath::Max(PlayerArc.N,EnemyArc.N);
    for(int32 I=0;I<N;++I)
    {
        // Never count collision before RMB was pressed, even with an expanded volume.
        const double PressFraction=PressAt>=0.?FMath::Clamp((PressAt-(Now-Dt))/Dt,0.,1.):1.;
        const double Lo=FMath::Max3(0.,Span->begin*N-I,PressFraction*N-I),Hi=FMath::Min(1.,Span->end*N-I);
        if(Lo>Hi||(Same&&Lo==Hi))continue;
        const FTransform A=PlayerArc.At(double(I)/N),Z=PlayerArc.At(double(I+1)/N);
        const FTransform X=EnemyArc.At(double(I)/N),Y=EnemyArc.At(double(I+1)/N);
        c::Rod RA,RB;if(!Rod(A,Z,RA)||!Rod(X,Y,RB))continue;
        const c::EdgeBlade EA{RA,V(A.GetRotation().GetAxisX()),A.GetScale3D().X},EB{RB,V(X.GetRotation().GetAxisX()),X.GetScale3D().X};
        const bool Profile=Taper&&EA.valid()&&EB.valid()&&A.GetScale3D().X>0.&&X.GetScale3D().X>0.&&
            A.GetScale3D().Equals(FVector(A.GetScale3D().X),.0001)&&X.GetScale3D().Equals(FVector(X.GetScale3D().X),.0001);
        const c::Query Q{Dt/N,Lo,Hi};
        const double Regular=GLSGuardAssistRadius.GetValueOnGameThread();
        const bool Strict=Paid||B.PlayerGuardHit.bMargin;
        const auto Result=Same?c::gameplaySteel(EA,EB,Q,Profile,Strict?0.:Regular):c::GameplaySteelHit{};
        if(Strict&&Result.hit.status!=c::Status::Impact)continue;
        auto H=Result.hit;
        if(Result.assisted)UE_LOG(LogLSArmed,Log,TEXT("guard measured tolerance contact %s"),*Enemy->GetName());
        bool TimedAssist=false;
        double AssistRadius=Regular;
        if(H.status!=c::Status::Impact)
        {
            // Use the smaller radius at the end of this subinterval. The
            // actual contact must still occur in the live fresh-press window.
            const double EndAt=Now-Dt*(1.-(I+Hi)/N);
            AssistRadius=Bridge->TimedParryRadius(Player,EndAt,Regular);
            if(AssistRadius>Regular+1e-6)
            {
                H=c::parryVolume(RA,RB,Q,AssistRadius);
                TimedAssist=H.status==c::Status::Impact;
                if(TimedAssist)
                    UE_LOG(LogLSArmed,Log,TEXT("timed parry virtual contact serial=%llu radius=%.2fcm"),static_cast<unsigned long long>(B.Duel.serial),AssistRadius);
            }
        }
        if(H.status!=c::Status::Impact||(!TimedAssist&&H.closing<=0.))continue;
        const double At=(I+H.time)/N;const FVector Contact=UE(H.point);
        const auto GA=PlayerArc.At(At),GB=EnemyArc.At(At);
        if(!LSArmed::Clear(World,Enemy,Player,Player->GetActorLocation(),GA.GetLocation())||
           !LSArmed::Clear(World,Enemy,Player,GA.GetLocation(),Contact)||
           !LSArmed::Clear(World,Enemy,Player,Enemy->GetActorLocation(),GB.GetLocation())||
           !LSArmed::Clear(World,Enemy,Player,GB.GetLocation(),Contact))continue;
        const bool Clean=Smart&&!TimedAssist&&!Result.assisted&&
            larpsouls::steel_assist::rebound(H,EA.axis(H.time),EB.axis(H.time));
        if(Strict&&!Clean)break;
        auto& Hit=B.PlayerGuardHit.bMargin?B.FollowThrough:B.PlayerGuardHit;
        Hit.bRebound=Clean;Hit.bMargin=Smart&&Result.assisted;
        Hit.Bot=Selected;Hit.Serial=B.Duel.serial;Hit.Attacking=true;Hit.Time=At;Hit.EnemyPhase=FMath::Lerp(B.Duel.previous,Phase,At);
        Hit.HandA=Hand.GetRelativeTransform(Current)*GA;
        Hit.HandB=Enemy->GetMesh()->GetSocketTransform(S->HandSocket,RTS_World).GetRelativeTransform(EnemyCurrent)*GB;
        Hit.Point=Contact;Hit.Normal=UE(H.normal);Hit.ShiftA=Hit.Normal*3.;Hit.ShiftB=-Hit.Normal*6.;Hit.Hold=.06f;
        Hit.AlongA=H.alongA;Hit.AlongB=H.alongB;Hit.Tapered=Profile&&!Result.assisted&&!TimedAssist;Hit.bTimedAssist=TimedAssist;Hit.Label=TimedAssist?TEXT("timed_parry_assist"):TEXT("player_guard");
        if(!Strict)B.PlayerGuardAt=Now-Dt*(1.-At);
        LSTraceEvent(World,TEXT("guard_measured_contact"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,At);
        if(TimedAssist)LSTraceEvent(World,TEXT("guard_timed_assist"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,AssistRadius);
        UE_LOG(LogLSArmed,Log,TEXT("adaptive guard measured steel %s t=%.3f phase=%.3f tapered=%d"),*Enemy->GetName(),At,Hit.EnemyPhase,int32(Hit.Tapered));
        if(!Hit.bMargin)break;
    }
    // Only current incoming motion versus a measured older guard pose from
    // the same uninterrupted RMB hold. No back-dated hits or prediction authority.
    const double Backtrack=SoftSteelDeflection()?ULSOptionsLibrary::LoadOptions().ExperimentalBacktrackMS:0.;
    if(!Paid&&Same&&B.PlayerGuardHit.Time>1.&&Backtrack>0.&&!B.Duel.spent)
    {
        double BestAt=2.,AgeUsed=0.;
        c::Hit BestHit;FTransform BestEnemy=EnemyCurrent;
        for(int32 J=GuardGripHistory.Num()-1;J>=0;--J)
        {
            const auto& Old=GuardGripHistory[J];const double Age=Now-Old.At;
            if(Age<=0.||Age>FMath::Clamp(Backtrack,0.,200.)/1000.||Old.Grip.ContainsNaN())continue;
            for(int32 I=0;I<EnemyArc.N;++I)
            {
                const double Lo=FMath::Max(Span->begin,double(I)/EnemyArc.N),Hi=FMath::Min(Span->end,double(I+1)/EnemyArc.N);
                if(Lo>=Hi)continue;
                const auto A=EnemyArc.At(Lo),Z=EnemyArc.At(Hi);c::Rod RA,RB;
                if(!Rod(Old.Grip,Old.Grip,RA)||!Rod(A,Z,RB))continue;
                RA.radius=RB.radius=FMath::Clamp(double(GLSGuardAssistRadius.GetValueOnGameThread()),1.15,8.);
                const auto Result=c::closingContact(c::sweep(RA,RB,{Dt*(Hi-Lo),0.,1.}));
                if(Result.status!=c::Status::Impact)continue;
                const double At=FMath::Lerp(Lo,Hi,Result.time);if(At>=BestAt)continue;
                const FVector Point=UE(Result.point);const auto GB=EnemyArc.At(At);
                if(!LSArmed::Clear(World,Enemy,Player,Player->GetActorLocation(),Old.Grip.GetLocation())||
                   !LSArmed::Clear(World,Enemy,Player,Old.Grip.GetLocation(),Point)||
                   !LSArmed::Clear(World,Enemy,Player,Enemy->GetActorLocation(),GB.GetLocation())||
                   !LSArmed::Clear(World,Enemy,Player,GB.GetLocation(),Point))continue;
                BestAt=At;BestHit=Result;AgeUsed=Age*1000.;BestEnemy=GB;
            }
        }
        if(BestAt<=1.)
        {
            auto& Hit=B.PlayerGuardHit;
            Hit.Bot=Selected;Hit.Serial=B.Duel.serial;Hit.Attacking=true;Hit.Time=BestAt;
            Hit.EnemyPhase=FMath::Lerp(B.Duel.previous,Phase,BestAt);Hit.BacktrackMs=AgeUsed;
            Hit.HandA=Hand;Hit.HandB=Enemy->GetMesh()->GetSocketTransform(S->HandSocket,RTS_World).GetRelativeTransform(EnemyCurrent)*BestEnemy;
            Hit.Point=UE(BestHit.point);Hit.Normal=UE(BestHit.normal);Hit.Hold=.045f;Hit.AlongA=BestHit.alongA;Hit.AlongB=BestHit.alongB;
            Hit.Label=TEXT("player_guard_rewind");B.PlayerGuardAt=Now-Dt*(1.-BestAt);
            LSTraceEvent(World,TEXT("guard_measured_rewind"),Player,Enemy,Hit.Serial,Hit.EnemyPhase,AgeUsed);
            UE_LOG(LogLSArmed,Log,TEXT("guard rewind measured %s age=%.1fms action=%llu"),*Enemy->GetName(),AgeUsed,static_cast<unsigned long long>(B.Duel.serial));
        }
    }
}
