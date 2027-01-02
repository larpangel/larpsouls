#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LarpsoulsOptions.generated.h"

UENUM(BlueprintType)
enum class ELSGraphicsProfile : uint8 { Laptop, Cinematic };

USTRUCT(BlueprintType)
struct FLSOptions
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mouse")
    float CS2Sensitivity = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mouse")
    int32 ReferenceDPI = 800;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mouse")
    int32 ActualDPI = 800;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mouse")
    float CS2Yaw = 0.022f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mouse")
    float CS2Pitch = 0.022f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mouse")
    bool bInvertY = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
    float FOV = 90.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Graphics")
    ELSGraphicsProfile GraphicsProfile = ELSGraphicsProfile::Laptop;
    // Visual-only, local camera impact settings. Zero intensity disables the effect.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float ImpactShakeIntensity = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 ImpactShakeDurationMS = 130;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    bool bImpactShakeOnSurfaces = true;
};

// Intent-only user preferences. These are not a claim that the existing
// template look mapping or restart-required rendering settings have been wired.
UCLASS(Config=GameUserSettings)
class LARPSOULSSETTINGSLAB_API ULSOptionsStore : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Config)
    FLSOptions Options;
};

UCLASS()
class LARPSOULSSETTINGSLAB_API ULSOptionsLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="Larpsouls|Options")
    static FLSOptions LoadOptions();
    UFUNCTION(BlueprintCallable, Category="Larpsouls|Options")
    static bool SaveOptions(const FLSOptions& Options);
    UFUNCTION(BlueprintPure, Category="Larpsouls|Options")
    static bool IsValidOptions(const FLSOptions& Options);
    UFUNCTION(BlueprintPure, Category="Larpsouls|Options")
    static bool GetMouseMatch(const FLSOptions& Options,float& EDPI,float& CMPerTurn,float& YawDegreesPerCount,float& PitchDegreesPerCount);
    // Only for count-normalized mouse input, after removing previous sensitivity scaling.
    UFUNCTION(BlueprintPure, Category="Larpsouls|Options")
    static bool MapRawMouseCounts(const FLSOptions& Options,FVector2D Counts,FVector2D& Degrees);
    // Alternative adapter if the baseline test measures existing UE degrees per count.
    UFUNCTION(BlueprintPure, Category="Larpsouls|Options")
    static bool CalculateInputMultipliers(const FLSOptions& Options,float BaseYaw,float BasePitch,FVector2D& Multipliers);
};
