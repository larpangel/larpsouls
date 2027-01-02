#include "LSArenaHud.h"
#include "LSHudMath.h"
#include "LSArmedEnemies.h"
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
        W->PushDebug(TEXT("Combat log ready | F10: show/hide"),FColor::Silver);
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
        const bool Boss=A->ActorHasTag(TEXT("LSMiniBoss"));
        const float Near=Boss?FMath::Max(1200.f,S->EngageCm):S->EngageCm;
        if(Boss&&Value>0&&Player->GetDistanceTo(A)<=Near)E.Until=Now+S->DamageSeconds;
        if (Value > 0 && ls_hud::relevant(Player->GetDistanceTo(A),S->RangeCm,Near,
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

void ULSArenaHud::PushCut(bool bIncoming,const FString& Grade,float Scale,float Damage)
{
    if(!GetWorld())return;
    auto& Cut=RecentCut[bIncoming?1:0];
    Cut.Text=FString::Printf(TEXT("%s %s   x%.2f   %.2f DMG"),bIncoming?TEXT("TAKEN"):TEXT("DEALT"),*Grade,Scale,Damage);
    Cut.At=GetWorld()->GetTimeSeconds();
    Cut.Color=bIncoming?FLinearColor(1.f,.48f,.36f,1.f):Grade==TEXT("DEEP CUT")?FLinearColor(.46f,1.f,.42f,1.f):
        Grade==TEXT("GRAZE")?FLinearColor(.75f,.79f,.85f,1.f):FLinearColor(1.f,.83f,.35f,1.f);
}
void ULSArenaHud::PulseSteel(bool bMutual,float Strength)
{
    if(GetWorld()){SteelAt=GetWorld()->GetTimeSeconds();SteelStrength=FMath::Clamp(Strength,0.f,1.5f);bMutualSteel=bMutual;}
}
void ULSArenaHud::PulsePerfectParry(float Strength){if(GetWorld()){ParryAt=GetWorld()->GetTimeSeconds();ParryStrength=FMath::Clamp(Strength,0.f,1.5f);}}

int32 ULSArenaHud::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& List, int32 Layer, const FWidgetStyle& Style, bool Enabled) const
{
    const int32 Base = Super::NativePaint(Args,Geometry,Clip,List,Layer,Style,Enabled);
    APlayerController* PC = GetOwningPlayer();
    const FVector2D Size = Geometry.GetLocalSize();
    int32 ViewportWidth = 0, ViewportHeight = 0;
    if (!PC || Hp < 0 || Size.X <= 0 || Size.Y <= 0) return Base;
    PC->GetViewportSize(ViewportWidth,ViewportHeight);
    if (ViewportWidth <= 0 || ViewportHeight <= 0) return Base;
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
        if (!A || E.Fill <= 0 || A->IsHidden() || A->ActorHasTag(TEXT("LSMiniBoss"))) continue;
        const FVector Crown = A->GetActorLocation() + FVector::UpVector*A->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FVector Anchor = Crown + FVector::UpVector*S->HeadOffsetCm;
        FVector2D Pixel;
        if (!PC->ProjectWorldLocationToScreen(Anchor,Pixel,false)) continue;
        const FVector2D Center(Pixel.X*Size.X/ViewportWidth, Pixel.Y*Size.Y/ViewportHeight);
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
    // The boss uses exactly the player's 45-degree clipped, beveled style.
    // Read the actual actor HP ratio, not a second cosmetic health counter.
    for(const FEnemy& E:Enemies)
    {
        const auto* Boss=E.Actor.Get();
        if(!Boss||!Boss->ActorHasTag(TEXT("LSMiniBoss"))||E.Fill<=0||Boss->IsHidden())continue;
        const float Gap=16.f*Unit;
        const float FreeLeft=Left+Width+Gap;
        const float BW=FMath::Min(900.f*Unit,FMath::Max(120.f*Unit,float(Size.X)-FreeLeft-Gap)), BH=29.f*Unit;
        const float BL=FMath::Clamp((float(Size.X)-BW)*.5f,FMath::Min(FreeLeft,float(Size.X)-BW-Gap),float(Size.X)-BW-Gap);
        const float BT=43.f*Unit;
        Bar(BL,BT,BW,BH,E.Fill,10);
        const FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(11,FMath::RoundToInt(22*Unit)));
        const FString Name=TEXT("ASHEN WARDEN");
        FSlateDrawElement::MakeText(List,Base+15,Geometry.ToPaintGeometry(FVector2f(BW,28.f*Unit),
            FSlateLayoutTransform(FVector2f(BL,BT-29.f*Unit))),Name,Font,ESlateDrawEffect::None,FLinearColor(.91f,.92f,.84f,1.f));
        break;
    }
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
    // Blade-bind contest HUD, separate from the debug log and parry pulse.
    if(auto* Armed=GetWorld()->GetSubsystem<ULSArmedEnemies>())
    {
        int32 PCount=0,ECount=0;float Seconds=0.f;
        if(Armed->GetBladeBindStatus(Cast<ACharacter>(PC->GetPawn()),PCount,ECount,Seconds))
        {
            const float W=FMath::Min(340.f*Unit,float(Size.X)*.60f),H=12.f*Unit;
            const float X=float(Size.X)*.5f-W*.5f,Y=float(Size.Y)*.69f;
            const float Fill=FMath::Clamp(.5f+(PCount-ECount)*.10f,.0f,1.f);
            Rect(24,X-5.f*Unit,Y-32.f*Unit,W+10.f*Unit,76.f*Unit,FLinearColor(.01f,.015f,.02f,.90f));
            Rect(25,X,Y,W,H,FLinearColor(.50f,.12f,.08f,1.f));
            Rect(26,X,Y,W*Fill,H,FLinearColor(.16f,.81f,1.f,1.f));
            Rect(27,X+W*.5f-1.f*Unit,Y-3.f*Unit,2.f*Unit,H+6.f*Unit,FLinearColor(1.f,1.f,1.f,.9f));
            const FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(12,FMath::RoundToInt(20*Unit)));
            const auto Label=FString::Printf(TEXT("BLADE LOCK  |  MASH LMB   %.1fs"),Seconds);
            FSlateDrawElement::MakeText(List,Base+28,Geometry.ToPaintGeometry(FVector2f(W,30.f*Unit),
                FSlateLayoutTransform(FVector2f(X,Y-26.f*Unit))),Label,Font,ESlateDrawEffect::None,FLinearColor(.95f,.94f,.80f,1.f));
            FSlateDrawElement::MakeText(List,Base+28,Geometry.ToPaintGeometry(FVector2f(W,28.f*Unit),
                FSlateLayoutTransform(FVector2f(X,Y+H+4.f*Unit))),FString::Printf(TEXT("YOU %d   /   ENEMY %d   |   WASD: EXIT"),PCount,ECount),Font,ESlateDrawEffect::None,FLinearColor(1.f,1.f,1.f,1.f));
        }
    }
    // Distinct outgoing and incoming game-cut notices, not dependent on F10.
    for(int32 I=0;I<2;++I)
    {
        const auto& Cut=RecentCut[I];const double Age=GetWorld()->GetTimeSeconds()-Cut.At;
        if(Age<0.||Age>1.1||Cut.Text.IsEmpty())continue;
        const float Fade=Age<.65?1.f:float(FMath::Clamp((1.1-Age)/.45,0.,1.));
        const float X=float(Size.X)*.5f+30.f*Unit,Y=float(Size.Y)*.55f+I*28.f*Unit;
        const float W=FMath::Min(450.f*Unit,float(Size.X)-X-5.f),H=26.f*Unit;
        Rect(29,X-4.f*Unit,Y-2.f*Unit,W+6.f*Unit,H+4.f*Unit,FLinearColor(.01f,.015f,.022f,.72f*Fade));
        const FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(11,FMath::RoundToInt(19*Unit)));
        auto Color=Cut.Color;Color.A*=Fade;
        FSlateDrawElement::MakeText(List,Base+30,Geometry.ToPaintGeometry(FVector2f(W,H),
            FSlateLayoutTransform(FVector2f(X,Y))),Cut.Text,Font,ESlateDrawEffect::None,Color);
    }
    // Single decaying accent, never periodic or strobing. A crystalline ring,
    // four rays and brief confirmation text let success feel distinct.
    const double Age=GetWorld()->GetTimeSeconds()-ParryAt;
    if(Age>=0.&&Age<.62&&ParryStrength>0.f)
    {
        const float Phase=static_cast<float>(Age/.62), Fade=FMath::Square(1.f-Phase);
        const float Power=ParryStrength, Alpha=FMath::Min(1.f,Power*Fade);
        const FVector2D Center=Size*.5;
        const float Radius=(38.f+Phase*110.f)*Unit;
        const FLinearColor Cyan(.12f,.92f,1.f,Alpha);
        const FLinearColor Pearl(.92f,1.f,.99f,FMath::Min(1.f,Power*Fade*1.35f));
        // A soft edge vignette replaces a full-screen white flash.
        const float Edge=FMath::Min(float(Size.X),float(Size.Y))*.09f;
        for(int32 I=0;I<8;++I)
        {
            const float T=float(I)/8.f, A=.16f*Alpha*FMath::Square(1.f-T);
            const float D=Edge/8.f, O=D*I;
            const FLinearColor Glow(.04f,.70f,.91f,A);
            Rect(17,O,0,D,Size.Y,Glow);Rect(17,Size.X-O-D,0,D,Size.Y,Glow);
            Rect(17,0,O,Size.X,D,Glow);Rect(17,0,Size.Y-O-D,Size.X,D,Glow);
        }
        auto DrawLine=[&](int32 Layer,const TArray<FVector2D>& P,FLinearColor Color,float Thick)
        {FSlateDrawElement::MakeLines(List,Base+Layer,Geometry.ToPaintGeometry(),P,ESlateDrawEffect::None,Color,true,FMath::Max(1.f,Thick*Unit));};
        TArray<FVector2D> Ring,Diamond;
        for(int32 I=0;I<=64;++I)
        {
            const double A=2.*PI*I/64.;Ring.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius);
        }
        for(int32 I=0;I<=4;++I)
        {
            const double A=PI*I/2.;Diamond.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius*.81f);
        }
        DrawLine(18,Ring,FLinearColor(.03f,.55f,1.f,.30f*Alpha),10.f);
        DrawLine(19,Ring,Cyan,3.f);DrawLine(20,Diamond,Pearl,2.f);
        for(int32 I=0;I<8;++I)
        {
            const double A=2.*PI*I/8.+PI/8.;
            const FVector2D D(FMath::Cos(A),FMath::Sin(A));
            TArray<FVector2D> Ray={Center+D*(Radius+5.f*Unit),Center+D*(Radius+28.f*Unit)};
            DrawLine(20,Ray,Pearl,2.5f);
        }
        const FString Caption=TEXT("PERFECT PARRY");
        const FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(14,FMath::RoundToInt(27*Unit)));
        FSlateDrawElement::MakeText(List,Base+21,Geometry.ToPaintGeometry(FVector2f(240.f*Unit,40.f*Unit),
            FSlateLayoutTransform(FVector2f(Center.X-105.f*Unit,Center.Y-103.f*Unit-Phase*20.f*Unit))),
            Caption,Font,ESlateDrawEffect::None,Pearl);
    }
    // Distinct brief, non-strobing contact confirmation. Gold burst = two
    // committed swings; violet shield chevrons = opponent blocked us.
    const double SteelAge=GetWorld()->GetTimeSeconds()-SteelAt;
    const float SteelDuration=bMutualSteel?.46f:.36f;
    if(SteelAge>=0.&&SteelAge<SteelDuration&&SteelStrength>0.f&&!(Age>=0.&&Age<.62&&ParryStrength>0.f))
    {
        const float T=float(SteelAge/SteelDuration), A=FMath::Min(1.f,SteelStrength*FMath::Square(1.f-T));
        const FVector2D C=Size*.5;
        const float R=(24.f+75.f*T)*Unit;
        const FLinearColor Tint=bMutualSteel?FLinearColor(1.f,.65f,.13f,A):FLinearColor(.66f,.55f,1.f,A);
        const FLinearColor Hot=bMutualSteel?FLinearColor(1.f,.95f,.72f,A):FLinearColor(.89f,.85f,1.f,A);
        auto Stroke=[&](const TArray<FVector2D>& Points,FLinearColor Color,float Width)
        {FSlateDrawElement::MakeLines(List,Base+22,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,FMath::Max(1.f,Width*Unit));};
        if(bMutualSteel)
        {
            for(int32 I=0;I<12;++I)
            {
                const double Angle=2.*PI*I/12.;
                const FVector2D D(FMath::Cos(Angle),FMath::Sin(Angle));
                const float L=(I%3==0?30.f:15.f)*Unit;
                Stroke({C+D*R,C+D*(R+L)},I%3==0?Hot:Tint,I%3==0?3.f:1.7f);
            }
            Stroke({C+FVector2D(-R*.55,-R*.55),C+FVector2D(R*.55,R*.55)},Hot,3.f);
            Stroke({C+FVector2D(-R*.55,R*.55),C+FVector2D(R*.55,-R*.55)},Hot,3.f);
        }
        else
        {
            for(int32 Side:{-1,1})
            {
                const float X=float(Side)*R;
                Stroke({C+FVector2D(X*.6,-R*.72),C+FVector2D(X,-R*.32),C+FVector2D(X,R*.32),C+FVector2D(X*.6,R*.72)},Tint,3.5f);
            }
        }
        const FString Label=bMutualSteel?TEXT("STEEL CLASH"):TEXT("ENEMY BLOCKED");
        const FSlateFontInfo Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(13,FMath::RoundToInt(23*Unit)));
        FSlateDrawElement::MakeText(List,Base+23,Geometry.ToPaintGeometry(FVector2f(240.f*Unit,36.f*Unit),
            FSlateLayoutTransform(FVector2f(C.X-95.f*Unit,C.Y-(85.f+15.f*T)*Unit))),
            Label,Font,ESlateDrawEffect::None,Hot);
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
        DrawLog(TEXT("COMBAT LOG   [F10]"),FLinearColor(.66f,.87f,.93f,1.f),0);
        DrawLog(LastDefense.Text,LastDefense.Color,1);
        for(int32 I=0;I<Count;++I)
        {
            const auto& Line=DebugLines[DebugLines.Num()-Count+I];
            DrawLog(Line.Text,Line.Color,2+I);
        }
    }
    return Base+30;
}
