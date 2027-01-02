#include "LSPrecisionMouseModifier.h"
#include "LarpsoulsOptions.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FInputActionValue ULSPrecisionMouseModifier::ModifyRaw_Implementation(
    const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime)
{
    (void)PlayerInput;
    (void)DeltaTime;
    if (CurrentValue.GetValueType() != EInputActionValueType::Axis2D) return CurrentValue;
    const FVector2D Counts = CurrentValue.Get<FVector2D>();
    FVector2D Degrees;
    if (!ULSOptionsLibrary::MapRawMouseCounts(ULSOptionsLibrary::LoadOptions(), Counts, Degrees))
        return FInputActionValue(FVector2D::ZeroVector);
    // No frame-time scaling: each mouse count contributes the same rotation.
    if (!Counts.IsNearlyZero() && FParse::Param(FCommandLine::Get(), TEXT("LSMouseTrace")))
    {
        static int32 Samples = 0;
        if (Samples++ < 8) UE_LOG(LogTemp, Log, TEXT("LSMouseTrace counts=(%.3f,%.3f) degrees=(%.6f,%.6f)"), Counts.X, Counts.Y, Degrees.X, Degrees.Y);
    }
    return FInputActionValue(Degrees);
}

