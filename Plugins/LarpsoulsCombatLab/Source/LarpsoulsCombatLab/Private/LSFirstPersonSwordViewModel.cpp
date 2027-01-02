#include "LSFirstPersonSwordViewModel.h"
#include "LSWeaponVisualSettings.h"
#include "LSViewmodelFraming.h"
#include "LarpsoulsOptions.h"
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
        RestoreWorldVisibility();SetVisibility(false);bHasDisplayedRotation=false;
        if(GetAttachParent()!=Owner->GetRootComponent()&&Owner->GetRootComponent())
            AttachToComponent(Owner->GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
        return;
    }
    if(GetAttachParent()!=Camera&&!AttachToComponent(Camera,FAttachmentTransformRules::KeepRelativeTransform))
    {RestoreWorldVisibility();SetVisibility(false);return;}
    if(GetStaticMesh()!=Sword->GetStaticMesh())SetStaticMesh(Sword->GetStaticMesh());
    for(int32 Index=0;Index<Sword->GetNumMaterials();++Index)
        if(GetMaterial(Index)!=Sword->GetMaterial(Index))SetMaterial(Index,Sword->GetMaterial(Index));
    const FLSOptions Options=ULSOptionsLibrary::LoadOptions();
    const float Weight=Options.FirstPersonSwordMotion;
    const float Size=Options.FirstPersonSwordSize;
    const FVector AuthoredAnchor=S->FirstPersonViewOffset.ContainsNaN()?FVector(80,30,-29):S->FirstPersonViewOffset;
    const FVector Anchor(AuthoredAnchor.X,Options.FirstPersonSwordRightCM,-Options.FirstPersonSwordDownCM);
    FVector Neutral=S->FirstPersonViewDirection.ContainsNaN()?FVector::ZeroVector:S->FirstPersonViewDirection.GetSafeNormal();
    if(Neutral.IsNearlyZero())Neutral=FVector(.55,-.30,.78).GetSafeNormal();
    const FVector Motion=(Local.GetLocation()-ReferencePosition)*Weight;
    FVector2D ViewportSize(16,9);
    if(auto* World=GetWorld())if(auto* VP=World->GetGameViewport())VP->GetViewportSize(ViewportSize);
    const double Aspect=ViewportSize.Y>0.?ViewportSize.X/ViewportSize.Y:16./9.;
    const auto F=LS::Viewmodel::MakeFrustum(Camera->FirstPersonFieldOfView,Aspect);
    const FVector Moved=Anchor+FVector(
        FMath::Clamp(Motion.X,-16.,16.),FMath::Clamp(Motion.Y,-42.,42.),FMath::Clamp(Motion.Z,-36.,36.));
    // The rest pose stays in frame. During the authored attack, the blade can
    // naturally leave frame; forcing every tip inside caused discontinuous cuts.
    const FVector Grip=bCombatMotionActive?FVector(FMath::Clamp(Moved.X,55.,125.),Moved.Y,Moved.Z)
        :FromMath(LS::Viewmodel::FitGrip(ToMath(Moved),F));
    const FQuat NeutralRotation=FRotationMatrix::MakeFromZ(Neutral).ToQuat();
    const FQuat Delta=(Local.GetRotation()*ReferenceRotation.Inverse()).GetNormalized();
    const FQuat ActualRotation=(Delta*NeutralRotation).GetNormalized();
    // Don't slerp from a fixed neutral rotation every frame (flips around 180 degrees).
    // Follow the evaluated quaternion from the previous displayed quaternion.
    const FQuat Desired=Weight>0.f?ActualRotation:NeutralRotation;
    if(!bHasDisplayedRotation){DisplayedRotation=Desired;bHasDisplayedRotation=true;}
    else
    {
        const double Rate=bCombatMotionActive?40.+160.*Weight:22.+28.*Weight;
        const double Follow=1.-FMath::Exp(-Rate*FMath::Clamp(static_cast<double>(DeltaTime),0.,.1));
        DisplayedRotation=FQuat::Slerp(DisplayedRotation,Desired,Follow).GetNormalized();
    }
    SetRelativeLocationAndRotation(Grip,DisplayedRotation);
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
