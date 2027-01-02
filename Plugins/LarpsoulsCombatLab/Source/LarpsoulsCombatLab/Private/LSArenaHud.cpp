#include "LSArenaHud.h"
#include "LSHudMath.h"
#include "LarpsoulsOptions.h"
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
        W->PushDebug(TEXT("Combat log ready | Tilde: show/hide"),FColor::Silver);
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

void ULSArenaHud::PushDebug(const FString& Text,FColor Color,bool bDefense)
{
    const float Now=GetWorld()?GetWorld()->GetTimeSeconds():0.f;
    FDebugLine Line{FString::Printf(TEXT("[%.1f] %s"),Now,*Text),FLinearColor(Color)};
    if(bDefense)LastDefense={Text,Line.Color};
    DebugLines.Add(MoveTemp(Line));
    if(DebugLines.Num()>12)DebugLines.RemoveAt(0,DebugLines.Num()-12);
}

void ULSArenaHud::PulsePerfectParry(){if(GetWorld())ParryAt=GetWorld()->GetTimeSeconds();}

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
    const FLinearColor Ink(.006f,.011f,.018f,.95f);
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
        const float Stroke = H*.075f;
        const float InnerH=H-4*Stroke, InnerW=W-4*Stroke;
        const float Shoulder=static_cast<float>(ls_hud::shoulder_fraction(InnerW,InnerH));
        const float Critical=FMath::Min(S->CriticalFraction,Shoulder-.09f);
        const float WarningMix=ls_hud::smoothstep(Shoulder,Shoulder+.09f,Fraction);
        const float CriticalMix=ls_hud::smoothstep(Critical,Critical+.07f,Fraction);
        const FLinearColor Tint=FMath::Lerp(S->HealthCritical,FMath::Lerp(S->HealthWarning,S->Health,WarningMix),CriticalMix);
        const float Cut=static_cast<float>(ls_hud::diagonal_cut(Fraction,InnerW,InnerH));
        // Outer silhouette: drop shadow, dark rim, light bevel and recessed
        // track. The fill is physically clipped to a single 45-degree edge.
        constexpr int32 Rows=48;
        for(int32 Pass=0;Pass<5;++Pass)
        {
            const float Inset=Pass<2?0.f:(Pass==2?Stroke*.45f:Pass==3?Stroke*1.35f:Stroke*2.f);
            const float Inner=H-2*Inset, Span=W-2*Inset;
            const float Offset=Pass==0?Stroke*.8f:0.f;
            for(int32 Row=0;Row<Rows;++Row)
            {
                const float Depth=(Row+.5f)/Rows;
                const float End=ls_hud::edge(Depth,Span,Inner);
                const float Width=Pass==4?FMath::Clamp(Cut-Depth*Inner,0.f,End):End;
                FLinearColor Shade;
                switch(Pass)
                {
                    case 0:Shade=FLinearColor(0,0,0,.55f);break;
                    case 1:Shade=FLinearColor(.012f,.018f,.022f,.98f);break;
                    case 2:Shade=FMath::Lerp(FLinearColor(.84f,.92f,.79f,.98f),FLinearColor(.11f,.17f,.12f,.98f),Depth);break;
                    case 3:Shade=FMath::Lerp(FLinearColor(.018f,.027f,.025f,.95f),FLinearColor(.085f,.105f,.095f,.95f),Depth);break;
                    default:
                    {
                        const float Gloss=Depth<.16f?1.35f:(Depth<.38f?1.12f:FMath::Lerp(.95f,.58f,(Depth-.38f)/.62f));
                        Shade=Tint*Gloss;Shade.A=1.f;break;
                    }
                }
                Rect(Z+Pass,L+Inset+Offset,T+Inset+Offset+Inner*Row/Rows,Width,Inner/Rows,Shade);
            }
        }
    };
    // Draw a single continuous stamina strip following the HP shelf, rather
    // than a detached rectangle. Trim by path length for uniform depletion.
    auto Stamina = [&](float L,float T,float W,float H,float Fraction,int32 Z)
    {
        const float Gap=H*.135f;
        const double Shelf=.64*H;
        TArray<FVector2D> Path={FVector2D(L,T+H+Gap),FVector2D(L+ls_hud::edge(1.f,W,H),T+H+Gap),
            FVector2D(L+.57*W,T+Shelf+Gap),FVector2D(L+W-.65*Shelf,T+Shelf+Gap)};
        auto Line=[&](int32 Level,const TArray<FVector2D>& P,float Thickness,FLinearColor Color)
        {
            if(P.Num()>1)FSlateDrawElement::MakeLines(List,Base+Level,Geometry.ToPaintGeometry(),P,ESlateDrawEffect::None,Color,true,Thickness);
        };
        Line(Z,Path,H*.25f,Ink);
        Line(Z+1,Path,H*.18f,FLinearColor(.09f,.15f,.23f,1.f));
        float Length=0.f;
        for(int32 I=1;I<Path.Num();++I)Length+=FVector2D::Distance(Path[I-1],Path[I]);
        double Remaining=Length*FMath::Clamp(Fraction,0.f,1.f);
        TArray<FVector2D> Fill{Path[0]};
        for(int32 I=1;I<Path.Num()&&Remaining>0.;++I)
        {
            const double Segment=FVector2D::Distance(Path[I-1],Path[I]);
            if(Segment<=KINDA_SMALL_NUMBER)continue;
            Fill.Add(FMath::Lerp(Path[I-1],Path[I],FMath::Min(Remaining/Segment,1.)));
            Remaining-=Segment;
        }
        Line(Z+2,Fill,H*.145f,S->Stamina);
        for(auto& V:Fill)V.Y-=H*.035f;
        Line(Z+3,Fill,H*.045f,FMath::Lerp(S->Stamina,FLinearColor::White,.55f));
    };

    const float Width=ls_hud::player_width(Scale,ULSOptionsLibrary::LoadOptions().PlayerHudLength,float(Size.X));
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
        const float K=Scale*ls_hud::enemy_scale(static_cast<float>(FVector::Distance(Eye,Anchor)),S->RangeCm,S->DistanceScaleVariation);
        const float Half=S->EnemyBarWidth*.5f*K;
        const float Height=S->EnemyBarHeight*K;
        if (Center.X < Half || Center.X+Half > Size.X || Center.Y < Height || Center.Y > Size.Y) continue;
        if (Center.X+Half >= Left && Center.X-Half <= Left+Width &&
            Center.Y >= Top && Center.Y-Height <= Top+38*Scale) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(LSHudSight),true,PC->GetPawn());
        Query.AddIgnoredActor(A);
        auto Blocked = [&](FVector End)
        {
            return GetWorld()->LineTraceTestByChannel(Eye,End,ECC_Visibility,Query);
        };
        if (Blocked(Anchor) || Blocked(Crown-FVector::UpVector*20.)) continue;
        Bar(Center.X-Half,Center.Y-Height,Half*2,Height,E.Fill,1);
    }
    Stamina(Left,Top,Width,26*Scale,Sp,6);
    Bar(Left,Top,Width,26*Scale,Hp,10);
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
                    Rect(15+Pass,CX+Offset,CY-HalfStroke,Length,2*HalfStroke,Color);
                    Rect(15+Pass,CX-HalfStroke,CY+Offset,2*HalfStroke,Length,Color);
                }
                continue;
            }
            for (int32 I=0; I<8; ++I)
            {
                const float V = (I-3.5f)*.25f;
                const float Half = R*FMath::Sqrt(1-V*V);
                Rect(15+Pass,Size.X*.5-Half,Size.Y*.5-R+I*R*.25f,2*Half,R*.25f,Color);
            }
        }
    }
    // One short, non-strobing confirmation burst, only on a real perfect contact.
    const double Age=GetWorld()->GetTimeSeconds()-ParryAt;
    if(Age>=0.&&Age<.36)
    {
        const float Phase=static_cast<float>(Age/.36), Fade=FMath::Square(1.f-Phase);
        const FVector2D Center=Size*.5;
        const float Radius=(24.f+Phase*52.f)*Unit;
        const FLinearColor Cyan(.16f,.95f,1.f,.9f*Fade);
        TArray<FVector2D> Ring;
        for(int32 I=0;I<=48;++I)
        {
            const double A=2.*PI*I/48.;Ring.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius);
        }
        FSlateDrawElement::MakeLines(List,Base+17,Geometry.ToPaintGeometry(),Ring,ESlateDrawEffect::None,Cyan,true,FMath::Max(1.f,3.f*Unit));
        for(int32 I=0;I<8;++I)
        {
            const double A=2.*PI*I/8.+PI/8.;
            const FVector2D D(FMath::Cos(A),FMath::Sin(A));
            TArray<FVector2D> Ray={Center+D*(Radius+3.f*Unit),Center+D*(Radius+15.f*Unit)};
            FSlateDrawElement::MakeLines(List,Base+18,Geometry.ToPaintGeometry(),Ray,ESlateDrawEffect::None,Cyan,true,FMath::Max(1.f,2.f*Unit));
        }
    }
    if(bDebugVisible)
    {
        const float FontPx=FMath::Clamp(float(FMath::RoundToInt(21*Unit)),11.f,23.f);
        const float RowH=FontPx*1.42f, Pad=FMath::Max(5.f,8*Unit);
        const float PanelTop=Top+38*Scale+Pad*2.f;
        const float PanelWidth=FMath::Min(float(Size.X)*.57f,820.f*Unit);
        const int32 Count=FMath::Clamp(FMath::FloorToInt((Size.Y-PanelTop-Pad*2.f)/RowH)-2,0,DebugLines.Num());
        const float PanelHeight=(Count+2)*RowH+2*Pad;
        Rect(19,Left,PanelTop,PanelWidth,PanelHeight,FLinearColor(.012f,.019f,.024f,.76f));
        const FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Regular",FMath::RoundToInt(FontPx));
        auto DrawLog=[&](const FString& Line,FLinearColor Color,int32 Row)
        {
            // Bound to panel width even at the small laptop window size.
            const int32 MaxChars=FMath::Max(4,FMath::FloorToInt((PanelWidth-2*Pad)/(FontPx*.65f)));
            const FString Short=Line.Len()>MaxChars?Line.Left(MaxChars-3)+TEXT("..."):Line;
            FSlateDrawElement::MakeText(List,Base+20,Geometry.ToPaintGeometry(FVector2f(PanelWidth-2*Pad,RowH),
                FSlateLayoutTransform(FVector2f(Left+Pad,PanelTop+Pad+Row*RowH))),Short,Font,ESlateDrawEffect::None,Color);
        };
        DrawLog(TEXT("COMBAT LOG   [~]"),FLinearColor(.66f,.87f,.93f,1.f),0);
        DrawLog(LastDefense.Text,LastDefense.Color,1);
        for(int32 I=0;I<Count;++I)
        {
            const auto& Line=DebugLines[DebugLines.Num()-Count+I];
            DrawLog(Line.Text,Line.Color,2+I);
        }
    }
    return Base+20;
}
