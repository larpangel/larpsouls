#include "LSArenaBridge.h"
#include "LSSwordAnimInstance.h"
#include "LSWeaponVisualSettings.h"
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
void Hint(const FString& Text,FColor Color=FColor::Silver)
{
    if(GEngine)GEngine->AddOnScreenDebugMessage(0x4C530001,1.5f,Color,Text);
    UE_LOG(LogTemp,Log,TEXT("LSArena: %s"),*Text);
}
struct FMouseEdge { bool bLeft,bDown; };
struct FTrailSample { FVector Base,Tip; float Age; bool bSkill; };
}
struct FLSArenaRuntime
{
    SprintPreference Sprint;
    LockTracker Lock;
    TWeakObjectPtr<ACharacter> Target;
    TArray<FMouseEdge> Mouse;
    float BaseSpeed=0.f,OurSpeed=0.f,SpendSeconds=0.f;
    double LockRemainder=0.0;
    bool bSprintActive=false,bInputsBlocked=false,bNormalHeld=false;
    bool bCharging=false,bSkillSwing=false,bSwordV5=false;
    TWeakObjectPtr<UClass> PreviousAnimClass;
    float SkillFraction=0.f;
    double SwingDuration=0.,ActiveOpen=0.,ActiveClose=0.;
    FVector BladeBaseLocal=FVector(0,0,13),BladeTipLocal=FVector(0,0,90);
    float SweepRadius=5.f;
    TWeakObjectPtr<UAnimMontage> AttackMontage,GuardMontage;
    bool bGuardCharging=false,bEnergyActive=false,bRotationOverride=false,bOldOrient=false,bOldUseYaw=false;
    TArray<FTrailSample> TrailSamples;
    float ArcMin=180.f,ArcMax=-180.f;
    float BaseMinY=0.f,BaseMaxY=0.f,TipMinY=0.f,TipMaxY=0.f,TipMinX=0.f,TipMaxX=0.f;
    int32 ArcSamples=0;
    TSet<TWeakObjectPtr<AActor>> HitActors;
    FTransform PreviousBlade,PreviousPawn;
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
    Technique=NewObject<ULarpsoulsTechniqueComponent>(C);
    C->AddInstanceComponent(Technique);
    Technique->RegisterComponent();
    if(!Technique->IsRegistered()||!Technique->EnableExperiment()){Detach();return false;}
    Technique->OnNormalAttackRequested.AddDynamic(this,&ULSArenaBridge::NormalAttack);
    Technique->OnParryRequested.AddDynamic(this,&ULSArenaBridge::ParryPreview);
    Technique->OnChargeStarted.AddDynamic(this,&ULSArenaBridge::ChargeStarted);
    Technique->OnChargeCancelled.AddDynamic(this,&ULSArenaBridge::ChargeCancelled);
    Technique->OnSkillAccepted.AddDynamic(this,&ULSArenaBridge::SkillAccepted);
    Technique->OnTechniqueBoundary.AddDynamic(this,&ULSArenaBridge::TechniqueBoundary);
    Context=NewObject<UInputMappingContext>(this);
    auto Bind=[&](FKey K,void(ULSArenaBridge::*Down)(),void(ULSArenaBridge::*Up)())
    {
        UInputAction* A=NewObject<UInputAction>(Context);
        A->ValueType=EInputActionValueType::Boolean;
        A->bConsumeInput=true;
        Context->MapKey(A,K);
        BindingHandles.Add(EIC->BindAction(A,ETriggerEvent::Started,this,Down).GetHandle());
        if(Up)
        {
            BindingHandles.Add(EIC->BindAction(A,ETriggerEvent::Completed,this,Up).GetHandle());
            BindingHandles.Add(EIC->BindAction(A,ETriggerEvent::Canceled,this,Up).GetHandle());
        }
    };
    Bind(EKeys::LeftMouseButton,&ULSArenaBridge::MouseLeftDown,&ULSArenaBridge::MouseLeftUp);
    Bind(EKeys::RightMouseButton,&ULSArenaBridge::MouseRightDown,&ULSArenaBridge::MouseRightUp);
    Bind(EKeys::LeftShift,&ULSArenaBridge::EvadeDown,&ULSArenaBridge::EvadeUp);
    Bind(EKeys::LeftControl,&ULSArenaBridge::SprintDown,&ULSArenaBridge::SprintUp);
    Bind(EKeys::Q,&ULSArenaBridge::LockDown,nullptr);
    FModifyContextOptions Opt;Opt.bIgnoreAllPressedKeysUntilRelease=true;
    Sub->AddMappingContext(Context,100,Opt);
    SetupSword();
    // Only cut over after every absolute sequence has been checked against this rig.
    if(Sword&&GetDefault<ULSWeaponVisualSettings>()->bUseSwordV5&&C->GetMesh()&&!C->GetCurrentMontage()&&ULSSwordAnimInstance::Preflight(C->GetMesh()))
    {
        auto* Mesh=C->GetMesh();State->PreviousAnimClass=Mesh->GetAnimClass();
        Mesh->SetAnimInstanceClass(ULSSwordAnimInstance::StaticClass());
        if(auto* A=Cast<ULSSwordAnimInstance>(Mesh->GetAnimInstance());A&&A->IsReady())
        {State->bSwordV5=true;UE_LOG(LogTemp,Log,TEXT("LSArena: v5 sword locomotion active"));}
        else {Mesh->SetAnimInstanceClass(State->PreviousAnimClass.Get());State->PreviousAnimClass.Reset();UE_LOG(LogTemp,Warning,TEXT("LSArena: v5 cutover failed; retaining v4"));}
    }
    PostActorTickHandle=FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&ULSArenaBridge::SampleSlashAfterActors);
    Hint(TEXT("Combat Lab: Ctrl sprint | Shift evade | Q lock | hold RMB + LMB"));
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
void ULSArenaBridge::MouseLeftDown(){if(State)State->Mouse.Add({true,true});}
void ULSArenaBridge::MouseLeftUp(){if(State)State->Mouse.Add({true,false});}
void ULSArenaBridge::MouseRightDown(){if(State)State->Mouse.Add({false,true});}
void ULSArenaBridge::MouseRightUp(){if(State)State->Mouse.Add({false,false});}
void ULSArenaBridge::EvadeDown(){if(Technique&&Technique->FeedEvadeEdge(true,MovementAxes(),CanMobility()))Hint(FString::Printf(TEXT("Evade | stamina %.0f"),Technique->GetStaminaPoints()),FColor::Cyan);}
void ULSArenaBridge::EvadeUp(){if(Technique)Technique->FeedEvadeEdge(false,FVector2D::ZeroVector,false);}
void ULSArenaBridge::SprintDown(){if(State&&AliveAndControlled())State->Sprint.ctrl_edge(true);}
void ULSArenaBridge::SprintUp(){if(State)State->Sprint.ctrl_edge(false);}
void ULSArenaBridge::NormalAttack()
{
    if(State&&CanMobility())StartSlash(false,0.f);
}
void ULSArenaBridge::ParryPreview(){if(CanMobility())Hint(TEXT("Parry input (timing preview; no damage block yet)"),FColor::Yellow);}
void ULSArenaBridge::ChargeStarted(){if(CanMobility()&&State){State->bCharging=true;Hint(TEXT("Charging sword skill"),FColor::Cyan);}else if(Technique)Technique->Interrupt();}
void ULSArenaBridge::ChargeCancelled(){if(State)State->bCharging=false;Hint(TEXT("Charge cancelled"));}
void ULSArenaBridge::SkillAccepted(float Fraction)
{
    if(State)State->bCharging=false;
    if(!AliveAndControlled()||Bool(Pawn.Get(),TEXT("isattacking"))||Bool(Pawn.Get(),TEXT("ischargingattack")))return;
    if(StartSlash(true,Fraction))
        Hint(FString::Printf(TEXT("Sword skill %.0f%% | stamina %.0f"),100*Fraction,Technique->GetStaminaPoints()),FColor::Cyan);
}
void ULSArenaBridge::UpdateSprint(float DeltaTime)
{
    if(!State||!Technique||!Pawn.IsValid())return;
    auto* M=Pawn->GetCharacterMovement();if(!M)return;
    const bool Moving=!MovementAxes().IsNearlyZero();
    const bool bSlashing=State->AttackMontage.IsValid();
    const bool bAllowed=AliveAndControlled()&&!Technique->IsEvadeBusy()&&!Bool(Pawn.Get(),TEXT("isattacking"))&&!Bool(Pawn.Get(),TEXT("ischargingattack"));
    bool Active=State->Sprint.active(Moving,M->IsMovingOnGround(),bAllowed,Technique->GetStaminaPoints()>=1.f);
    if(Active&&!bSlashing)
    {
        State->SpendSeconds+=DeltaTime;
        while(State->SpendSeconds>=0.1f)
        {State->SpendSeconds-=0.1f;if(!Technique->TrySpendMobilityStamina(1)){Active=false;break;}}
    }
    else State->SpendSeconds=0.f;
    Technique->SuspendReadyRegeneration(Active);
    if(Active)
    {
        if(!State->bSprintActive||!FMath::IsNearlyEqual(M->MaxWalkSpeed,State->OurSpeed))State->BaseSpeed=M->MaxWalkSpeed;
        State->OurSpeed=State->BaseSpeed*1.5f*(bSlashing?GetDefault<ULSWeaponVisualSettings>()->AttackSprintMultiplier:1.f);M->MaxWalkSpeed=State->OurSpeed;
    }
    else if(State->bSprintActive&&FMath::IsNearlyEqual(M->MaxWalkSpeed,State->OurSpeed))M->MaxWalkSpeed=State->BaseSpeed;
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
void ULSArenaBridge::ClearInputs()
{
    if(!State)return;
    if(Technique)Technique->ResetAfterInputFlush();
    State->Mouse.Reset();State->Sprint.reset_after_input_flush();
    State->bCharging=false;StopSlash();StopGuard();State->TrailSamples.Reset();UpdateTrail(0.f);UpdateSword(0.f);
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
    const bool Block=!AliveAndControlled()||(VP&&VP->Viewport&&!VP->Viewport->HasFocus());
    if(Block)
    {
        if(!State->bInputsBlocked){State->bInputsBlocked=true;ClearInputs();}
        return;
    }
    State->bInputsBlocked=false;
    if(Technique)
    {
        // If both pressed in one frame, route right first (stable for all other edges).
        auto& Q=State->Mouse;
        for(int i=0;i+1<Q.Num();++i)if(Q[i].bLeft&&Q[i].bDown&&!Q[i+1].bLeft&&Q[i+1].bDown)Q.Swap(i,i+1);
        for(const auto& E:Q)
        {
            Technique->FeedMouseEdge(E.bLeft,E.bDown);
            if(E.bLeft&&!E.bDown&&State->bNormalHeld){Call(C,TEXT("touchcomboattackend"));State->bNormalHeld=false;}
        }
        Q.Reset();
    }
    UpdateSprint(DeltaTime);UpdateLock(DeltaTime);UpdateGuard();UpdateSword(DeltaTime);
    if(State->bSwordV5)
        if(auto* A=Cast<ULSSwordAnimInstance>(C->GetMesh()->GetAnimInstance()))
            A->SetCombatVisualState(State->bSprintActive,State->bCharging,State->AttackMontage.IsValid());
}
void ULSArenaBridge::Detach()
{
    if(PostActorTickHandle.IsValid()){FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);PostActorTickHandle.Reset();}
    if(State)ClearInputs();
    if(State&&State->bSwordV5&&Pawn.IsValid()&&Pawn->GetMesh()&&Cast<ULSSwordAnimInstance>(Pawn->GetMesh()->GetAnimInstance()))
        Pawn->GetMesh()->SetAnimInstanceClass(State->PreviousAnimClass.Get());
    if(LocalInput.IsValid()&&Context)LocalInput->RemoveMappingContext(Context);
    if(Input.IsValid())for(uint32 ID:BindingHandles)Input->RemoveBindingByHandle(ID);
    BindingHandles.Reset();Context=nullptr;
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
    UpdateSword(0.f);
    UE_LOG(LogTemp,Log,TEXT("LSArena: sword attached, blade MID=%s"),Blade?TEXT("yes"):TEXT("no"));
}
void ULSArenaBridge::UpdateSword(float DeltaTime)
{
    (void)DeltaTime;
    auto* C=Pawn.Get();if(!State||!IsValid(Sword)||!C||!C->GetMesh())return;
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
    const bool Energy=Glow>0.f&&Blade&&BladeIndex!=INDEX_NONE;
    if(Energy!=State->bEnergyActive){Sword->SetMaterial(BladeIndex,Energy?static_cast<UMaterialInterface*>(Blade.Get()):BaseBlade.Get());State->bEnergyActive=Energy;UE_LOG(LogTemp,Log,TEXT("LSArena: visible energy blade %s"),Energy?TEXT("on"):TEXT("off"));}
    if(Blade)Blade->SetScalarParameterValue(TEXT("GlowStrength"),FMath::Max(2.f,Glow));
    if(ChargeLight)ChargeLight->SetIntensity(Energy?Glow*8.f:0.f);
}
bool ULSArenaBridge::StartSlash(bool bSkill,float Fraction)
{
    if(!State||State->AttackMontage.IsValid()||!AliveAndControlled()||!Sword)return false;
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    auto* Mesh=Pawn->GetMesh();
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    if(!Mesh||!Mesh->DoesSocketExist(S->HandSocket))return false;
    const bool bMoving=Pawn->GetVelocity().SizeSquared2D()>2500.f||!MovementAxes().IsNearlyZero();
    UAnimSequence* Sequence=bMoving?(bSkill?S->SkillAnimation.LoadSynchronous():S->NormalAnimation.LoadSynchronous()):(bSkill?S->PlantedSkillAnimation.LoadSynchronous():S->PlantedNormalAnimation.LoadSynchronous());
    if(State->bSwordV5)
    {
        if(auto* SwordAnim=Cast<ULSSwordAnimInstance>(Anim))Sequence=SwordAnim->AttackClip(bSkill);
        else return false;
    }
    if(!Anim||!Sequence||Sequence->IsValidAdditive()==State->bSwordV5||Sequence->GetPlayLength()<=0.f)
    {Hint(TEXT("Sword animation not available"));return false;}
    // The skill window follows the accepted Technique clock; the normal window
    // remains author-tunable. Normalize once per swing to the actual montage.
    const float Duration=FMath::Max(.1f,bSkill?S->SkillSwingSeconds:S->NormalSwingSeconds);
    if(!FMath::IsFinite(Duration)||(bSkill&&!Technique)||!FMath::IsFinite(S->BladeSweepRadius))return false;
    const double Open=bSkill?Technique->Tuning.WindupMS/(Duration*1000.):S->NormalActiveOpen;
    const double Close=bSkill?(static_cast<double>(Technique->Tuning.WindupMS)+Technique->Tuning.ActiveMS)/(Duration*1000.):S->NormalActiveClose;
    if(!FMath::IsFinite(Open)||!FMath::IsFinite(Close)||Open<0.||Close>1.||Open>=Close||
       S->BladeBaseLocal.ContainsNaN()||S->BladeTipLocal.ContainsNaN()||S->BladeBaseLocal.Equals(S->BladeTipLocal))return false;
    StopGuard();
    UAnimMontage* Montage=Anim->PlaySlotAnimationAsDynamicMontage(Sequence,State->bSwordV5?ULSSwordAnimInstance::SwordSlot:S->AnimationSlot,.04f,.08f,Sequence->GetPlayLength()/Duration,1,0.f,0.f);
    if(!Montage)return false;
    State->AttackMontage=Montage;State->bSkillSwing=bSkill;State->SkillFraction=Fraction;
    if(auto* A=Cast<ULSSwordAnimInstance>(Anim))A->SetCombatVisualState(State->bSprintActive,false,true);
    State->SwingDuration=Duration;State->ActiveOpen=Open;State->ActiveClose=Close;
    State->BladeBaseLocal=S->BladeBaseLocal;State->BladeTipLocal=S->BladeTipLocal;
    State->SweepRadius=FMath::Clamp(S->BladeSweepRadius,1.f,15.f);
    // Offscreen/FPP sword collision still requires the actual evaluated bones.
    // Scope the additional evaluation expense and restore the template flags.
    State->SwingMesh=Mesh;State->OldAnimTickOption=Mesh->VisibilityBasedAnimTickOption;
    State->bOldUpdateRateOptimization=Mesh->bEnableUpdateRateOptimizations;
    Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Mesh->bEnableUpdateRateOptimizations=false;
    State->HitActors.Reset();State->TrailSamples.Reset();State->bPreviousBladeValid=false;State->ArcMin=180.f;State->ArcMax=-180.f;State->ArcSamples=0;
    State->bRotationOverride=true;State->bOldOrient=Pawn->GetCharacterMovement()->bOrientRotationToMovement;State->bOldUseYaw=Pawn->bUseControllerRotationYaw;
    Pawn->GetCharacterMovement()->bOrientRotationToMovement=false;Pawn->bUseControllerRotationYaw=true;Pawn->SetActorRotation(FRotator(0,Controller->GetControlRotation().Yaw,0));
    // Capture the initial pose at montage time zero. Subsequent samples happen
    // after actor/mesh ticks and include inactive frames, so entry is not lost.
    State->PreviousBlade=Sword->GetRelativeTransform()*Mesh->GetSocketTransform(S->HandSocket,RTS_World);
    State->PreviousPawn=Pawn->GetActorTransform();State->PreviousNormalized=0.;
    State->bPreviousBladeValid=!State->PreviousBlade.ContainsNaN()&&!State->PreviousPawn.ContainsNaN();
    UE_LOG(LogTemp,Log,TEXT("LSArena: weighted slash %s %s"),bSkill?TEXT("skill"):TEXT("normal"),bMoving?TEXT("moving"):TEXT("planted"));
    return true;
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
    if(State->ArcMax>=State->ArcMin)UE_LOG(LogTemp,Log,TEXT("LSArena: measured blade yaw span %.1f..%.1f deg"),State->ArcMin,State->ArcMax);
    if(State->ArcSamples>0)UE_LOG(LogTemp,Log,TEXT("LSArena: active blade path (clipped/interpolated) samples=%d base width %.1f cm tip width %.1f cm tip forward %.1f..%.1f cm"),State->ArcSamples,State->BaseMaxY-State->BaseMinY,State->TipMaxY-State->TipMinY,State->TipMinX,State->TipMaxX);
    State->ArcSamples=0;State->ArcMin=180.f;State->ArcMax=-180.f;
    State->AttackMontage.Reset();State->SwingDuration=0.;
    State->HitActors.Reset();State->bPreviousBladeValid=false;
}
namespace {
bool ApplySwordDamage(AActor* Target,AActor* Causer,float Damage,const FVector& Location,const FVector& Impulse)
{
    if(!IsValid(Target)||!IsValid(Causer)||Target==Causer||!Living(Target))return false;
    if(!HasClass(Target,TEXT("BP_CombatEnemy_C"))&&!HasClass(Target,TEXT("BP_Combat_DamageableBox_C")))return false;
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
    Target->ProcessEvent(F,Data);return true;
}
}
void ULSArenaBridge::TechniqueBoundary(ELSCombatEvent Kind,int64 ActionID)
{
    (void)ActionID;
    // A closed-but-normally-finished active window may still have an
    // unobserved tail in the next rendered pose. Cancellation is different:
    // never process a historical segment from an interrupted skill.
    if(Kind==ELSCombatEvent::Cancelled&&State&&State->bSkillSwing&&State->AttackMontage.IsValid())StopSlash();
}
void ULSArenaBridge::SampleSlashAfterActors(UWorld* World,ELevelTick TickType,float DeltaTime)
{
    (void)TickType;
    if(!World||World!=GetWorld()||!State||World->GetNetMode()!=NM_Standalone)return;
    auto* VP=World->GetGameViewport();
    if(!AliveAndControlled()||(VP&&VP->Viewport&&!VP->Viewport->HasFocus()))
    {
        StopSlash();
        return;
    }
    // Explicit post-actor sampling avoids an independent subsystem tick being
    // ahead of character movement or the evaluated skeletal socket.
    UpdateSlash(DeltaTime);
    UpdateTrail(DeltaTime);
}
void ULSArenaBridge::UpdateSlash(float DeltaTime)
{
    if(!State)return;
    if(!State->AttackMontage.IsValid()||!IsValid(Sword)||!Pawn.IsValid())
    {if(State->bRotationOverride||State->SwingMesh.IsValid())StopSlash();return;}
    auto* Mesh=State->SwingMesh.Get();
    auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
    auto* Montage=State->AttackMontage.Get();
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    if(!Anim||!Anim->Montage_IsPlaying(Montage)||!AliveAndControlled()||
       (State->bSwordV5&&Anim->GetCurrentActiveMontage()&&Anim->GetCurrentActiveMontage()!=Montage)||
       Mesh!=Pawn->GetMesh()||!Mesh->DoesSocketExist(S->HandSocket)||Montage->GetPlayLength()<=0.f)
    {StopSlash();return;}

    const double Position=Anim->Montage_GetPosition(Montage);
    if(!FMath::IsFinite(Position)){State->bPreviousBladeValid=false;return;}
    const double Normalized=FMath::Clamp(Position/Montage->GetPlayLength(),0.,1.);
    // Read the evaluated socket directly, not an attached component that may
    // still have last frame's parent transform. Keep actual world movement.
    const FTransform Current=Sword->GetRelativeTransform()*Mesh->GetSocketTransform(S->HandSocket,RTS_World);
    const FTransform CurrentPawn=Pawn->GetActorTransform();
    if(Current.ContainsNaN()||CurrentPawn.ContainsNaN()||!FMath::IsFinite(Normalized))
    {State->bPreviousBladeValid=false;return;}

    const bool HadPrevious=State->bPreviousBladeValid;
    const FTransform Prev=State->PreviousBlade,PrevPawn=State->PreviousPawn;
    const double PreviousNormalized=State->PreviousNormalized;
    State->PreviousBlade=Current;State->PreviousPawn=CurrentPawn;
    State->PreviousNormalized=Normalized;State->bPreviousBladeValid=true;
    if(!HadPrevious)return;
    if(Normalized<PreviousNormalized){StopSlash();return;}

    const auto Interval=blade::clip(PreviousNormalized,Normalized,State->ActiveOpen,State->ActiveClose);
    if(!Interval)return;
    const double PoseAngle=Prev.GetRotation().AngularDistance(Current.GetRotation());
    const double ActorTravel=FVector::Dist(PrevPawn.GetLocation(),CurrentPawn.GetLocation());
    const double PoseElapsed=(Normalized-PreviousNormalized)*State->SwingDuration;
    if(!blade::continuous(DeltaTime,ActorTravel,PoseAngle)||PoseElapsed>.125)
    {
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
    const FTransform A=Blend(Prev,Current,Interval->begin);
    const FTransform B=Blend(Prev,Current,Interval->end);
    const double Extent=FMath::Max(State->BladeBaseLocal.Size(),State->BladeTipLocal.Size());
    const double Scale=FMath::Max(A.GetScale3D().GetAbsMax(),B.GetScale3D().GetAbsMax());
    // Translation plus rotational arc plus scale change, an upper bound on
    // displacement of any point of this rigid, linearly interpolated blade.
    const double Travel=FVector::Dist(A.GetLocation(),B.GetLocation())+
        Extent*(Scale*A.GetRotation().AngularDistance(B.GetRotation())+(B.GetScale3D()-A.GetScale3D()).GetAbsMax());
    const int32 Steps=blade::subdivisions(Travel,State->SweepRadius);
    if(!Steps){State->TrailSamples.Reset();return;}

    FCollisionQueryParams Q(SCENE_QUERY_STAT(LSSwordSweep),false,Pawn.Get());
    Q.AddIgnoredComponent(Sword.Get());Q.bFindInitialOverlaps=true;
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    const auto Sphere=FCollisionShape::MakeSphere(State->SweepRadius);
    TArray<FHitResult> Hits;
    auto Damageable=[](AActor* T)
    {
        return HasClass(T,TEXT("BP_CombatEnemy_C"))||HasClass(T,TEXT("BP_Combat_DamageableBox_C"));
    };
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(LSSwordSight),false,Pawn.Get());
    Sight.AddIgnoredComponent(Sword.Get());
    // Damageable combat actors may all be cut by the same swing, and must
    // not hide a real wall behind their first blocking visibility response.
    // The stock arena is small; gather them once per active frame, not per
    // subdivision or candidate. Other scene geometry remains in the trace.
    for(TActorIterator<AActor> It(GetWorld());It;++It)
        if(Damageable(*It))Sight.AddIgnoredActor(*It);
    auto Obstructed=[&](const FVector& From,const FVector& To)
    {
        FHitResult Block;
        return GetWorld()->LineTraceSingleByChannel(Block,From,To,ECC_Visibility,Sight)||
               GetWorld()->LineTraceSingleByChannel(Block,From,To,ECC_Pawn,Sight);
    };

    auto* Original=State.Get();
    for(int32 Step=0;Step<=Steps;++Step)
    {
        const double Alpha=FMath::Lerp(Interval->begin,Interval->end,static_cast<double>(Step)/Steps);
        const FTransform Pose=Blend(Prev,Current,Alpha);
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
        for(const FHitResult& Hit:Hits)
        {
            AActor* T=Hit.GetActor();
            if(!IsValid(T)||T==Pawn.Get()||State->HitActors.Contains(T)||!Damageable(T)||!Living(T))continue;
            const FVector Point=Hit.bStartPenetrating?Hit.Location:Hit.ImpactPoint;
            // Historical body and grip, not the end-of-frame grip. The extra
            // body-to-grip test rejects arms penetrating wall geometry.
            if(Obstructed(Body.GetLocation(),Pose.GetLocation())||
               Obstructed(Pose.GetLocation(),Point))continue;

            // SkillAccepted can only arrive after the shared clock pays its
            // cost. This adapter uses that one accepted montage and its
            // clipped authored window, even when a frame ends in recovery.
            // Its per-montage hit set is authoritative for both attack types;
            // a discrete phase-gated RegisterValidatedHit would drop the
            // closing part of a valid frame again.
            const float Damage=State->bSkillSwing?S->SkillDamage:S->NormalDamage;
            const FVector Impulse=(T->GetActorLocation()-Body.GetLocation()).GetSafeNormal()*150.f;
            if(ApplySwordDamage(T,Pawn.Get(),Damage,Point,Impulse))
            {
                if(State.Get()!=Original||!State->AttackMontage.IsValid())return;
                State->HitActors.Add(T);
                UE_LOG(LogTemp,Log,TEXT("LSArena: blade swept hit %s damage %.1f"),*T->GetName(),Damage);
            }
            if(State.Get()!=Original||!State->AttackMontage.IsValid())return;
        }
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


