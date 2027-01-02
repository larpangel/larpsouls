#pragma once
#include "InputModifiers.h"
#include "LSPrecisionMouseModifier.generated.h"

// Append after the template's Y-axis negate. Input must be unsmoothed mouse counts.
UCLASS(meta=(DisplayName="Larpsouls CS2 Mouse Match"))
class LARPSOULSSETTINGSLAB_API ULSPrecisionMouseModifier : public UInputModifier
{
    GENERATED_BODY()
protected:
    virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput,
        FInputActionValue CurrentValue, float DeltaTime) override;
};

