#include "LSArmedEnemies.h"
#include "LSArenaBridge.h"
#include "LSSwordAnimInstance.h"
#include "LSWeaponVisualSettings.h"
#include "larpsouls/armed_enemy.hpp"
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
    double PathAt=0, SampleTime=0;
    FTransform LastGrip=FTransform::Identity;
    FVector LastBody=FVector::ZeroVector;
};

namespace LSArmed
{
using namespace larpsouls::enemy;
namespace blade = larpsouls::combat::blade;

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
    B.Duel.finish(R,Now,Perfect);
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
    if (auto* Sword=B.Sword.Get()) Sword->DestroyComponent();
    auto* P=B.Pawn.Get();
    if (!P) return;
    auto* Mesh=P->GetMesh();
    P->SetActorTickEnabled(B.OldPawnTick);
    P->bUseControllerRotationYaw=B.OldControllerYaw;
    if (auto* Move=P->GetCharacterMovement())
    {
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

void Sample(FLSArmedBot& B,ACharacter* Player,const FDamageCall& Call,const larpsouls::enemy::Rules& R,
            const ULSWeaponVisualSettings* S,double Now,float Damage)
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
    if (!FMath::IsFinite(T) || T<Prev || T>1) { Finish(B,R,Now,false); return; }
    const FTransform A=B.LastGrip, Z=Grip(B,S);
    const FVector Start=B.LastBody, End=Enemy->GetActorLocation();
    const double Elapsed=Now-B.SampleTime;
    B.LastGrip=Z; B.LastBody=End; B.SampleTime=Now; B.Duel.previous=T;
    const auto Span=blade::clip(Prev,T,B.Duel.open,B.Duel.close);
    if (!Span || B.Duel.spent || A.ContainsNaN() || Z.ContainsNaN() ||
        !blade::continuous(Elapsed,FVector::Dist(Start,End),A.GetRotation().AngularDistance(Z.GetRotation())) ||
        (T-Prev)*R.duration>.125) return;

    const auto PoseAt=[&](double U)
    {
        return FTransform(FQuat::Slerp(A.GetRotation(),Z.GetRotation(),U).GetNormalized(),
                          FMath::Lerp(A.GetLocation(),Z.GetLocation(),U),
                          FMath::Lerp(A.GetScale3D(),Z.GetScale3D(),U));
    };
    const FTransform First=PoseAt(Span->begin), Last=PoseAt(Span->end);
    const double Extent=FMath::Max(S->BladeBaseLocal.Size(),S->BladeTipLocal.Size());
    const double Travel=FVector::Dist(First.GetLocation(),Last.GetLocation())+Extent*(
        FMath::Max(First.GetScale3D().GetAbsMax(),Last.GetScale3D().GetAbsMax())*
        First.GetRotation().AngularDistance(Last.GetRotation())+
        (First.GetScale3D()-Last.GetScale3D()).GetAbsMax());
    const int Steps=blade::subdivisions(Travel,S->BladeSweepRadius);
    if (!Steps) return;
    auto* Bridge=W->GetSubsystem<ULSArenaBridge>();
    if (!Bridge || !Enemy->IsA(Call.Source->PropertyClass)) return;
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(LSArmedBlade),false,Enemy);
    Query.bFindInitialOverlaps=true;
    const auto Shape=FCollisionShape::MakeSphere(S->BladeSweepRadius);
    const auto Serial=B.Duel.serial;
    TArray<FHitResult> Hits;
    for (int I=0;I<=Steps;++I)
    {
        const double U=FMath::Lerp(Span->begin,Span->end,double(I)/Steps);
        const double SampleTime=FMath::Lerp(Prev,T,U);
        const FVector Body=FMath::Lerp(Start,End,U);
        const FTransform Pose=PoseAt(U);
        const FVector Base=Pose.TransformPosition(S->BladeBaseLocal);
        const FVector Tip=Pose.TransformPosition(S->BladeTipLocal);
        const double Distance=FVector::Dist(Body,Player->GetActorLocation());
        if (Distance>R.limit) continue;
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
            if (!B.Duel.accept(Serial,SampleTime,Distance,R.limit,true,true)) continue;
            const float Factor=Bridge->ResolveIncomingSword(Enemy,Player,Point);
            UE_LOG(LogLSArmed,Log,TEXT("%s strike %llu contact t=%.3f factor=%.2f"),
                *Enemy->GetName(),static_cast<unsigned long long>(Serial),SampleTime,Factor);
            if (Factor==0.f)
            {
                Finish(B,R,Now,true);
                return;
            }
            if (Factor>0.f && Factor<=1.f && IsValid(Player))
            {
                Call.Amount->SetFloatingPointPropertyValue(Call.Amount->ContainerPtrToValuePtr<void>(Addr),Damage*Factor);
                Player->ProcessEvent(Call.Fn,Addr);
            }
            return;
        }
    }
}

void Think(FLSArmedBot& B,ACharacter* Player,const FDamageCall& Call,const larpsouls::enemy::Rules& R,
           const ULSWeaponVisualSettings* S,double Now,float Dt,float Damage)
{
    auto* P=B.Pawn.Get();
    auto* AI=B.AI.Get();
    auto* Graph=B.Graph.Get();
    auto* W=P->GetWorld();
    if (!Player || !P->GetCharacterMovement()->IsMovingOnGround() ||
        B.Brain->IsRunning())
    {
        if (B.Brain->IsRunning()) B.Brain->StopLogic(TEXT("LSArmed exclusive control"));
        AI->StopMovement();
        Finish(B,R,Now,false);
        return;
    }
    if (B.Duel.running)
    {
        Sample(B,Player,Call,R,S,Now,Damage);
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
    const bool Alt=(B.Duel.serial%2)!=0 && Graph->HasAlternateAttack() &&
        S->AuthoredNormalAlternate.StartsWith(TEXT("GS_"));
    auto* Clip=Graph->AttackClip(false,Alt);
    const double Open=Alt?S->AuthoredAlternateOpen:S->AuthoredNormalOpen;
    const double Close=Alt?S->AuthoredAlternateClose:S->AuthoredNormalClose;
    if (!Clip || !(Open>0 && Open<Close && Close<1)) return;
    auto* M=Graph->PlaySlotAnimationAsDynamicMontage(Clip,ULSSwordAnimInstance::SwordSlot,
        .04f,.08f,float(Clip->GetPlayLength()/R.duration),1,0.f,0.f);
    if (!M) return;
    if (!B.Duel.begin(Now,Open,Close)) { Graph->Montage_Stop(.04f,M); return; }
    B.Swing=M; B.Victim=Player;
    B.LastGrip=Grip(B,S); B.LastBody=P->GetActorLocation(); B.SampleTime=Now;
    Graph->SetCombatVisualState(false,false,true);
    UE_LOG(LogLSArmed,Log,TEXT("%s strike %llu %s windup %.3f sec"),
        *P->GetName(),static_cast<unsigned long long>(B.Duel.serial),*Clip->GetName(),Open*R.duration);
}
} // namespace LSArmed

bool ULSArmedEnemies::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type==EWorldType::Game || Type==EWorldType::PIE;
}

void ULSArmedEnemies::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (bEnabled)
        TickHandle=FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&ULSArmedEnemies::AfterActors);
}

void ULSArmedEnemies::Deinitialize()
{
    if (TickHandle.IsValid()) FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
    for (const auto& B:Bots)
        LSArmed::Release(*B,LSArmed::Alive(B->Pawn.Get(),TEXT("BP_CombatEnemy_C")));
    Bots.Reset();
    Super::Deinitialize();
}

void ULSArmedEnemies::AfterActors(UWorld* World,ELevelTick TickType,float DeltaSeconds)
{
    if (World!=GetWorld() || !World || World->GetNetMode()!=NM_Standalone ||
        TickType!=LEVELTICK_All || DeltaSeconds<=0.f || !World->HasBegunPlay()) return;
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    const larpsouls::enemy::Rules R{PursuitCm,CommitCm,ContactLimitCm,CrowdCm,FacingCos,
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
            if (auto Bot=LSArmed::Claim(Candidate,S)) Bots.Add(Bot);
            else if (!bWarned)
            {
                bWarned=true;
                UE_LOG(LogLSArmed,Warning,TEXT("Stock enemy retained: check idle AI brain, montage, hand socket and authored local assets"));
            }
        }
    }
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
        // Recheck the target after each synchronous Blueprint damage callback.
        const bool Live=Eligible && LSArmed::Alive(Player,TEXT("BP_CombatCharacter_C"));
        LSArmed::Think(B,Live?Player:nullptr,Call,R,S,Now,DeltaSeconds,Damage);
    }
}
