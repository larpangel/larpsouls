#include "LSArenaBridge.h"
#include "LSWeaponVisualSettings.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "LarpsoulsTechniqueComponent.h"
#include "larpsouls/target_and_movement.hpp"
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
const FProperty* Property(ACharacter* C,const TCHAR* Name)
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
bool Living(ACharacter* C)
{
    if(!IsValid(C)||C->IsActorBeingDestroyed())return false;
    if(const auto* P=CastField<FNumericProperty>(Property(C,TEXT("currenthp"))))
    {
        const void* V=P->ContainerPtrToValuePtr<void>(C);
        return P->IsFloatingPoint()?P->GetFloatingPointPropertyValue(V)>0:P->GetSignedIntPropertyValue(V)>0;
    }
    return false; // fail closed on an unknown character schema
}
bool HasClass(ACharacter* C,const TCHAR* Name)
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
    bool bCharging=false,bSkillSwing=false;
    float SwingTime=-1.f,SkillFraction=0.f;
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
       !C->GetCurrentMontage()&&Technique&&Technique->GetPhase()==ELSCombatPhase::Ready;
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
    if(State&&AliveAndControlled()){State->bNormalHeld=Call(Pawn.Get(),TEXT("touchcomboattackstart"));if(State->bNormalHeld){State->SwingTime=0.f;State->bSkillSwing=false;}}
}
void ULSArenaBridge::ParryPreview(){if(CanMobility())Hint(TEXT("Parry input (timing preview; no damage block yet)"),FColor::Yellow);}
void ULSArenaBridge::ChargeStarted(){if(CanMobility()&&State){State->bCharging=true;Hint(TEXT("Charging sword skill"),FColor::Cyan);}else if(Technique)Technique->Interrupt();}
void ULSArenaBridge::ChargeCancelled(){if(State)State->bCharging=false;Hint(TEXT("Charge cancelled"));}
void ULSArenaBridge::SkillAccepted(float Fraction)
{
    if(State)State->bCharging=false;
    if(!AliveAndControlled()||Bool(Pawn.Get(),TEXT("isattacking"))||Bool(Pawn.Get(),TEXT("ischargingattack")))return;
    if(Call(Pawn.Get(),TEXT("touchchargedattackstart")))
    {
        Call(Pawn.Get(),TEXT("touchchargedattackend"));
        if(State){State->SwingTime=0.f;State->bSkillSwing=true;State->SkillFraction=Fraction;}
        Hint(FString::Printf(TEXT("Sword skill %.0f%% | stamina %.0f"),100*Fraction,Technique->GetStaminaPoints()),FColor::Cyan);
    }
}
void ULSArenaBridge::UpdateSprint(float DeltaTime)
{
    if(!State||!Technique||!Pawn.IsValid())return;
    auto* M=Pawn->GetCharacterMovement();if(!M)return;
    const bool Moving=!MovementAxes().IsNearlyZero();
    bool Active=State->Sprint.active(Moving,M->IsMovingOnGround(),CanMobility()&&!Technique->IsEvadeBusy(),Technique->GetStaminaPoints()>=1.f);
    if(Active)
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
        State->OurSpeed=State->BaseSpeed*1.5f;M->MaxWalkSpeed=State->OurSpeed;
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
    State->bCharging=false;State->SwingTime=-1.f;UpdateSword(0.f);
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
    UpdateSprint(DeltaTime);UpdateLock(DeltaTime);UpdateSword(DeltaTime);
}
void ULSArenaBridge::Detach()
{
    if(State)ClearInputs();
    if(LocalInput.IsValid()&&Context)LocalInput->RemoveMappingContext(Context);
    if(Input.IsValid())for(uint32 ID:BindingHandles)Input->RemoveBindingByHandle(ID);
    BindingHandles.Reset();Context=nullptr;
    if(Sword){Sword->DestroyComponent();Sword=nullptr;}Blade=nullptr;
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
    if(UMaterialInterface* Material=Settings->ChargeBladeMaterial.LoadSynchronous())
    {
        const int32 Slot=Sword->GetMaterialIndex(Settings->BladeSlot);
        if(Slot!=INDEX_NONE)Blade=Sword->CreateDynamicMaterialInstance(Slot,Material);
    }
    UpdateSword(0.f);
    UE_LOG(LogTemp,Log,TEXT("LSArena: sword attached, blade MID=%s"),Blade?TEXT("yes"):TEXT("no"));
}
void ULSArenaBridge::UpdateSword(float DeltaTime)
{
    auto* C=Pawn.Get();if(!State||!IsValid(Sword)||!C||!C->GetMesh())return;
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    USceneComponent* Parent=C->GetMesh();FName Socket=S->HandSocket;
    bool bFirst=false;
    if(C->GetMesh()->bOwnerNoSee)
    {
        TInlineComponentArray<UCameraComponent*> Cameras(C);
        for(auto* Cam:Cameras)if(IsValid(Cam)&&Cam->IsActive())
        {Parent=Cam;Socket=NAME_None;bFirst=true;break;}
    }
    if(!bFirst&&!C->GetMesh()->DoesSocketExist(Socket)){Sword->SetVisibility(false);return;}
    Sword->SetVisibility(true);
    if(Sword->GetAttachParent()!=Parent||Sword->GetAttachSocketName()!=Socket)
        Sword->AttachToComponent(Parent,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
    FVector Pos=bFirst?S->ViewOffset:S->HandOffset;
    FRotator Rot=bFirst?S->ViewRotation:S->HandRotation;
    float Glow=0.f;
    if(State->bCharging&&Technique)
    {
        const float P=FMath::Clamp(Technique->GetChargeFraction(),0.f,1.f);
        Glow=S->MaxGlow*(.15f+.85f*P);
        if(bFirst){Pos+=FVector(-12*P,8*P,7*P);Rot+=FRotator(-30*P,15*P,12*P);}
        else Rot+=FRotator(0,0,15*P);
    }
    if(State->SwingTime>=0.f)
    {
        const float Length=FMath::Max(.1f,State->bSkillSwing?S->SkillSwingSeconds:S->NormalSwingSeconds);
        const float T=FMath::Clamp(State->SwingTime/Length,0.f,1.f);
        const float Arc=FMath::Sin(PI*T);
        const float Sweep=FMath::Sin(2.f*PI*T);
        if(bFirst)
        {
            Pos+=FVector(18*Arc,-38*Arc,12*Sweep);
            Rot+=FRotator(-40*Arc,State->bSkillSwing?-90*Sweep:-55*Sweep,55*Arc);
        }
        else Rot+=FRotator(0,0,State->bSkillSwing?25*Sweep:10*Sweep);
        if(State->bSkillSwing)Glow=FMath::Max(Glow,S->MaxGlow*FMath::Max(.35f,State->SkillFraction)*Arc);
        State->SwingTime+=FMath::Max(0.f,DeltaTime);
        if(State->SwingTime>=Length)State->SwingTime=-1.f;
    }
    Sword->SetRelativeLocationAndRotation(Pos,Rot);
    Sword->SetRelativeScale3D(FVector(bFirst?S->ViewScale:S->HandScale));
    if(Blade)Blade->SetScalarParameterValue(TEXT("GlowStrength"),Glow);
}
