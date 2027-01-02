#include "LSFirstPersonSwordViewModel.h"
#include "LSWeaponVisualSettings.h"
#include "LSViewmodelFraming.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Math/RotationMatrix.h"

namespace
{
LS::Viewmodel::Vec ToMath(const FVector& V){return {V.X,V.Y,V.Z};}
FVector FromMath(LS::Viewmodel::Vec V){return FVector(V.X,V.Y,V.Z);}
}
ULSFirstPersonSwordViewModel::ULSFirstPersonSwordViewModel()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    SetMobility(EComponentMobility::Movable);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
    SetCastShadow(false);
    SetOnlyOwnerSee(true);
    FirstPersonPrimitiveType=EFirstPersonPrimitiveType::FirstPerson;
    SetVisibility(false);
}
void ULSFirstPersonSwordViewModel::InitializePresentation(UStaticMeshComponent* WorldSword,USkeletalMeshComponent* CharacterMesh,UPrimitiveComponent* WorldTrail)
{
    SourceSword=WorldSword;PoseMesh=CharacterMesh;SourceTrail=WorldTrail;
    if(WorldSword)SetStaticMesh(WorldSword->GetStaticMesh());
    // Keep the one local character's actual animation pose evaluated when its
    // body is owner-hidden. StartSlash's scoped tick override remains unchanged.
    if(CharacterMesh)
    {
        OldPoseTick=CharacterMesh->VisibilityBasedAnimTickOption;
        CharacterMesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        bPoseTickOwned=true;AddTickPrerequisiteComponent(CharacterMesh);
    }
}
UCameraComponent* ULSFirstPersonSwordViewModel::FindPresentationCamera() const
{
    APawn* Pawn=Cast<APawn>(GetOwner());
    if(!Pawn||!Pawn->IsLocallyControlled())return nullptr;
    const APlayerController* PC=Cast<APlayerController>(Pawn->GetController());
    if(!PC||PC->GetViewTarget()!=Pawn)return nullptr;
    TInlineComponentArray<UCameraComponent*> Cameras(Pawn);
    for(UCameraComponent* Camera:Cameras)
        if(IsValid(Camera)&&Camera->IsActive()&&Camera->ComponentHasTag(TEXT("LS_FirstPersonPresentation")))
            return Camera;
    return nullptr;
}
void ULSFirstPersonSwordViewModel::RestoreWorldVisibility()
{
    if(!bSuppressWorld)return;
    if(auto* Sword=SourceSword.Get())Sword->SetOwnerNoSee(bOldSwordOwnerNoSee);
    if(auto* Trail=SourceTrail.Get())Trail->SetOwnerNoSee(bOldTrailOwnerNoSee);
    bSuppressWorld=false;
}
void ULSFirstPersonSwordViewModel::ShutdownPresentation()
{
    RestoreWorldVisibility();SetVisibility(false);
    if(auto* Mesh=PoseMesh.Get();Mesh&&bPoseTickOwned)
    {
        RemoveTickPrerequisiteComponent(Mesh);
        if(Mesh->VisibilityBasedAnimTickOption==EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)
            Mesh->VisibilityBasedAnimTickOption=OldPoseTick;
    }
    bPoseTickOwned=false;
}
void ULSFirstPersonSwordViewModel::OnUnregister()
{
    ShutdownPresentation();Super::OnUnregister();
}
void ULSFirstPersonSwordViewModel::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    auto* Sword=SourceSword.Get();auto* Mesh=PoseMesh.Get();auto* Owner=GetOwner();
    if(!Sword||!Mesh||!Owner||!Sword->IsVisible()||!Sword->GetStaticMesh())
    {RestoreWorldVisibility();SetVisibility(false);return;}
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    // Read the evaluated socket, not a second combat clock. Actor-relative
    // transform excludes root motion/turning so viewmodel cannot alter aim.
    const FTransform Local=(Sword->GetRelativeTransform()*Mesh->GetSocketTransform(S->HandSocket,RTS_World))
        .GetRelativeTransform(Owner->GetActorTransform());
    if(Local.ContainsNaN()){RestoreWorldVisibility();SetVisibility(false);return;}
    if(!bHasReference)
    {ReferencePosition=Local.GetLocation();ReferenceRotation=Local.GetRotation();bHasReference=true;}
    if(!bCombatMotionActive)
    {
        // Slowly recenter the reference during locomotion. Freeze it for an
        // accepted charge/attack, preserving its actual authored motion.
        const double A=1.0-FMath::Exp(-4.0*FMath::Clamp(static_cast<double>(DeltaTime),0.0,.1));
        ReferencePosition=FMath::Lerp(ReferencePosition,Local.GetLocation(),A);
        ReferenceRotation=FQuat::Slerp(ReferenceRotation,Local.GetRotation(),A).GetNormalized();
    }
    UCameraComponent* Camera=FindPresentationCamera();
    if(!Camera)
    {
        RestoreWorldVisibility();SetVisibility(false);
        if(GetAttachParent()!=Owner->GetRootComponent()&&Owner->GetRootComponent())
            AttachToComponent(Owner->GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
        return;
    }
    if(GetAttachParent()!=Camera&&!AttachToComponent(Camera,FAttachmentTransformRules::KeepRelativeTransform))
    {RestoreWorldVisibility();SetVisibility(false);return;}
    if(GetStaticMesh()!=Sword->GetStaticMesh())SetStaticMesh(Sword->GetStaticMesh());
    for(int32 Index=0;Index<Sword->GetNumMaterials();++Index)
        if(GetMaterial(Index)!=Sword->GetMaterial(Index))SetMaterial(Index,Sword->GetMaterial(Index));
    const float Weight=FMath::IsFinite(S->FirstPersonMotionWeight)?FMath::Clamp(S->FirstPersonMotionWeight,0.f,1.f):.75f;
    const float Size=FMath::IsFinite(S->FirstPersonViewMeshScale)?FMath::Clamp(S->FirstPersonViewMeshScale,.4f,1.f):.72f;
    const FVector Anchor=S->FirstPersonViewOffset.ContainsNaN()?FVector(80,30,-29):S->FirstPersonViewOffset;
    FVector Neutral=S->FirstPersonViewDirection.ContainsNaN()?FVector::ZeroVector:S->FirstPersonViewDirection.GetSafeNormal();
    if(Neutral.IsNearlyZero())Neutral=FVector(.55,-.30,.78).GetSafeNormal();
    const FVector Motion=(Local.GetLocation()-ReferencePosition)*Weight;
    FVector2D ViewportSize(16,9);
    if(auto* World=GetWorld())if(auto* VP=World->GetGameViewport())VP->GetViewportSize(ViewportSize);
    const double Aspect=ViewportSize.Y>0.?ViewportSize.X/ViewportSize.Y:16./9.;
    const auto F=LS::Viewmodel::MakeFrustum(Camera->FirstPersonFieldOfView,Aspect);
    const auto Grip=LS::Viewmodel::FitGrip(ToMath(Anchor+FVector(
        FMath::Clamp(Motion.X,-12.,12.),FMath::Clamp(Motion.Y,-34.,34.),FMath::Clamp(Motion.Z,-28.,28.))),F);
    const FQuat NeutralRotation=FRotationMatrix::MakeFromZ(Neutral).ToQuat();
    const FQuat Delta=(Local.GetRotation()*ReferenceRotation.Inverse()).GetNormalized();
    const FQuat ActualRotation=(Delta*NeutralRotation).GetNormalized();
    const FQuat WeightedRotation=FQuat::Slerp(NeutralRotation,ActualRotation,Weight).GetNormalized();
    const FVector ActualDirection=WeightedRotation.GetAxisZ();
    const FVector Proposed=ActualDirection;
    const double BladeLength=90.0*Size; // rendering fit only; does not enter gameplay
    const FVector Fitted=FromMath(LS::Viewmodel::FitBladeDirection(Grip,ToMath(Proposed),ToMath(Neutral),BladeLength,F));
    const FQuat Rotation=(FQuat::FindBetweenNormals(ActualDirection,Fitted)*WeightedRotation).GetNormalized();
    SetRelativeLocationAndRotation(FromMath(Grip),Rotation);
    SetRelativeScale3D(FVector(Size));
    if(!bSuppressWorld)
    {
        bOldSwordOwnerNoSee=Sword->bOwnerNoSee;Sword->SetOwnerNoSee(true);
        if(auto* Trail=SourceTrail.Get()){bOldTrailOwnerNoSee=Trail->bOwnerNoSee;Trail->SetOwnerNoSee(true);}
        bSuppressWorld=true;
        UE_LOG(LogTemp,Log,TEXT("LSArena: owner-only first-person sword viewmodel active"));
    }
    SetVisibility(true);
}
