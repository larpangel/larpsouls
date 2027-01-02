#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "LSWeaponVisualSettings.generated.h"
class UStaticMesh;
class UMaterialInterface;

// A replaceable visual only. Does not change collision or damage.
UCLASS(Config=Game,DefaultConfig,meta=(DisplayName="Larpsouls Sword Visual"))
class LARPSOULSCOMBATLAB_API ULSWeaponVisualSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
    UPROPERTY(Config,EditAnywhere,Category="Asset")
    TSoftObjectPtr<UStaticMesh> SwordMesh{FSoftObjectPath(TEXT("/Game/Larpsouls/Weapons/LS_TestSword/StaticMeshes/LS_TestSword.LS_TestSword"))};
    UPROPERTY(Config,EditAnywhere,Category="Asset")
    TSoftObjectPtr<UMaterialInterface> ChargeBladeMaterial{FSoftObjectPath(TEXT("/Game/Larpsouls/Weapons/M_LS_ChargeBlade.M_LS_ChargeBlade"))};
    UPROPERTY(Config,EditAnywhere,Category="Asset") FName BladeSlot=TEXT("M_LS_Blade");
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson") FName HandSocket=TEXT("hand_r");
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson") FVector HandOffset=FVector(4,0,0);
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson") FRotator HandRotation=FRotator(0,0,90);
    UPROPERTY(Config,EditAnywhere,Category="ThirdPerson",meta=(ClampMin="0.1",ClampMax="2")) float HandScale=1.f;
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson") FVector ViewOffset=FVector(65,28,-38);
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson") FRotator ViewRotation=FRotator(-18,0,-18);
    UPROPERTY(Config,EditAnywhere,Category="FirstPerson",meta=(ClampMin="0.1",ClampMax="2")) float ViewScale=.70f;
    UPROPERTY(Config,EditAnywhere,Category="Charge",meta=(ClampMin="0",ClampMax="20")) float MaxGlow=5.f;
    UPROPERTY(Config,EditAnywhere,Category="Animation",meta=(ClampMin="0.1",ClampMax="2")) float NormalSwingSeconds=.32f;
    UPROPERTY(Config,EditAnywhere,Category="Animation",meta=(ClampMin="0.1",ClampMax="3")) float SkillSwingSeconds=.65f;
};

