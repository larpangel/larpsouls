#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "LSWeaponVisualSettings.generated.h"
class UStaticMesh;
class UMaterialInterface;
class UAnimSequence;
class UAnimInstance;

// Replaceable visual, animation timing, and matching blade collision geometry.
UCLASS(Config=Game,DefaultConfig,meta=(DisplayName="Larpsouls Sword Visual"))
class LARPSOULSCOMBATLAB_API ULSWeaponVisualSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
    UPROPERTY(Config,EditAnywhere,Category="Asset")
    TSoftObjectPtr<UStaticMesh> SwordMesh{FSoftObjectPath(TEXT("/Game/Larpsouls/Weapons/LS_TestSword/StaticMeshes/LS_TestSword.LS_TestSword"))};
    UPROPERTY(Config,EditAnywhere,Category="Asset")
    TSoftObjectPtr<UMaterialInterface> ChargeBladeMaterial{FSoftObjectPath(TEXT("/Game/Larpsouls/Weapons/M_LS_VisibleEnergyBlade.M_LS_VisibleEnergyBlade"))};
    UPROPERTY(Config,EditAnywhere,Category="Asset") FName BladeSlot=TEXT("M_LS_Blade");
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson") FName HandSocket=TEXT("hand_r");
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson") FVector HandOffset=FVector(-5,0,0);
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson") FRotator HandRotation=FRotator::ZeroRotator;
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson",meta=(ClampMin="0.1",ClampMax="2")) float HandScale=1.f;
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson") FVector ViewOffset=FVector(65,28,-38);
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson") FRotator ViewRotation=FRotator(-18,0,-18);
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson",meta=(ClampMin="0.1",ClampMax="2")) float ViewScale=.70f;
    // Optional Epic template pose copy. Local template assets are installed separately.
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|PoseCopy") bool bUseFirstPersonPoseCopy=true;
    // Local only: future offhand equipment can explicitly reveal the left arm.
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|PoseCopy") bool bHideEmptyFirstPersonOffhand=true;
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|PoseCopy") TSoftClassPtr<UAnimInstance> FirstPersonPoseCopyClass{FSoftObjectPath(TEXT("/Game/FirstPerson/Anims/ABP_FP_Copy.ABP_FP_Copy_C"))};
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|PoseCopy",meta=(ClampMin=".4",ClampMax="1.0")) float FirstPersonCopyDepthScale=.60f;
    // Optional whole presentation offset in the source mesh's local coordinates.
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|PoseCopy") FVector FirstPersonCopyMeshOffset=FVector::ZeroVector;
    // Local render-only weapon framing. Independent of unused legacy ViewOffset/Scale.
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|Viewmodel") FVector FirstPersonViewOffset=FVector(80,30,-29);
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|Viewmodel") FVector FirstPersonViewDirection=FVector(.55,-.30,.78);
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|Viewmodel",meta=(ClampMin=".4",ClampMax="1.0")) float FirstPersonViewMeshScale=.72f;
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson|Viewmodel",meta=(ClampMin="0.0",ClampMax="1.0")) float FirstPersonMotionWeight=.75f;
    UPROPERTY(Config,EditAnywhere,Category="Charge",meta=(ClampMin="0",ClampMax="20")) float MaxGlow=8.f;
    UPROPERTY(Config,EditAnywhere,Category="Animation") TSoftObjectPtr<UAnimSequence> NormalAnimation{FSoftObjectPath(TEXT("/Game/Larpsouls/Animations/LS_LongSlashRun_v4.LS_LongSlashRun_v4"))};
    UPROPERTY(Config,EditAnywhere,Category="Animation") TSoftObjectPtr<UAnimSequence> SkillAnimation{FSoftObjectPath(TEXT("/Game/Larpsouls/Animations/LS_LongSkillRun_v4.LS_LongSkillRun_v4"))};
    UPROPERTY(Config,EditAnywhere,Category="Animation") TSoftObjectPtr<UAnimSequence> PlantedNormalAnimation{FSoftObjectPath(TEXT("/Game/Larpsouls/Animations/LS_LongSlashPlant_v4.LS_LongSlashPlant_v4"))};
    UPROPERTY(Config,EditAnywhere,Category="Animation") TSoftObjectPtr<UAnimSequence> PlantedSkillAnimation{FSoftObjectPath(TEXT("/Game/Larpsouls/Animations/LS_LongSkillPlant_v4.LS_LongSkillPlant_v4"))};
    UPROPERTY(Config,EditAnywhere,Category="Animation") TSoftObjectPtr<UAnimSequence> GuardAnimation{FSoftObjectPath(TEXT("/Game/Larpsouls/Animations/LS_LongGuard_v4.LS_LongGuard_v4"))};
    UPROPERTY(Config,EditAnywhere,Category="Animation") TSoftObjectPtr<UAnimSequence> ChargeGuardAnimation{FSoftObjectPath(TEXT("/Game/Larpsouls/Animations/LS_LongChargeGuard_v4.LS_LongChargeGuard_v4"))};
    UPROPERTY(Config,EditAnywhere,Category="Effects") TSoftObjectPtr<UMaterialInterface> TrailMaterial{FSoftObjectPath(TEXT("/Game/Larpsouls/Weapons/M_LS_VisibleSlashTrail.M_LS_VisibleSlashTrail"))};
    UPROPERTY(Config,EditAnywhere,Category="Effects",meta=(ClampMin=".05",ClampMax=".5")) float TrailLifetime=.22f;
    UPROPERTY(Config,EditAnywhere,Category="Animation") FName AnimationSlot=TEXT("DefaultSlot");
    UPROPERTY(Config,EditAnywhere,Category="Animation",meta=(ClampMin="0.1",ClampMax="2")) float NormalSwingSeconds=.60f;
    UPROPERTY(Config,EditAnywhere,Category="Animation",meta=(ClampMin="0.1",ClampMax="3")) float SkillSwingSeconds=.71f;
    UPROPERTY(Config,EditAnywhere,Category="Combat",meta=(ClampMin="0",ClampMax="10")) float NormalDamage=1.f;
    UPROPERTY(Config,EditAnywhere,Category="Combat",meta=(ClampMin="0",ClampMax="10")) float SkillDamage=2.f;
    UPROPERTY(Config,EditAnywhere,Category="Combat",meta=(ClampMin="1",ClampMax="15")) float BladeSweepRadius=5.f;
    // Absolute native v5 graph; unavailable assets fall back atomically to v4.
    UPROPERTY(Config,EditAnywhere,Category="Animation") bool bUseSwordV5=true;
    // Prefer the authored, locally retargeted sword pack; never publish its binaries.
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword") bool bPreferAuthoredSword=true;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword") FString AuthoredIdle=TEXT("GS_Idle");
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword") FString AuthoredNormal=TEXT("GS_Attack_A_Fast");
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword") FString AuthoredNormalAlternate=TEXT("GS_Attack_B_Fast");
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="1")) float AuthoredAlternateOpen=.19f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="1")) float AuthoredAlternateClose=.32f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin=".6",ClampMax="3")) float NormalComboResetSeconds=1.5f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="70")) float AttackAimDownDegrees=55.f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="70")) float AttackAimUpDegrees=35.f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword") FString AuthoredSkill=TEXT("GS_Attack_A_Med");
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword") FString AuthoredCharge=TEXT("GS_Attack_A_Med");
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="2")) float AuthoredChargeHoldSeconds=.024f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="1")) float AuthoredNormalOpen=.21f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0",ClampMax="1")) float AuthoredNormalClose=.36f;
    UPROPERTY(Config,EditAnywhere,Category="Authored Sword",meta=(ClampMin="0.4",ClampMax="2")) float AuthoredSkillSeconds=.98f;
    UPROPERTY(Config,EditAnywhere,Category="Combat") FVector BladeBaseLocal=FVector(0,0,13);
    UPROPERTY(Config,EditAnywhere,Category="Combat") FVector BladeTipLocal=FVector(0,0,90);
    UPROPERTY(Config,EditAnywhere,Category="Combat",meta=(ClampMin="0",ClampMax="1")) float NormalActiveOpen=.34f;
    UPROPERTY(Config,EditAnywhere,Category="Combat",meta=(ClampMin="0",ClampMax="1")) float NormalActiveClose=.61f;
    UPROPERTY(Config,EditAnywhere,Category="Combat",meta=(ClampMin="0.1",ClampMax="1")) float AttackSprintMultiplier=.88f;
};




