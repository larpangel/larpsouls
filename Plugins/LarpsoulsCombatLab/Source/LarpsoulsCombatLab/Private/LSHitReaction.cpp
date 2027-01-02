#include "LSHitReaction.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogLSHitReaction,Log,All);

namespace LSReaction
{
bool IsStock(ACharacter* P)
{
    for(const UClass* C=P->GetClass();C;C=C->GetSuperClass())
        if(C->GetName()==TEXT("BP_CombatCharacter_C")||C->GetName()==TEXT("BP_CombatEnemy_C"))return true;
    return false;
}
double HP(ACharacter* P)
{
    for(TFieldIterator<FNumericProperty> It(P->GetClass());It;++It)
    {
        FString Name;
        for(TCHAR C:It->GetName())if(FChar::IsAlnum(C))Name.AppendChar(FChar::ToLower(C));
        if(Name!=TEXT("currenthp"))continue;
        const void* V=It->ContainerPtrToValuePtr<void>(P);
        return It->IsFloatingPoint()?It->GetFloatingPointPropertyValue(V):double(It->GetSignedIntPropertyValue(V));
    }
    return -1.;
}
// The exact stock partial-ragdoll signature: simulated default bodies,
// kinematic pelvis and ~50% manual blend. Full ragdoll/death is excluded.
bool Partial(USkeletalMeshComponent* Mesh,float& Weight)
{
    Weight=0.f;
    if(!Mesh)return false;
    auto* Asset=Mesh->GetPhysicsAsset();if(!Asset)return false;
    auto* Pelvis=Mesh->GetBodyInstance(TEXT("pelvis"));
    if(!Pelvis||Pelvis->IsInstanceSimulatingPhysics())return false;
    bool Any=false;
    for(const auto& SetupPtr:Asset->SkeletalBodySetups)
    {
        auto* Setup=SetupPtr.Get();
        if(!Setup||Setup->PhysicsType!=PhysType_Default)continue;
        auto* Body=Mesh->GetBodyInstance(Setup->BoneName);
        if(!Body||!Body->IsInstanceSimulatingPhysics())continue;
        const float W=Body->PhysicsBlendWeight;
        if(!FMath::IsFinite(W)||W<0.f||W>.65f)return false;
        Any=true;Weight=FMath::Max(Weight,W);
    }
    return Any;
}
}
void FLSHitReactionTracker::BeginParry(ACharacter* Enemy,double Now,int32 Milliseconds)
{
    if(!IsValid(Enemy)||!LSReaction::IsStock(Enemy)||Enemy->IsActorBeingDestroyed())return;
    const double Health=LSReaction::HP(Enemy);
    auto* Mesh=Enemy->GetMesh();auto* Move=Enemy->GetCharacterMovement();
    if(!(Health>0.)||!Mesh||!Move||!Move->IsMovingOnGround())return;
    auto* Asset=Mesh->GetPhysicsAsset();
    auto* Pelvis=Mesh->GetBodyInstance(TEXT("pelvis"));
    if(!Asset||!Pelvis||Pelvis->IsInstanceSimulatingPhysics())return;
    // Do not take control from a full/custom ragdoll or assume a different skeleton.
    float Existing=0.f;
    const bool WasPartial=LSReaction::Partial(Mesh,Existing);
    TArray<FName> UpperBodies;
    for(const auto& SetupPtr:Asset->SkeletalBodySetups)
    {
        auto* Setup=SetupPtr.Get();
        if(!Setup)continue;
        auto* Body=Mesh->GetBodyInstance(Setup->BoneName);
        if(!Body)continue;
        if(Body->IsInstanceSimulatingPhysics()&&!WasPartial)return;
        if(Setup->PhysicsType!=PhysType_Default)continue;
        for(FName Bone=Setup->BoneName;!Bone.IsNone();Bone=Mesh->GetParentBone(Bone))
            if(Bone==TEXT("spine_01")){UpperBodies.Add(Setup->BoneName);break;}
    }
    if(UpperBodies.IsEmpty())return;
    // Reuse the stock half-weight physical reaction, without applying damage,
    // launching the actor, or simulating the pelvis/legs.
    for(const FName Bone:UpperBodies)Mesh->SetBodySimulatePhysics(Bone,true);
    Mesh->SetAllBodiesPhysicsBlendWeight(.5f,true);
    float Weight=0.f;
    if(!LSReaction::Partial(Mesh,Weight))
    {
        if(!WasPartial)
        {
            for(const FName Bone:UpperBodies)Mesh->SetBodySimulatePhysics(Bone,false);
            Mesh->SetAllBodiesPhysicsBlendWeight(0.f,true);
        }
        return;
    }
    if(auto* Chest=Mesh->GetBodyInstance(TEXT("spine_03"));Chest&&Chest->IsInstanceSimulatingPhysics())
        Mesh->AddImpulse(-Enemy->GetActorForwardVector()*75.f+FVector(0,0,25.f),TEXT("spine_03"),true);
    Reactions.FindOrAdd(TWeakObjectPtr<ACharacter>(Enemy)).begin_parry(Now,Health,Milliseconds,Weight);
    UE_LOG(LogLSHitReaction,Log,TEXT("%s perfect-parry partial stagger %d ms"),*Enemy->GetName(),Milliseconds);
}

void FLSHitReactionTracker::Update(UWorld* World,double Now,int32 Milliseconds)
{
    for(TActorIterator<ACharacter> It(World);It;++It)
    {
        auto* P=*It;
        if(!IsValid(P)||P->IsActorBeingDestroyed()||!LSReaction::IsStock(P))continue;
        const double Health=LSReaction::HP(P);
        auto& R=Reactions.FindOrAdd(TWeakObjectPtr<ACharacter>(P));
        auto* Mesh=P->GetMesh();auto* Move=P->GetCharacterMovement();
        float Weight=0.f;
        const bool Partial=Health>0.&&Move&&LSReaction::Partial(Mesh,Weight);
        const double OldStart=R.started;
        const auto Result=R.update(Now,Health,Partial,Move&&Move->IsMovingOnGround(),Weight,Milliseconds);
        if(!Result.apply)continue;
        if(OldStart!=R.started&&R.started>=0.)
            UE_LOG(LogLSHitReaction,Log,TEXT("%s nonfatal partial reaction shortened to %.0f ms"),*P->GetName(),R.duration*1000.);
        // This API changes only the manual blend weights, not sim state.
        Mesh->SetAllBodiesPhysicsBlendWeight(Result.blend,true);
        if(Result.reset)
        {
            // Confirmed grounded and living. This is the same skeletal
            // reset primitive the stock OnLanded graph references.
            // Do not synthesize OnLanded or clear unrelated gameplay flags.
            Mesh->SetSimulatePhysics(false);
            Mesh->SetAllBodiesPhysicsBlendWeight(0.f,true);
            UE_LOG(LogLSHitReaction,Log,TEXT("%s grounded reaction reset"),*P->GetName());
        }
    }
    for(auto It=Reactions.CreateIterator();It;++It)if(!It.Key().IsValid())It.RemoveCurrent();
}
