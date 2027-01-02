#include "LSArenaHud.h"
#include "LSHudMath.h"
#include "LarpsoulsTechniqueComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CapsuleComponent.h"
#include "Components/ProgressBar.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"

namespace LSDisplay
{
double Number(ACharacter* Actor, const TCHAR* Key)
{
    for (TFieldIterator<FNumericProperty> It(Actor->GetClass()); It; ++It)
    {
        FString Name = It->GetName().Replace(TEXT(" "),TEXT("")).Replace(TEXT("_"),TEXT(""));
        if (!Name.Equals(Key, ESearchCase::IgnoreCase)) continue;
        const void* Data = It->ContainerPtrToValuePtr<void>(Actor);
        return It->IsFloatingPoint() ? It->GetFloatingPointPropertyValue(Data)
                                     : double(It->GetSignedIntPropertyValue(Data));
    }
    return NAN;
}

float Health(ACharacter* Actor)
{
    double Max = Number(Actor, TEXT("MaxHP"));
    if (!FMath::IsFinite(Max)) Max = Number(Actor, TEXT("MaxHealth"));
    return ls_hud::ratio(Number(Actor, TEXT("CurrentHP")), Max);
}

bool IsBar(const FString& Name)
{
    const FString Key = Name.ToLower().Replace(TEXT("_"),TEXT("")).Replace(TEXT(" "),TEXT(""));
    return Key.Contains(TEXT("healthbar")) || Key.Contains(TEXT("hpbar")) ||
           Key.Contains(TEXT("lifebar")) || Key.Contains(TEXT("barhealth"));
}
}

void ULSArenaHud::Suppress(UWidget* Item)
{
    if (!IsValid(Item)) return;
    if (!Hidden.Contains(Item)) Hidden.Add(Item, Item->GetVisibility());
    Item->SetVisibility(ESlateVisibility::Collapsed);
}

void ULSArenaHud::Restore()
{
    for (const auto& Pair : Hidden)
        if (UWidget* Item = Pair.Key.Get()) Item->SetVisibility(Pair.Value);
    Hidden.Reset();
}

void ULSArenaHud::NativeDestruct()
{
    Restore();
    Super::NativeDestruct();
}

void ULSArenaHud::Scan(ACharacter* Player)
{
    for (auto It = Hidden.CreateIterator(); It; ++It)
        if (!It.Key().IsValid()) It.RemoveCurrent();

    auto HideComponents = [this](ACharacter* Actor)
    {
        TInlineComponentArray<UWidgetComponent*> Components(Actor);
        for (auto* Component : Components)
            if (auto* W = Component->GetUserWidgetObject())
                if (LSDisplay::IsBar(Component->GetName()) || LSDisplay::IsBar(W->GetClass()->GetName()))
                    Suppress(W);
    };
    HideComponents(Player);
    Enemies.RemoveAll([](const FEnemy& E){ return !E.Actor.IsValid(); });
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
    {
        ACharacter* A = *It;
        for (const UClass* K = A->GetClass(); K; K = K->GetSuperClass())
        {
            if (K->GetName() != TEXT("BP_CombatEnemy_C")) continue;
            if (LSDisplay::Health(A) < 0) break;
            HideComponents(A);
            if (!Enemies.ContainsByPredicate([A](const FEnemy& E){ return E.Actor.Get() == A; }))
                Enemies.AddDefaulted_GetRef().Actor = A;
            break;
        }
    }

    TArray<UUserWidget*> Roots;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Roots, UUserWidget::StaticClass(), true);
    for (UUserWidget* Root : Roots)
    {
        if (Root == this || Root->GetOwningPlayer() != GetOwningPlayer()) continue;
        if (LSDisplay::IsBar(Root->GetClass()->GetName())) Suppress(Root);
        else if (Root->WidgetTree)
            Root->WidgetTree->ForEachWidget([this](UWidget* Child)
            {
                if (LSDisplay::IsBar(Child->GetClass()->GetName()) ||
                    (Child->IsA<UProgressBar>() && LSDisplay::IsBar(Child->GetName())))
                    Suppress(Child);
            });
    }
}

void ULSArenaHud::Stop(TWeakObjectPtr<ULSArenaHud>& SlotRef)
{
    if (auto* W = SlotRef.Get())
    {
        W->Restore();
        W->RemoveFromParent();
    }
    SlotRef.Reset();
}

void ULSArenaHud::Sync(TWeakObjectPtr<ULSArenaHud>& SlotRef, APlayerController* PC,
    ACharacter* Player, ULarpsoulsTechniqueComponent* Pool, ACharacter* Target, float Dt)
{
    const auto* S = GetDefault<ULSArenaHudSettings>();
    const float H = LSDisplay::Health(Player);
    const float P = IsValid(Pool) ? ls_hud::ratio(Pool->GetStaminaPoints(), Pool->Tuning.CapacityPoints) : -1;
    if (!S->bEnabled || H < 0 || P < 0 || !PC->GetWorld()->GetGameViewport())
    {
        Stop(SlotRef);
        return;
    }
    auto* W = SlotRef.Get();
    if (!W || !W->IsInViewport())
    {
        Stop(SlotRef);
        W = CreateWidget<ULSArenaHud>(PC, ULSArenaHud::StaticClass());
        if (!W) return;
        W->SetVisibility(ESlateVisibility::HitTestInvisible);
        W->ForceVolatile(true);
        W->AddToViewport(-10);
        if (!W->IsInViewport()) return;
        SlotRef = W;
    }
    W->Hp = ls_hud::follow(W->Hp,H,Dt,S->Response);
    W->Sp = ls_hud::follow(W->Sp,P,Dt,S->Response);
    const double Now = PC->GetWorld()->GetTimeSeconds();
    if (Now >= W->NextScan)
    {
        W->Scan(Player);
        W->NextScan = Now + .25;
    }
    for (FEnemy& E : W->Enemies)
    {
        auto* A = E.Actor.Get();
        E.Fill = -1;
        if (!A || !S->bShowEnemies) continue;
        const float Value = LSDisplay::Health(A);
        if (Value > 0 && Value < E.Last) E.Until = Now + S->DamageSeconds;
        E.Last = Value;
        E.Display = ls_hud::follow(E.Display,Value,Dt,S->Response);
        if (Value > 0 && ls_hud::relevant(Player->GetDistanceTo(A),S->RangeCm,S->EngageCm,
            A == Target,Now < E.Until)) E.Fill = E.Display;
    }
}

int32 ULSArenaHud::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& List, int32 Layer, const FWidgetStyle& Style, bool Enabled) const
{
    const int32 Base = Super::NativePaint(Args,Geometry,Clip,List,Layer,Style,Enabled);
    APlayerController* PC = GetOwningPlayer();
    const FVector2D Size = Geometry.GetLocalSize();
    int32 X = 0, Y = 0;
    if (!PC || Hp < 0 || Size.X <= 0 || Size.Y <= 0) return Base;
    PC->GetViewportSize(X,Y);
    if (X <= 0 || Y <= 0) return Base;
    const auto* S = GetDefault<ULSArenaHudSettings>();
    const float Unit = float(FMath::Min(Size.X/1920., Size.Y/1080.));
    const float Scale = Unit * FMath::Clamp(S->Scale,.5f,2.f);
    const FLinearColor Ink(.006f,.011f,.018f,.88f);
    const FLinearColor Rim(.76f,.84f,.68f,.83f);
    const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    auto Rect = [&](int32 Z, float L, float T, float Width, float Height, FLinearColor Color)
    {
        if (Width <= 0 || Height <= 0) return;
        FSlateDrawElement::MakeBox(List, Base+Z,
            Geometry.ToPaintGeometry(FVector2f(Width,Height), FSlateLayoutTransform(FVector2f(L,T))),
            White, ESlateDrawEffect::NoPixelSnapping, Color);
    };
    auto Bar = [&](float L, float T, float W, float H, float Fraction, int32 Z)
    {
        // Three nested silhouettes. Clip the fill against a fixed track, so the
        // shoulder stays still as HP crosses the bevel.
        const float Stroke = H * .065f;
        for (int32 Pass=0; Pass<3; ++Pass)
        {
            const float Inset = Pass * Stroke;
            const float Inner = H - 2*Inset;
            const float Span = W - 2*Inset;
            const FLinearColor Color = Pass==0 ? Rim : Pass==1 ? Ink : S->Health;
            for (int32 Row=0; Row<16; ++Row)
            {
                const float Depth = (Row+.5f)/16.f;
                const float End = ls_hud::edge(Depth,Span,Inner);
                const float Width = Pass==2 ? FMath::Min(Span*Fraction,End) : End;
                FLinearColor Shade = Color;
                if (Pass==2) { Shade.R *= 1.1f-.3f*Depth; Shade.G *= 1.1f-.3f*Depth; }
                Rect(Z+Pass,L+Inset,T+Inset+Inner*Row/16,Width,Inner/16,Shade);
            }
        }
    };

    const float Width = 342*Scale;
    const float Left = FMath::Clamp(float(S->Margin.X)*Unit,0.f,float(Size.X)-Width);
    const float Top = FMath::Clamp(float(S->Margin.Y)*Unit,0.f,float(Size.Y)-38*Scale);
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    for (const FEnemy& E : Enemies)
    {
        ACharacter* A = E.Actor.Get();
        if (!A || E.Fill <= 0 || A->IsHidden()) continue;
        const FVector Crown = A->GetActorLocation() + FVector::UpVector*A->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Anchor = Crown + FVector::UpVector*S->HeadOffsetCm;
        FVector2D Pixel;
        if (!PC->ProjectWorldLocationToScreen(Anchor,Pixel,false)) continue;
        const FVector2D Center(Pixel.X*Size.X/X, Pixel.Y*Size.Y/Y);
        const float K = Scale*FMath::Clamp(750.f/FMath::Max(1.f,float(FVector::Distance(Eye,Anchor))),.58f,1.15f);
        const float Half = 56*K;
        if (Center.X < Half || Center.X+Half > Size.X || Center.Y < 10*K || Center.Y > Size.Y) continue;
        if (Center.X+Half >= Left && Center.X-Half <= Left+Width &&
            Center.Y >= Top && Center.Y-10*K <= Top+38*Scale) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(LSHudSight),true,PC->GetPawn());
        Query.AddIgnoredActor(A);
        auto Blocked = [&](FVector End)
        {
            return GetWorld()->LineTraceTestByChannel(Eye,End,ECC_Visibility,Query);
        };
        if (Blocked(Anchor) || Blocked(Crown-FVector::UpVector*20.)) continue;
        Bar(Center.X-Half,Center.Y-10*K,Half*2,10*K,E.Fill,1);
    }
    Bar(Left,Top,Width,26*Scale,Hp,4);
    Rect(7,Left,Top+29*Scale,Width,7*Scale,Ink);
    Rect(8,Left+Scale,Top+30*Scale,(Width-2*Scale)*Sp,5*Scale,S->Stamina);
    if (S->bReticle)
    {
        const float Alpha = FMath::Clamp(S->Opacity,0.f,1.f);
        const float Radius = .5f*FMath::Clamp(S->DotDiameter,1.f,16.f)*Unit;
        for (int32 Pass=0; Pass<2; ++Pass)
        {
            const float R = Radius+(Pass==0 ? Unit : 0.f);
            const FLinearColor Color = Pass==0 ? FLinearColor(0,0,0,.65f*Alpha) : FLinearColor(1,1,1,Alpha);
            if (!S->bDot)
            {
                const float Outer = .5f*FMath::Clamp(S->CrossDiameter,8.f,40.f)*Unit;
                const float Gap = Outer*.28f;
                const float Pad = Pass==0 ? .85f*Unit : 0.f;
                const float HalfStroke = .85f*Unit + Pad;
                const float Length = Outer-Gap+2*Pad;
                const float CX = Size.X*.5, CY = Size.Y*.5;
                for (float Offset : {-Outer-Pad, Gap-Pad})
                {
                    Rect(9+Pass,CX+Offset,CY-HalfStroke,Length,2*HalfStroke,Color);
                    Rect(9+Pass,CX-HalfStroke,CY+Offset,2*HalfStroke,Length,Color);
                }
                continue;
            }
            for (int32 I=0; I<8; ++I)
            {
                const float V = (I-3.5f)*.25f;
                const float Half = R*FMath::Sqrt(1-V*V);
                Rect(9+Pass,Size.X*.5-Half,Size.Y*.5-R+I*R*.25f,2*Half,R*.25f,Color);
            }
        }
    }
    return Base+10;
}
