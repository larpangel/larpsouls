#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DodgeClock.h"
#include "LarpsoulsDodgeSubsystem.generated.h"

class ACharacter;

UCLASS()
class ULarpsoulsDodgeSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual void Deinitialize() override;
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
    void CancelMotion();
    FDodgeClock Clock;
    TWeakObjectPtr<ACharacter> Owner;
    uint16 MotionId = 0;
};
