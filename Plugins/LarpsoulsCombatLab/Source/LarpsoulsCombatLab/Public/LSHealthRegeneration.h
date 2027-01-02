#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "LSHealthRegeneration.generated.h"

class AActor;
class AController;
class UDamageType;
namespace larpsouls::regen { struct Clock; }

// Local player only. This does not own damage, death, or HUD presentation.
UCLASS()
class LARPSOULSCOMBATLAB_API ULSHealthRegeneration final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    static void NoteCombat(AActor* Player);
private:
    void AfterActors(UWorld* World,ELevelTick TickType,float DeltaSeconds);
    void RegisterActor(AActor* Actor);
    UFUNCTION()
    void OnDamage(AActor* DamagedActor,float Damage,const UDamageType* DamageType,AController* InstigatedBy,AActor* DamageCauser);
    void Mark(AActor* Player,double Now);
    TWeakObjectPtr<AActor> CurrentPlayer;
    TSharedPtr<larpsouls::regen::Clock> Recovery;
    TMap<TWeakObjectPtr<AActor>,double> Observed;
    FDelegateHandle SpawnedHandle,TickHandle;
    bool bScanned=false;
};
