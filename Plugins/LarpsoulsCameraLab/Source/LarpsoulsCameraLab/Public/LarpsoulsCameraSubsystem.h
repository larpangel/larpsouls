#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LarpsoulsCameraSubsystem.generated.h"

class APawn;
class APlayerController;
class UCameraComponent;
class USkeletalMeshComponent;

UCLASS()
class LARPSOULSCAMERALAB_API ULarpsoulsCameraSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Tick(float DeltaTime) override;
    virtual void Deinitialize() override;
    virtual TStatId GetStatId() const override;

    UFUNCTION(BlueprintPure, Category="Larpsouls|Camera")
    bool IsFirstPersonActive() const { return FirstPersonCamera != nullptr; }

    UFUNCTION(BlueprintCallable, Category="Larpsouls|Camera")
    bool TogglePerspective();

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    APlayerController* FindLocalController() const;
    bool BeginFirstPerson(APlayerController* Controller);
    void RestoreThirdPerson();

    TWeakObjectPtr<APawn> CameraOwner;
    TWeakObjectPtr<UCameraComponent> PreviousCamera;
    TWeakObjectPtr<USkeletalMeshComponent> HiddenMesh;
    bool bPreviousOwnerNoSee = false;
    bool bChangedHeadHide = false;

    UPROPERTY(Transient)
    TObjectPtr<UCameraComponent> FirstPersonCamera = nullptr;
};

