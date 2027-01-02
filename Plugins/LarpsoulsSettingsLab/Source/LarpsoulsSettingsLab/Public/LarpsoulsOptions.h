#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LarpsoulsOptions.generated.h"

UENUM(BlueprintType)
enum class ELSGraphicsProfile : uint8 { Laptop, Cinematic };

UENUM(BlueprintType)
enum class ELSChargeInputMode : uint8 { DedicatedKey, HoldLMB, LegacyChord };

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
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Graphics",meta=(ClampMin="0",ClampMax="500"))
    int32 MaxFPS = 60;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental",meta=(ClampMin="0.25",ClampMax="1.0"))
    float ExperimentalTimeScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental",meta=(ClampMin="0.7",ClampMax="1.65"))
    float ExperimentalSlashSeconds = 1.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ExperimentalBacktrackMS = 80.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") bool bClashInitiative = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashPlayerMass = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashEnemyMass = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashMomentum = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashPhase = 0.12f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashDead = 0.12f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashRecoil = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashFastMS = 140.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashNeutralMS = 220.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental") float ClashSlowMS = 420.0f;
    // Visual-only, local camera impact settings. Zero intensity disables the effect.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float ImpactShakeIntensity = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 ImpactShakeDurationMS = 130;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    bool bImpactShakeOnSurfaces = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float FirstPersonSwordSize = 0.72f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float FirstPersonSwordMotion = 0.75f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float FirstPersonSwordRightCM = 30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float FirstPersonSwordDownCM = 29.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float PlayerHudLength = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 ParryWindowMS = 220;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental",meta=(ClampMin="0",ClampMax="120"))
    float ParryAssistRadiusCM = 90.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 ParryStunMS = 850;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental",meta=(ClampMin="60",ClampMax="600"))
    int32 HitReactionMS = 180;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 DashDistanceCM = 350;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 DashStaminaCost = 14;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float MovementSpeedMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float SprintMultiplier = 1.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 SprintStaminaPerSecond = 10;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float SwordReachMultiplier = 1.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float SwordHitboxRadiusCM = 6.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float EnemyKnockbackCM = 65.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float HealthRegenPerSecond = .25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float HealthRegenDelaySeconds = 4.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 SkillMinimumChargeMS = 250;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    int32 SkillFullChargeMS = 750;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Experimental")
    float ParryFeedbackIntensity = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Controls")
    ELSChargeInputMode ChargeInputMode=ELSChargeInputMode::HoldLMB;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Audio")
    float SwordSwingVolume = .7f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Audio")
    float SwordImpactVolume = .8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Audio")
    float SwordChargeVolume = .55f;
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
    static bool ApplyFrameRateLimit(int32 Limit);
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
