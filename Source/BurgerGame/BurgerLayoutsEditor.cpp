#include "BurgerWorld.h"
#if WITH_EDITOR
#include "BurgerHUD.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Slider.h"
#include "UObject/SavePackage.h"

namespace
{
const FLinearColor Ink(.005f,.028f,.06f,.96f), Teal(.03f,.26f,.35f), Gold(1,.73f,.15f), Mint(.24f,1,.8f);
struct FScreenBuilder
{
    UWidgetBlueprint* BP;
    UCanvasPanel* Canvas;
    template<class T>
    T* Widget(FName Name)
    {
        T* W=BP->WidgetTree->ConstructWidget<T>(T::StaticClass(),Name);
        BP->OnVariableAdded(W->GetFName());
        if(auto* Focus=FindFProperty<FBoolProperty>(W->GetClass(),TEXT("IsFocusable")))
            Focus->SetPropertyValue_InContainer(W,false);
        return W;
    }
    void Place(UWidget* W,double X,double Y,double Width,double Height,FVector2D Anchor={0,0})
    {
        auto* Slot=Canvas->AddChildToCanvas(W);
        Slot->SetAnchors(FAnchors(Anchor.X,Anchor.Y));
        Slot->SetAlignment(Anchor);
        Slot->SetPosition({X,Y});
        Slot->SetSize({Width,Height});
        Slot->SetAutoSize(Width==0);
    }
    UTextBlock* Text(FName Name,const FString& Caption,int Size,FLinearColor Color=FLinearColor::White)
    {
        auto* T=Widget<UTextBlock>(Name);
        T->SetText(FText::FromString(Caption));
        T->SetFontSize(Size);
        T->SetColorAndOpacity(Color);
        T->SetShadowOffset({1,1});
        T->SetShadowColorAndOpacity({0,0,0,.65f});
        return T;
    }
    UBorder* Card(FName Name,UWidget* Child)
    {
        auto* B=Widget<UBorder>(Name);
        B->SetBrushColor(Ink);
        B->SetPadding(FMargin(18,12));
        B->SetContent(Child);
        return B;
    }
    void Button(FName Name,const FString& Caption,int X,int Y,int Width,FName CaptionName=NAME_None,bool Primary=false)
    {
        auto* B=Widget<UButton>(Name);
        B->SetBackgroundColor(Teal);
        if(CaptionName.IsNone()) CaptionName=FName(*(Name.ToString()+TEXT("_Label")));
        B->SetContent(Text(CaptionName,Caption,16,Primary?Mint:FLinearColor::White));
        Place(B,X,Y,Width,50);
    }
    void Menu(int W,int H,FName Name,const FString& Title)
    {
        auto* Body=Widget<UCanvasPanel>("MenuBody");
        auto* Panel=Card("MenuFrame",Body);
        Panel->SetPadding(FMargin(0));
        Place(Panel,0,0,W,H,{.5,.5});
        Canvas=Body;
        Place(Text(Name,Title,26,Gold),30,22,0,0);
    }
    void Build(const FString& Page)
    {
        if(Page=="HUD")
        {
            Place(Card("StatsBox",Text("Stats",TEXT("深海汉堡社    /    00:00      金币 0      已售 0 / 500\n熟肉 0    排队 0    在制 0    库存 0    累计制作 0\n锅铲 ×1    烤架 4 格    TAB 升级    ESC 暂停"),16)),24,24,0,0);
            Place(Card("MachineBox",Text("Machine",TEXT("收集  手动     烤架  手动     出餐  手动"),15,Mint)),24,-24,0,0,{0,1});
            Place(Text("Reticle",TEXT("+"),21),0,0,0,0,{.5,.5});
            Place(Card("HintBox",Text("Hint",TEXT("E  免费上料 × 4"),16,Mint)),0,80,0,0,{.5,.5});
            Place(Text("Toast",TEXT("翻面 × 4"),22,Gold),0,-108,0,0,{.5,1});
            auto* Body=Widget<UCanvasPanel>("OrderContent");
            auto* Order=Card("OrderBox",Body);
            Place(Order,-24,24,290,74,{1,0});
            Canvas=Body;
            Place(Text("OrderTitle",TEXT("深海订单  /  销售进度"),15,Gold),0,0,0,0);
            auto* Bar=Widget<UProgressBar>("OrderProgress");
            Bar->SetFillColorAndOpacity(Mint);
            Bar->SetPercent(.3f);
            Place(Bar,0,35,254,10);
        }
        else if(Page=="Settings")
        {
            Menu(580,330,"SettingsTitle",TEXT("设置"));
            Place(Text("SensitivityLabel",TEXT("鼠标灵敏度"),19),30,90,0,0);
            Place(Text("Percent",TEXT("100%"),20,Mint),470,88,0,0);
            auto* S=Widget<USlider>("SensitivitySlider");
            S->SetMinValue(ABurgerPilot::MinSensitivity);
            S->SetMaxValue(ABurgerPilot::MaxSensitivity);
            S->SetValue(ABurgerPilot::DefaultSensitivity);
            S->SetStepSize(1);
            S->SetSliderBarColor(Mint);
            S->SetSliderHandleColor(Gold);
            Place(S,27,128,526,36);
            Place(Text("MinLabel",TEXT("慢   10%"),14,Mint),30,169,0,0);
            Place(Text("MaxLabel",TEXT("300%   快"),14,Mint),466,169,0,0);
            Place(Text("Explanation",TEXT("同时调整水平和垂直视角速度，自动保存。"),14),30,207,0,0);
            Button("BackButton",TEXT("返回   ESC"),30,252,178,NAME_None,true);
            Button("ResetButton",TEXT("恢复默认"),374,252,176);
        }
        else if(Page=="Pause")
        {
            Menu(420,365,"PauseTitle",TEXT("已暂停"));
            Button("ResumeButton",TEXT("返回游戏   ESC"),30,83,360,NAME_None,true);
            Button("SettingsButton",TEXT("设置"),30,149,360);
            Button("RestartButton",TEXT("重新开始"),30,215,360);
            Button("QuitButton",TEXT("退出"),30,281,360);
        }
        else if(Page=="Shop")
        {
            Menu(930,644,"ShopTitle",TEXT("潜艇补给站    /    20 金币"));
            for(int I=0;I<Burger::Catalog().Num();++I)
            {
                const auto& O=Burger::Catalog()[I];
                Button(*FString::Printf(TEXT("Offer%d"),I),FString::Printf(TEXT("%s     %d 金币     %s"),*O.Name,O.Cost,*O.Detail),
                    30,84+I*56,870,*FString::Printf(TEXT("Row%d"),I));
            }
            Place(Text("Notice",TEXT("升级效果"),16,Gold),30,555,0,0);
            Button("ResumeButton",TEXT("返回游戏   ESC"),675,559,225,NAME_None,true);
        }
        else
        {
            Menu(640,238,"VictoryTitle",TEXT("订单完成！"));
            Place(Text("Summary",TEXT("用时 10:43     制作 500     售出 500     升级 8 / 8"),18),30,89,0,0);
            Button("RestartButton",TEXT("再玩一局"),30,155,278,NAME_None,true);
            Button("QuitButton",TEXT("退出"),332,155,278);
        }
    }
};
}
bool ABurgerRoom::CreateLayouts()
{
    for(FString Page:{TEXT("HUD"),TEXT("Pause"),TEXT("Settings"),TEXT("Shop"),TEXT("Result")})
    {
        const FString Name=TEXT("WBP_")+Page;
        const FString Path=TEXT("/Game/ProjectBurger/UI/")+Name;
        if(FPackageName::DoesPackageExist(Path))
        {
            if(!LoadObject<UWidgetBlueprint>(nullptr,*(Path+TEXT(".")+Name))) return false;
            continue;
        }
        auto* Package=CreatePackage(*Path);
        UClass* Parent=Page=="HUD"?UBurgerHUD::StaticClass():UUserWidget::StaticClass();
        auto* BP=FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(Package,*Name,BPTYPE_Normal,Parent,UCanvasPanel::StaticClass());
        if(!BP) return false;
        FScreenBuilder Builder{BP,CastChecked<UCanvasPanel>(BP->WidgetTree->RootWidget)};
        Builder.Build(Page);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        if(BP->Status==BS_Error) return false;
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Standalone|RF_Public;
        if(!UPackage::SavePackage(Package,BP,*FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension()),Args)) return false;
    }
    return true;
}
#endif
