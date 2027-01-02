#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "LarpsoulsCameraSettings.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Larpsouls Camera Lab"))
class LARPSOULSCAMERALAB_API ULarpsoulsCameraSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    virtual FName GetCategoryName() const override { return FName(TEXT("Plugins")); }

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Camera Experiment")
    bool bEnableCameraExperiment = true;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Camera Experiment")
    FKey ToggleKey = EKeys::V;

    // Relative to the pawn root (capsule for the current mannequin).
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="First Person")
    FVector FirstPersonOffset = FVector(15.0, 0.0, 64.0);

    // Independent backward framing adjustment along the pawn root's forward axis.
    // 0 restores the previous placement; positive values keep a capsule inset when available.
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="First Person", meta=(ClampMin="0.0",ClampMax="30.0",Units="cm"))
    float FirstPersonPullbackCm = 18.0f;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="First Person", meta=(ClampMin="60.0",ClampMax="120.0"))
    float FirstPersonFOV = 90.0f;

    // Placeholder mannequin only: prevent looking from inside the head.
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="First Person")
    bool bHideLocalCharacterMesh = false;
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="First Person")
    bool bHideHeadOnly = true;
};

