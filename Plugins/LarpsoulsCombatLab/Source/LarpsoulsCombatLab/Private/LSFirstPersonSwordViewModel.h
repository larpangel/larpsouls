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
    void ShutdownPresentation();
    virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
protected:
    virtual void OnUnregister() override;
private:
    UCameraComponent* FindPresentationCamera() const;
    void RestoreWorldVisibility();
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
