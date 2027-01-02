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
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimInstance.h"
#include "Engine/SkeletalMesh.h"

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
void ULSFirstPersonSwordViewModel::SuppressWorldVisibility()
{
    if(bSuppressWorld)return;
    if(auto* Sword=SourceSword.Get()){bOldSwordOwnerNoSee=Sword->bOwnerNoSee;Sword->SetOwnerNoSee(true);}
    if(auto* Trail=SourceTrail.Get()){bOldTrailOwnerNoSee=Trail->bOwnerNoSee;Trail->SetOwnerNoSee(true);}
    bSuppressWorld=true;
    UE_LOG(LogTemp,Log,TEXT("LSArena: owner-only first-person sword viewmodel active"));
}
void ULSFirstPersonSwordViewModel::ReleaseNativePoseCopy()
{
    if(auto* Camera=NativeCamera.Get())
    {
        Camera->FirstPersonScale=NativeOldScale;
        Camera->FirstPersonFieldOfView=NativeOldFov;
    }
    NativeCamera.Reset();bNativeActive=false;
    if(auto* Copy=NativePoseMesh.Get())
    {
        Copy->SetVisibility(false);
        if(GetAttachParent()==Copy)DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        RemoveTickPrerequisiteComponent(Copy);
        if(auto* Owner=GetOwner())Owner->RemoveInstanceComponent(Copy);
        Copy->DestroyComponent();
    }
    NativePoseMesh=nullptr;
}
void ULSFirstPersonSwordViewModel::UpdateOffhandVisibility(USkeletalMeshComponent* Copy)
{
    if(!IsValid(Copy)||Copy!=NativePoseMesh.Get())return;
    const FName OffhandRoot(TEXT("upperarm_l"));
    if(Copy->GetBoneIndex(OffhandRoot)==INDEX_NONE)return;
    const bool bHide=GetDefault<ULSWeaponVisualSettings>()->bHideEmptyFirstPersonOffhand&&!bOffhandEquipped;
    if(bHide==Copy->IsBoneHiddenByName(OffhandRoot))return;
    if(bHide)Copy->HideBoneByName(OffhandRoot,PBO_None);
    else Copy->UnHideBoneByName(OffhandRoot);
    UE_LOG(LogTemp,Log,TEXT("LSArena: FP offhand %s"),bHide?TEXT("hidden (empty)"):TEXT("visible"));
}
bool ULSFirstPersonSwordViewModel::UpdateNativePoseCopy(UCameraComponent* Camera,UStaticMeshComponent* Source,USkeletalMeshComponent* Mesh)
{
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    if(!S->bUseFirstPersonPoseCopy)
    {ReleaseNativePoseCopy();bNativeAttempted=false;return false;}
    if(bNativeActive&&NativeCamera.Get()!=Camera)
    {ReleaseNativePoseCopy();bNativeAttempted=false;}
    if(!NativePoseMesh)
    {
        if(bNativeAttempted)return false;
        bNativeAttempted=true;
        USkeletalMesh* Asset=Mesh->GetSkeletalMeshAsset();
        UClass* AnimClass=S->FirstPersonPoseCopyClass.LoadSynchronous();
        const auto* Generated=Cast<UAnimBlueprintGeneratedClass>(AnimClass);
        if(!Asset||!Generated||Generated->GetTargetSkeleton()!=Asset->GetSkeleton()||
            !Mesh->DoesSocketExist(S->HandSocket))
        {
            UE_LOG(LogTemp,Warning,TEXT("LSArena: template FP pose-copy missing/incompatible; using sword-only fallback"));
            return false;
        }
        AActor* Owner=GetOwner();if(!Owner)return false;
        NativePoseMesh=NewObject<USkeletalMeshComponent>(Owner);
        if(!NativePoseMesh)return false;
        auto* Copy=NativePoseMesh.Get();
        Owner->AddInstanceComponent(Copy);
        Copy->SetupAttachment(Mesh);
        Copy->SetRelativeTransform(FTransform::Identity);
        Copy->SetMobility(EComponentMobility::Movable);
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->SetGenerateOverlapEvents(false);
        Copy->SetCanEverAffectNavigation(false);
        Copy->SetCastShadow(false);
        Copy->SetOnlyOwnerSee(true);Copy->SetOwnerNoSee(false);
        Copy->FirstPersonPrimitiveType=EFirstPersonPrimitiveType::FirstPerson;
        Copy->SetVisibility(false);
        Copy->SetSkeletalMeshAsset(Asset);
        for(int32 Index=0;Index<Mesh->GetNumMaterials();++Index)Copy->SetMaterial(Index,Mesh->GetMaterial(Index));
        Copy->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Copy->bEnableUpdateRateOptimizations=false;
        // ABP_FP_Copy reads the attached source mesh's evaluated pose. The
        // stock template Control Rig does the presentation warp, not gameplay.
        Copy->SetAnimInstanceClass(AnimClass);
        Copy->AddTickPrerequisiteComponent(Mesh);
        Copy->RegisterComponent();
        if(!Copy->IsRegistered()||!Copy->DoesSocketExist(S->HandSocket))
        {ReleaseNativePoseCopy();return false;}
        Copy->SetComponentTickEnabled(true);
        AddTickPrerequisiteComponent(Copy);
        if(Copy->GetBoneIndex(TEXT("head"))!=INDEX_NONE)Copy->HideBoneByName(TEXT("head"),PBO_None);
        UpdateOffhandVisibility(Copy);
        // Wait for its first normal animation evaluation before drawing it.
        return false;
    }
    auto* Copy=NativePoseMesh.Get();
    if(!IsValid(Copy)||!Copy->IsRegistered()||!Copy->GetAnimInstance()||
        Copy->GetAttachParent()!=Mesh||Copy->GetSkeletalMeshAsset()!=Mesh->GetSkeletalMeshAsset()||
        !Copy->DoesSocketExist(S->HandSocket))
    {
        UE_LOG(LogTemp,Warning,TEXT("LSArena: native FP copy-pose initialization lost; using sword-only fallback"));
        ReleaseNativePoseCopy();return false;
    }
    if((GetAttachParent()!=Copy||GetAttachSocketName()!=S->HandSocket)&&
        !AttachToComponent(Copy,FAttachmentTransformRules::KeepRelativeTransform,S->HandSocket))
    {ReleaseNativePoseCopy();return false;}
    // Same grip, orientation and size as the actual hand-bound weapon. This
    // representation has no input, collision, damage or separate attack clock.
    SetRelativeTransform(Source->GetRelativeTransform());
    UpdateOffhandVisibility(Copy);
    for(int32 Index=0;Index<Mesh->GetNumMaterials();++Index)
        if(Copy->GetMaterial(Index)!=Mesh->GetMaterial(Index))Copy->SetMaterial(Index,Mesh->GetMaterial(Index));
    const FLSOptions O=ULSOptionsLibrary::LoadOptions();
    const FVector CameraShift=Camera->GetComponentQuat().RotateVector(
        FVector(0.,(O.FirstPersonSwordRightCM-30.f)*.5,-(O.FirstPersonSwordDownCM-29.f)*.5));
    const FVector LocalShift=Mesh->GetComponentTransform().InverseTransformVector(CameraShift);
    const FVector AuthoredShift=S->FirstPersonCopyMeshOffset.ContainsNaN()?FVector::ZeroVector:
        S->FirstPersonCopyMeshOffset.GetClampedToMaxSize(25.);
    Copy->SetRelativeLocation(AuthoredShift+LocalShift);
    if(!bNativeActive)
    {
        NativeCamera=Camera;NativeOldScale=Camera->FirstPersonScale;
        NativeOldFov=Camera->FirstPersonFieldOfView;
        bNativeActive=true;
        UE_LOG(LogTemp,Log,TEXT("LSArena: template FP pose-copy active (%s, exact %s grip)"),
            *Copy->GetAnimInstance()->GetClass()->GetName(),*S->HandSocket.ToString());
    }
    // Scale BOTH the pose mesh and its held weapon using UE first-person
    // rendering. Larger depth scale avoids clipping real near-eye arm geometry.
    Camera->FirstPersonScale=FMath::IsFinite(S->FirstPersonCopyDepthScale)?
        FMath::Clamp(S->FirstPersonCopyDepthScale,.4f,1.f):.60f;
    const double Ratio=.72/static_cast<double>(O.FirstPersonSwordSize);
    const double Half=FMath::DegreesToRadians(static_cast<double>(NativeOldFov)*.5);
    const double Adjusted=FMath::RadiansToDegrees(2.*FMath::Atan(FMath::Tan(Half)*Ratio));
    Camera->FirstPersonFieldOfView=static_cast<float>(FMath::Clamp(Adjusted,60.,120.));
    bHasDisplayedRotation=false;
    SuppressWorldVisibility();Copy->SetVisibility(true);SetVisibility(true);
    return true;
}
void ULSFirstPersonSwordViewModel::ShutdownPresentation()
{
    ReleaseNativePoseCopy();bNativeAttempted=false;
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
    {ReleaseNativePoseCopy();bNativeAttempted=false;RestoreWorldVisibility();SetVisibility(false);return;}
    const auto* S=GetDefault<ULSWeaponVisualSettings>();
    // Read the evaluated socket, not a second combat clock. Actor-relative
    // transform excludes root motion/turning so viewmodel cannot alter aim.
    const FTransform Local=(Sword->GetRelativeTransform()*Mesh->GetSocketTransform(S->HandSocket,RTS_World))
        .GetRelativeTransform(Owner->GetActorTransform());
    if(Local.ContainsNaN()){ReleaseNativePoseCopy();bNativeAttempted=false;RestoreWorldVisibility();SetVisibility(false);return;}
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
        ReleaseNativePoseCopy();bNativeAttempted=false;
        RestoreWorldVisibility();SetVisibility(false);bHasDisplayedRotation=false;
        if(GetAttachParent()!=Owner->GetRootComponent()&&Owner->GetRootComponent())
            AttachToComponent(Owner->GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
        return;
    }
    if(GetStaticMesh()!=Sword->GetStaticMesh())SetStaticMesh(Sword->GetStaticMesh());
    for(int32 Index=0;Index<Sword->GetNumMaterials();++Index)
        if(GetMaterial(Index)!=Sword->GetMaterial(Index))SetMaterial(Index,Sword->GetMaterial(Index));
    if(UpdateNativePoseCopy(Camera,Sword,Mesh))return;
    if(GetAttachParent()!=Camera&&!AttachToComponent(Camera,FAttachmentTransformRules::KeepRelativeTransform))
    {RestoreWorldVisibility();SetVisibility(false);return;}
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
    SuppressWorldVisibility();SetVisibility(true);
}
