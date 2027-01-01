#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "LarpsoulsDodgeSettings.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Larpsouls Dodge"))
class LARPSOULSDODGE_API ULarpsoulsDodgeSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    virtual FName GetCategoryName() const override { return FName(TEXT("Plugins")); }

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Dodge")
    bool bEnabled = true;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Dodge")
    FKey DodgeKey = EKeys::LeftAlt;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="1.0", ClampMax="1000.0", Units="cm"))
    float DistanceCm = 350.0f;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0.05", ClampMax="2.0", Units="s"))
    float Duration = 0.25f;

    /** Time after the movement ends before another dodge can begin. */
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Dodge", meta=(ClampMin="0.0", ClampMax="5.0", Units="s"))
    float Recovery = 0.35f;
};
