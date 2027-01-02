#pragma once
#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "LSFirstPersonSwordViewModel.generated.h"

class UCameraComponent;
class UPrimitiveComponent;

// Camera-space display only. Source stays attached to the real hand and
// continues to provide all gameplay collision and weapon timing.
UCLASS()
class ULSFirstPersonSwordViewModel : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    ULSFirstPersonSwordViewModel();
    void InitializePresentation(UStaticMeshComponent* WorldSword,USkeletalMeshComponent* CharacterMesh,UPrimitiveComponent* WorldTrail);
    void SetCombatMotionActive(bool Active){bCombatMotionActive=Active;}
    // Presentation only. Future inventory/equipment code calls this when a
    // visible item is equipped in the offhand (not merely in inventory).
    void SetOffhandEquipped(bool Equipped){bOffhandEquipped=Equipped;}
    void ShutdownPresentation();
    virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
protected:
    virtual void OnUnregister() override;
private:
    UCameraComponent* FindPresentationCamera() const;
    void RestoreWorldVisibility();
    void SuppressWorldVisibility();
    bool UpdateNativePoseCopy(UCameraComponent* Camera,UStaticMeshComponent* Source,USkeletalMeshComponent* Mesh);
    void ReleaseNativePoseCopy();
    void UpdateOffhandVisibility(USkeletalMeshComponent* Copy);
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> NativePoseMesh;
    TWeakObjectPtr<UCameraComponent> NativeCamera;
    bool bNativeAttempted=false,bNativeActive=false,bOffhandEquipped=false;
    float NativeOldScale=.25f,NativeOldFov=90.f;
    TWeakObjectPtr<UStaticMeshComponent> SourceSword;
    TWeakObjectPtr<USkeletalMeshComponent> PoseMesh;
    TWeakObjectPtr<UPrimitiveComponent> SourceTrail;
    EVisibilityBasedAnimTickOption OldPoseTick=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    bool bPoseTickOwned=false,bSuppressWorld=false,bOldSwordOwnerNoSee=false,bOldTrailOwnerNoSee=false;
    bool bCombatMotionActive=false,bHasReference=false;
    FVector ReferencePosition=FVector::ZeroVector;
    FQuat ReferenceRotation=FQuat::Identity;
    FQuat DisplayedRotation=FQuat::Identity;
    bool bHasDisplayedRotation=false;
};
