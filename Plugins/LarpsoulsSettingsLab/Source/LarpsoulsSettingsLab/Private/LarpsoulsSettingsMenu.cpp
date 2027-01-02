#include "LarpsoulsSettingsMenu.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/SpinBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"

namespace {
const FLinearColor Text(0.84f,0.88f,0.84f,1.f);
const FLinearColor Accent(0.53f,0.76f,0.38f,1.f);
const FLinearColor Muted(0.45f,0.54f,0.48f,1.f);
UTextBlock* Label(UWidgetTree* Tree,const FString& Value,int32 Size,const FLinearColor& Color)
{
    auto* W=Tree->ConstructWidget<UTextBlock>();
    W->SetText(FText::FromString(Value));W->SetFont(FCoreStyle::GetDefaultFontStyle("Regular",Size));
    W->SetColorAndOpacity(FSlateColor(Color));W->SetAutoWrapText(true);
    return W;
}
USpinBox* Number(UWidgetTree* Tree,float Min,float Max,float Step)
{
    auto* W=Tree->ConstructWidget<USpinBox>();
    W->SetMinValue(Min);W->SetMaxValue(Max);W->SetMinSliderValue(Min);W->SetMaxSliderValue(Max);W->SetDelta(Step);
    return W;
}
void Add(UVerticalBox* Box,UWidget* Widget,float Bottom=12.f)
{
    Box->AddChildToVerticalBox(Widget)->SetPadding(FMargin(0,0,0,Bottom));
}
void AddRow(UWidgetTree* Tree,UVerticalBox* Box,const FString& Name,UWidget* Value)
{
    auto* Row=Tree->ConstructWidget<UHorizontalBox>();
    Row->AddChildToHorizontalBox(Label(Tree,Name,15,Text))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Row->AddChildToHorizontalBox(Value)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Add(Box,Row);
}
}

TSharedRef<SWidget> ULSSettingsMenu::RebuildWidget()
{
    if(!WidgetTree)WidgetTree=NewObject<UWidgetTree>(this,TEXT("SettingsLabWidgetTree"));
    if(WidgetTree && !WidgetTree->RootWidget)
    {
        auto* Surface=WidgetTree->ConstructWidget<UBorder>();
        Surface->SetBrushColor(FLinearColor(0.025f,0.037f,0.033f,0.94f));
        Surface->SetPadding(FMargin(28.f));
        WidgetTree->RootWidget=Surface;
        auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();
        Surface->AddChild(Scroll);
        auto* Box=WidgetTree->ConstructWidget<UVerticalBox>();Scroll->AddChild(Box);
        Add(Box,Label(WidgetTree,TEXT("L A R P S O U L S   /   O P T I O N S"),12,Accent));
        Add(Box,Label(WidgetTree,TEXT("Settings"),32,Text),20.f);
        Add(Box,Label(WidgetTree,TEXT("MOUSE & CAMERA"),13,Muted));
        SensSlider=WidgetTree->ConstructWidget<USlider>();SensSlider->SetMinValue(0.01f);SensSlider->SetMaxValue(10.f);SensSlider->SetStepSize(0.01f);
        SensSlider->SetSliderBarColor(FLinearColor(0.16f,0.22f,0.18f));SensSlider->SetSliderHandleColor(Accent);
        SensNumber=Number(WidgetTree,0.01f,25.f,0.01f);
        AddRow(WidgetTree,Box,TEXT("CS2 sensitivity"),SensNumber);
        Add(Box,SensSlider);
        RefDPI=Number(WidgetTree,100,32000,100);GameDPI=Number(WidgetTree,100,32000,100);
        AddRow(WidgetTree,Box,TEXT("CS2 reference DPI"),RefDPI);
        AddRow(WidgetTree,Box,TEXT("Larpsouls mouse DPI"),GameDPI);
        MatchReadout=Label(WidgetTree,TEXT(""),16,Accent);Add(Box,MatchReadout);
        Invert=WidgetTree->ConstructWidget<UCheckBox>();AddRow(WidgetTree,Box,TEXT("Invert vertical look"),Invert);
        FOVNumber=Number(WidgetTree,60,120,1);AddRow(WidgetTree,Box,TEXT("First-person FOV (draft)"),FOVNumber);
        Add(Box,Label(WidgetTree,TEXT("DISPLAY"),13,Muted));
        Graphics=WidgetTree->ConstructWidget<UComboBoxString>();Graphics->AddOption(TEXT("Laptop"));Graphics->AddOption(TEXT("Cinematic"));
        AddRow(WidgetTree,Box,TEXT("Requested graphics profile"),Graphics);
        Add(Box,Label(WidgetTree,TEXT("EXPERIMENTAL / COMBAT FEEDBACK"),13,Muted));
        ImpactIntensity=Number(WidgetTree,0.f,2.f,.05f);
        ImpactDuration=Number(WidgetTree,60.f,250.f,10.f);
        ImpactSurfaces=WidgetTree->ConstructWidget<UCheckBox>();
        AddRow(WidgetTree,Box,TEXT("Impact shake strength (0 = off)"),ImpactIntensity);
        AddRow(WidgetTree,Box,TEXT("Impact shake duration (ms)"),ImpactDuration);
        AddRow(WidgetTree,Box,TEXT("Shake on solid scenery"),ImpactSurfaces);
        Add(Box,Label(WidgetTree,TEXT("Visual only; aim and damage are unchanged. Applies to the next strike."),13,Muted));
        Status=Label(WidgetTree,TEXT("Mouse and impact feedback settings apply immediately. Graphics remains draft."),13,Muted);Add(Box,Status);
        auto* Actions=WidgetTree->ConstructWidget<UHorizontalBox>();
        auto* ResetButton=WidgetTree->ConstructWidget<UButton>();ResetButton->AddChild(Label(WidgetTree,TEXT("RESET DRAFT"),14,Text));Actions->AddChildToHorizontalBox(ResetButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* ApplyButton=WidgetTree->ConstructWidget<UButton>();ApplyButton->SetBackgroundColor(FLinearColor(.20f,.34f,.16f));ApplyButton->AddChild(Label(WidgetTree,TEXT("APPLY"),14,Text));Actions->AddChildToHorizontalBox(ApplyButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));Add(Box,Actions);
        auto* BackButton=WidgetTree->ConstructWidget<UButton>();BackButton->AddChild(Label(WidgetTree,TEXT("BACK / ESC"),14,Text));Add(Box,BackButton);BackButton->OnClicked.AddDynamic(this,&ULSSettingsMenu::CloseOptions);
        SensSlider->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SensChanged);
        SensNumber->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::SensChanged);
        RefDPI->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::RefDPIChanged);
        GameDPI->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::GameDPIChanged);
        FOVNumber->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::FOVChanged);
        Invert->OnCheckStateChanged.AddDynamic(this,&ULSSettingsMenu::InvertChanged);
        ImpactIntensity->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ImpactIntensityChanged);
        ImpactDuration->OnValueChanged.AddDynamic(this,&ULSSettingsMenu::ImpactDurationChanged);
        ImpactSurfaces->OnCheckStateChanged.AddDynamic(this,&ULSSettingsMenu::ImpactSurfacesChanged);
        Graphics->OnSelectionChanged.AddDynamic(this,&ULSSettingsMenu::GraphicsChanged);
        ResetButton->OnClicked.AddDynamic(this,&ULSSettingsMenu::ResetOptions);
        ApplyButton->OnClicked.AddDynamic(this,&ULSSettingsMenu::ApplyOptions);
    }
    return Super::RebuildWidget();
}
void ULSSettingsMenu::NativeConstruct()
{
    Super::NativeConstruct();Draft=ULSOptionsLibrary::LoadOptions();Refresh();
}
void ULSSettingsMenu::Refresh()
{
    if(!SensSlider||!SensNumber||!RefDPI||!GameDPI||!Invert||!FOVNumber||!Graphics||!ImpactIntensity||!ImpactDuration||!ImpactSurfaces)return;
    bRefreshing=true;
    SensSlider->SetValue(FMath::Min(10.f,Draft.CS2Sensitivity));SensNumber->SetValue(Draft.CS2Sensitivity);
    RefDPI->SetValue(Draft.ReferenceDPI);GameDPI->SetValue(Draft.ActualDPI);
    Invert->SetIsChecked(Draft.bInvertY);FOVNumber->SetValue(Draft.FOV);
    ImpactIntensity->SetValue(Draft.ImpactShakeIntensity);ImpactDuration->SetValue(Draft.ImpactShakeDurationMS);ImpactSurfaces->SetIsChecked(Draft.bImpactShakeOnSurfaces);
    Graphics->SetSelectedOption(Draft.GraphicsProfile==ELSGraphicsProfile::Laptop?TEXT("Laptop"):TEXT("Cinematic"));
    bRefreshing=false;RefreshMatch();
}
void ULSSettingsMenu::RefreshMatch()
{
    float EDPI,CM,Yaw,Pitch;
    if(MatchReadout&&ULSOptionsLibrary::GetMouseMatch(Draft,EDPI,CM,Yaw,Pitch))
        MatchReadout->SetText(FText::FromString(FString::Printf(TEXT("%.2f cm / 360   |   %.0f eDPI"),CM,EDPI)));
}
void ULSSettingsMenu::SensChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.CS2Sensitivity=FMath::Clamp(V,.01f,25.f);bRefreshing=true;SensSlider->SetValue(FMath::Min(10.f,Draft.CS2Sensitivity));SensNumber->SetValue(Draft.CS2Sensitivity);bRefreshing=false;RefreshMatch();}}
void ULSSettingsMenu::RefDPIChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.ReferenceDPI=FMath::RoundToInt(FMath::Clamp(V,100.f,32000.f));RefreshMatch();}}
void ULSSettingsMenu::GameDPIChanged(float V){if(!bRefreshing&&FMath::IsFinite(V)){Draft.ActualDPI=FMath::RoundToInt(FMath::Clamp(V,100.f,32000.f));RefreshMatch();}}
void ULSSettingsMenu::FOVChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.FOV=FMath::Clamp(V,60.f,120.f);}
void ULSSettingsMenu::InvertChanged(bool V){if(!bRefreshing)Draft.bInvertY=V;}
void ULSSettingsMenu::ImpactIntensityChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ImpactShakeIntensity=FMath::Clamp(V,0.f,2.f);}
void ULSSettingsMenu::ImpactDurationChanged(float V){if(!bRefreshing&&FMath::IsFinite(V))Draft.ImpactShakeDurationMS=FMath::RoundToInt(FMath::Clamp(V,60.f,250.f));}
void ULSSettingsMenu::ImpactSurfacesChanged(bool V){if(!bRefreshing)Draft.bImpactShakeOnSurfaces=V;}
void ULSSettingsMenu::GraphicsChanged(FString Item,ESelectInfo::Type SelectionType){(void)SelectionType;if(!bRefreshing)Draft.GraphicsProfile=Item==TEXT("Cinematic")?ELSGraphicsProfile::Cinematic:ELSGraphicsProfile::Laptop;}
void ULSSettingsMenu::ResetOptions(){Draft=FLSOptions{};Refresh();if(Status)Status->SetText(FText::FromString(TEXT("Defaults loaded into draft. Apply to save.")));}
void ULSSettingsMenu::ApplyOptions(){const bool OK=ULSOptionsLibrary::SaveOptions(Draft);if(Status)Status->SetText(FText::FromString(OK?TEXT("Mouse and impact feedback saved. Graphics remains draft."):TEXT("Invalid settings; nothing saved.")));}

FReply ULSSettingsMenu::NativeOnPreviewKeyDown(const FGeometry& InGeometry,const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == EKeys::Escape) { CloseOptions(); return FReply::Handled(); }
    return Super::NativeOnPreviewKeyDown(InGeometry,InKeyEvent);
}
void ULSSettingsMenu::CloseOptions(){OnCloseRequested.Broadcast();}
