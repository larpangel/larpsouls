#include "LarpsoulsCameraSubsystem.h"
#include "LarpsoulsCameraSettings.h"
#include "LSCameraFramingMath.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

DEFINE_LOG_CATEGORY_STATIC(LogLarpsoulsCamera, Log, All);

bool ULarpsoulsCameraSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::GamePreview;
}

TStatId ULarpsoulsCameraSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULarpsoulsCameraSubsystem, STATGROUP_Tickables);
}

APlayerController* ULarpsoulsCameraSubsystem::FindLocalController() const
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_DedicatedServer) { return nullptr; }
    APlayerController* PC = World->GetFirstPlayerController();
    return IsValid(PC) && PC->IsLocalController() ? PC : nullptr;
}

void ULarpsoulsCameraSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const auto* Settings = GetDefault<ULarpsoulsCameraSettings>();
    APlayerController* PC = FindLocalController();

    // Restore on possession changes, death/respawn, cutscenes, or disabling the experiment.
    if (FirstPersonCamera && (!IsValid(FirstPersonCamera) || !CameraOwner.IsValid() || !PC ||
        PC->GetPawn() != CameraOwner.Get() || PC->GetViewTarget() != CameraOwner.Get() ||
        !Settings->bEnableCameraExperiment))
    {
        RestoreThirdPerson();
    }
    if (PC && Settings->bEnableCameraExperiment && !PC->IsPaused() &&
        Settings->ToggleKey.IsValid() && PC->WasInputKeyJustPressed(Settings->ToggleKey))
    {
        TogglePerspective();
    }
}

bool ULarpsoulsCameraSubsystem::TogglePerspective()
{
    if (FirstPersonCamera)
    {
        RestoreThirdPerson();
        return true;
    }
    return GetDefault<ULarpsoulsCameraSettings>()->bEnableCameraExperiment &&
        BeginFirstPerson(FindLocalController());
}

bool ULarpsoulsCameraSubsystem::BeginFirstPerson(APlayerController* PC)
{
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn) || PC->GetViewTarget() != Pawn || !Pawn->GetRootComponent()) { return false; }

    TInlineComponentArray<UCameraComponent*> Cameras(Pawn);
    UCameraComponent* ActiveCamera = nullptr;
    for (UCameraComponent* Camera : Cameras)
    {
        if (IsValid(Camera) && Camera->IsActive())
        {
            if (ActiveCamera) { return false; }  // Do not guess if multiple cameras are active.
            ActiveCamera = Camera;
        }
    }
    if (!ActiveCamera) { return false; }

    const auto* Settings = GetDefault<ULarpsoulsCameraSettings>();
    if (Settings->FirstPersonOffset.ContainsNaN() || !FMath::IsFinite(Settings->FirstPersonFOV) ||
        !FMath::IsFinite(Settings->FirstPersonPullbackCm)) { return false; }

    // Keep the eye anchored to the capsule rather than the animated head so
    // locomotion/attack pose changes cannot shake or rotate the precision view.
    double CapsuleRadius = 0.0;
    double CapsuleHalfHeight = 0.0;
    if (const ACharacter* Character = Cast<ACharacter>(Pawn))
    {
        if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
            Capsule && Pawn->GetRootComponent() == Capsule)
        {
            CapsuleRadius = Capsule->GetUnscaledCapsuleRadius();
            CapsuleHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
        }
    }
    const FVector BaseOffset = Settings->FirstPersonOffset.GetClampedToMaxSize(200.0);
    const auto FramedOffset = LS::CameraFraming::ComputeEyeOffset(
        {BaseOffset.X, BaseOffset.Y, BaseOffset.Z}, Settings->FirstPersonPullbackCm,
        CapsuleRadius, CapsuleHalfHeight);
    const FVector EyeOffset(FramedOffset.X, FramedOffset.Y, FramedOffset.Z);
    UCameraComponent* NewCamera = NewObject<UCameraComponent>(Pawn);
    if (!IsValid(NewCamera)) { return false; }
    NewCamera->SetAutoActivate(false);
    NewCamera->SetupAttachment(Pawn->GetRootComponent());
    NewCamera->SetRelativeLocation(EyeOffset);
    NewCamera->SetRelativeRotation(FRotator::ZeroRotator);
    NewCamera->bUsePawnControlRotation = true;
    NewCamera->SetFieldOfView(FMath::Clamp(Settings->FirstPersonFOV, 60.0f, 120.0f));
    if (Settings->bUseFirstPersonPresentation)
    {
        // UE first-person rendering affects only tagged viewmodel primitives, not
        // scene FOV, raw input, control rotation or the real weapon's transform.
        NewCamera->ComponentTags.AddUnique(TEXT("LS_FirstPersonPresentation"));
        NewCamera->bEnableFirstPersonFieldOfView = true;
        NewCamera->FirstPersonFieldOfView = FMath::IsFinite(Settings->FirstPersonWeaponFOV)
            ? FMath::Clamp(Settings->FirstPersonWeaponFOV, 60.0f, 120.0f) : 90.0f;
        NewCamera->bEnableFirstPersonScale = true;
        NewCamera->FirstPersonScale = FMath::IsFinite(Settings->FirstPersonWeaponDepthScale)
            ? FMath::Clamp(Settings->FirstPersonWeaponDepthScale, .22f, .5f) : .25f;
    }
    Pawn->AddInstanceComponent(NewCamera);
    NewCamera->RegisterComponent();
    if (!NewCamera->IsRegistered())
    {
        Pawn->RemoveInstanceComponent(NewCamera);
        NewCamera->DestroyComponent();
        return false;
    }

    CameraOwner = Pawn;
    PreviousCamera = ActiveCamera;
    FirstPersonCamera = NewCamera;
    ActiveCamera->Deactivate();
    NewCamera->Activate(true);
    if (Settings->bUseFirstPersonPresentation || Settings->bHideLocalCharacterMesh || Settings->bHideHeadOnly)
    {
        if (ACharacter* Character = Cast<ACharacter>(Pawn))
        {
            if (USkeletalMeshComponent* Mesh = Character->GetMesh())
            {
                HiddenMesh = Mesh;
                bPreviousOwnerNoSee = Mesh->bOwnerNoSee;
                if (Settings->bUseFirstPersonPresentation || Settings->bHideLocalCharacterMesh) Mesh->SetOwnerNoSee(true);
                else if (Mesh->GetBoneIndex(TEXT("head")) != INDEX_NONE && !Mesh->IsBoneHiddenByName(TEXT("head")))
                { Mesh->HideBoneByName(TEXT("head"), PBO_None); bChangedHeadHide=true; }
            }
        }
    }
    UE_LOG(LogLarpsoulsCamera, Log, TEXT("Camera experiment: first person (eye %s, FOV %.1f)"),
        *EyeOffset.ToCompactString(), NewCamera->FieldOfView);
    return true;
}

void ULarpsoulsCameraSubsystem::RestoreThirdPerson()
{
    if (USkeletalMeshComponent* Mesh = HiddenMesh.Get()) { Mesh->SetOwnerNoSee(bPreviousOwnerNoSee); if (bChangedHeadHide) Mesh->UnHideBoneByName(TEXT("head")); }
    bChangedHeadHide=false;
    HiddenMesh.Reset();
    if (IsValid(FirstPersonCamera))
    {
        FirstPersonCamera->Deactivate();
        if (APawn* Pawn = CameraOwner.Get()) { Pawn->RemoveInstanceComponent(FirstPersonCamera.Get()); }
        FirstPersonCamera->DestroyComponent();
    }
    FirstPersonCamera = nullptr;
    if (UCameraComponent* Camera = PreviousCamera.Get()) { Camera->Activate(true); }
    PreviousCamera.Reset();
    CameraOwner.Reset();
}

void ULarpsoulsCameraSubsystem::Deinitialize()
{
    RestoreThirdPerson();
    Super::Deinitialize();
}

