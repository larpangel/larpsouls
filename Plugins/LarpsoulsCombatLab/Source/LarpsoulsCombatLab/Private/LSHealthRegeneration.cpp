#include "LSHealthRegeneration.h"
#include "LarpsoulsOptions.h"
#include "larpsouls/health_regen.hpp"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UObject/UnrealType.h"
#include <cmath>

DEFINE_LOG_CATEGORY_STATIC(LogLSHealthRegen,Log,All);
namespace LSHealthRegen
{
bool IsNamedClass(AActor* Actor,const TCHAR* Expected)
{
    if(!Actor)return false;
    for(const UClass* C=Actor->GetClass();C;C=C->GetSuperClass())if(C->GetName()==Expected)return true;
    return false;
}
bool Relevant(AActor* Actor)
{
    return IsNamedClass(Actor,TEXT("BP_CombatCharacter_C"))||
           IsNamedClass(Actor,TEXT("BP_CombatEnemy_C"))||
           IsNamedClass(Actor,TEXT("BP_Combat_DamageableBox_C"));
}
AActor* LocalPlayer(UWorld* World)
{
    if(!World||World->GetNetMode()!=NM_Standalone)return nullptr;
    const auto* PC=World->GetFirstPlayerController();
    AActor* Pawn=IsValid(PC)&&PC->IsLocalController()?PC->GetPawn():nullptr;
    return IsValid(Pawn)&&!Pawn->IsActorBeingDestroyed()&&IsNamedClass(Pawn,TEXT("BP_CombatCharacter_C"))?Pawn:nullptr;
}
FString Canonical(const FString& Name)
{
    FString Out;
    for(TCHAR C:Name)if(FChar::IsAlnum(C))Out.AppendChar(FChar::ToLower(C));
    return Out;
}
struct HealthFields
{
    FNumericProperty* Current=nullptr;
    FNumericProperty* Max=nullptr;
    explicit HealthFields(AActor* A)
    {
        if(!IsValid(A))return;
        for(TFieldIterator<FNumericProperty> It(A->GetClass());It;++It)
        {
            if(It->IsEnum())continue;
            const FString Name=Canonical(It->GetName());
            if(Name==TEXT("currenthp"))Current=*It;
            if(Name==TEXT("maxhp")||(!Max&&Name==TEXT("maxhealth")))Max=*It;
        }
    }
    static double Read(const FNumericProperty* N,AActor* A)
    {
        if(!N||!IsValid(A))return -1.;
        const void* V=N->ContainerPtrToValuePtr<void>(A);
        return N->IsFloatingPoint()?N->GetFloatingPointPropertyValue(V):static_cast<double>(N->GetSignedIntPropertyValue(V));
    }
    double HP(AActor* A) const {return Read(Current,A);}
    double Maximum(AActor* A) const {return Read(Max,A);}
    double Write(AActor* A,double Before,double Target,double Maximum) const
    {
        if(!Current||!IsValid(A)||A->IsActorBeingDestroyed()||!FMath::IsFinite(Target)||
            !FMath::IsFinite(Maximum)||Before<=0.||Target<=Before||Target>Maximum||Maximum>1000000.)return Before;
        void* V=Current->ContainerPtrToValuePtr<void>(A);
        if(Current->IsInteger())
        {
            const int64 Value=static_cast<int64>(std::floor(Target));
            if(Value<=Before||!Current->CanHoldValue(Value))return Before;
            Current->SetIntPropertyValue(V,Value);
        }
        else if(Current->IsFloatingPoint())
        {
            // Quantize to the exact property type and round down at cap,
            // preserving carry in the clock for tiny unrepresentable steps.
            if(CastField<FFloatProperty>(Current))
            {
                float Packed=static_cast<float>(Target);
                if(static_cast<double>(Packed)>Maximum)Packed=std::nextafterf(Packed,0.f);
                Target=static_cast<double>(Packed);
            }
            if(Target<=Before||!Current->CanHoldValue(Target))return Before;
            Current->SetFloatingPointPropertyValue(V,Target);
        }
        return HP(A);
    }
};
}
bool ULSHealthRegeneration::DoesSupportWorldType(EWorldType::Type Type) const
{return Type==EWorldType::Game||Type==EWorldType::PIE;}

void ULSHealthRegeneration::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Recovery=MakeShared<larpsouls::regen::Clock>();
    SpawnedHandle=GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this,&ULSHealthRegeneration::RegisterActor));
    TickHandle=FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&ULSHealthRegeneration::AfterActors);
}
void ULSHealthRegeneration::Deinitialize()
{
    if(TickHandle.IsValid())FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
    if(SpawnedHandle.IsValid()&&GetWorld())GetWorld()->RemoveOnActorSpawnedHandler(SpawnedHandle);
    for(const auto& Pair:Observed)if(auto* A=Pair.Key.Get())A->OnTakeAnyDamage.RemoveDynamic(this,&ULSHealthRegeneration::OnDamage);
    Observed.Reset();Recovery.Reset();CurrentPlayer.Reset();
    Super::Deinitialize();
}
void ULSHealthRegeneration::RegisterActor(AActor* Actor)
{
    if(!IsValid(Actor)||Actor->GetWorld()!=GetWorld()||GetWorld()->GetNetMode()!=NM_Standalone||!LSHealthRegen::Relevant(Actor))return;
    const TWeakObjectPtr<AActor> Key(Actor);
    if(Observed.Contains(Key))return;
    Observed.Add(Key,LSHealthRegen::HealthFields(Actor).HP(Actor));
    Actor->OnTakeAnyDamage.AddUniqueDynamic(this,&ULSHealthRegeneration::OnDamage);
}
void ULSHealthRegeneration::Mark(AActor* Player,double Now)
{
    if(!Recovery||!IsValid(Player)||Player!=LSHealthRegen::LocalPlayer(GetWorld()))return;
    if(CurrentPlayer.Get()!=Player){CurrentPlayer=Player;Recovery->reset(Now);}
    Recovery->note(Now);
}
void ULSHealthRegeneration::NoteCombat(AActor* Player)
{
    if(!IsValid(Player))return;
    auto* World=Player->GetWorld();
    if(!World||World->GetNetMode()!=NM_Standalone)return;
    if(auto* Sys=World->GetSubsystem<ULSHealthRegeneration>())Sys->Mark(Player,World->GetTimeSeconds());
}
void ULSHealthRegeneration::OnDamage(AActor* DamagedActor,float Damage,const UDamageType* DamageType,AController* InstigatedBy,AActor* DamageCauser)
{
    (void)DamageType;
    if(!FMath::IsFinite(Damage)||Damage<=0.f)return;
    auto* World=GetWorld();auto* Player=LSHealthRegen::LocalPlayer(World);
    if(!Player)return;
    if(DamagedActor==Player||DamageCauser==Player||(InstigatedBy&&InstigatedBy->GetPawn()==Player))
        Mark(Player,World->GetTimeSeconds());
    // Built-in ReceiveAnyDamage executes before multicast. Record actual
    // health now; fallback observation catches direct Blueprint HP writes.
    if(auto* Previous=Observed.Find(TWeakObjectPtr<AActor>(DamagedActor)))
    {
        const double HP=LSHealthRegen::HealthFields(DamagedActor).HP(DamagedActor);
        if(HP>=0.&&FMath::IsFinite(HP))*Previous=HP;
    }
}
void ULSHealthRegeneration::AfterActors(UWorld* World,ELevelTick TickType,float DeltaSeconds)
{
    if(World!=GetWorld()||!World||World->GetNetMode()!=NM_Standalone||TickType!=LEVELTICK_All||
        !FMath::IsFinite(DeltaSeconds)||DeltaSeconds<=0.f||!World->HasBegunPlay()||!Recovery)return;
    if(!bScanned){for(TActorIterator<AActor> It(World);It;++It)RegisterActor(*It);bScanned=true;}
    auto* Player=LSHealthRegen::LocalPlayer(World);
    if(!Player){CurrentPlayer.Reset();Recovery->reset(World->GetTimeSeconds());return;}
    const auto* PC=World->GetFirstPlayerController();if(!PC||PC->IsPaused())return;
    const double Now=World->GetTimeSeconds();
    if(CurrentPlayer.Get()!=Player){CurrentPlayer=Player;Recovery->reset(Now);}
    RegisterActor(Player);
    for(auto It=Observed.CreateIterator();It;++It)
    {
        auto* Actor=It.Key().Get();if(!IsValid(Actor)){It.RemoveCurrent();continue;}
        const double HP=LSHealthRegen::HealthFields(Actor).HP(Actor);
        // Conservative fallback: the stock arena enemies target only the
        // player. Any detected loss from a combat actor delays healing;
        // never infers combat from spawn, HP increases, or unrelated props.
        if(HP>=0.&&FMath::IsFinite(HP)&&It.Value()>0.&&HP<It.Value())Recovery->note(Now);
        It.Value()=HP;
    }
    LSHealthRegen::HealthFields Fields(Player);const double Before=Fields.HP(Player),Max=Fields.Maximum(Player);
    if(!Fields.Current||!Fields.Max||!FMath::IsFinite(Before)||!FMath::IsFinite(Max)||Before<=0.||Max<=0.)
    {Recovery->reset(Now);return;}
    const auto Options=ULSOptionsLibrary::LoadOptions();
    const double Proposed=Recovery->propose(Now,Before,Max,Options.HealthRegenPerSecond,Options.HealthRegenDelaySeconds,Fields.Current->IsInteger());
    if(Proposed<=Before)return;
    const double After=Fields.Write(Player,Before,Proposed,Max);
    Recovery->applied(Before,After,Max);
    if(After>Before)
    {
        Observed.FindOrAdd(TWeakObjectPtr<AActor>(Player))=After;
        UE_LOG(LogLSHealthRegen,VeryVerbose,TEXT("Player HP regenerated %.4f -> %.4f / %.4f"),Before,After,Max);
    }
}
