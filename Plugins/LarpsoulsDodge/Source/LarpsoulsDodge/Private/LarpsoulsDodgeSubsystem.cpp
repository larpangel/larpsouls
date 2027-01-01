#include "LarpsoulsDodgeSubsystem.h"
#include "LarpsoulsDodgeSettings.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/RootMotionSource.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, LarpsoulsDodge)

bool ULarpsoulsDodgeSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE || Type == EWorldType::GamePreview;
}

TStatId ULarpsoulsDodgeSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULarpsoulsDodgeSubsystem, STATGROUP_Tickables);
}

void ULarpsoulsDodgeSubsystem::CancelMotion()
{
    if (MotionId && Owner.IsValid())
    {
        if (auto* Move = Owner->GetCharacterMovement())
        {
            Move->RemoveRootMotionSourceByID(MotionId);
        }
    }
    MotionId = 0;
}

void ULarpsoulsDodgeSubsystem::Deinitialize()
{
    CancelMotion();
    Owner.Reset();
    Clock.Reset();
    Super::Deinitialize();
}

void ULarpsoulsDodgeSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() != NM_Standalone) { return; }
    const auto* Settings = GetDefault<ULarpsoulsDodgeSettings>();
    auto* PC = World->GetFirstPlayerController();
    auto* Character = Settings->bEnabled && IsValid(PC) && PC->IsLocalController()
        ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
    if (!IsValid(Character) || Owner.Get() != Character)
    {
        CancelMotion();
        Clock.Reset();
        Owner = Character;
    }
    if (!IsValid(Character) || PC->IsPaused()) { return; }

    const double Now = World->GetTimeSeconds();
    auto* Move = Character->GetCharacterMovement();
    if (!IsValid(Move) || !Move->IsMovingOnGround() || Character->GetCurrentMontage() ||
        PC->GetViewTarget() != Character || PC->IsMoveInputIgnored() || !Character->InputEnabled())
    {
        // An interrupt stops displacement, but keeps the original cooldown.
        CancelMotion();
        return;
    }
    if (MotionId && !Move->GetRootMotionSourceByID(MotionId).IsValid()) { MotionId = 0; }
    if (MotionId || Move->HasRootMotionSources() || !Settings->DodgeKey.IsValid() ||
        !PC->WasInputKeyJustPressed(Settings->DodgeKey)) { return; }

    // Enhanced Input already transformed the movement into world space.
    FVector Direction = Character->GetLastMovementInputVector().GetSafeNormal2D();
    if (Direction.IsNearlyZero()) { Direction = -Character->GetActorForwardVector().GetSafeNormal2D(); }
    if (Direction.ContainsNaN() || Direction.IsNearlyZero() ||
        !FMath::IsFinite(Settings->DistanceCm) || Settings->DistanceCm < 1.f ||
        Settings->DistanceCm > 1000.f || Settings->Duration < 0.05f || Settings->Duration > 2.f ||
        Settings->Recovery > 5.f || !Clock.TryStart(Now, Settings->Duration, Settings->Recovery)) { return; }

    auto Source = MakeShared<FRootMotionSource_ConstantForce>();
    Source->InstanceName = TEXT("LarpsoulsDodge");
    Source->Priority = 500;
    Source->AccumulateMode = ERootMotionAccumulateMode::Override;
    Source->Duration = Settings->Duration;
    Source->Force = Direction * (Settings->DistanceCm / Settings->Duration);
    Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
    Source->FinishVelocityParams.ClampVelocity = Move->GetMaxSpeed();
    MotionId = Move->ApplyRootMotionSource(Source);
    if (!MotionId) { Clock.Reset(); }
}
