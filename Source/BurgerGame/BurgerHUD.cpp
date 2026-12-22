#include "BurgerHUD.h"
#include "BurgerWorld.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Slider.h"
#include "Components/ProgressBar.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
UClass* Layout(const TCHAR* Name)
{
    const FString Path=FString::Printf(TEXT("/Game/ProjectBurger/UI/WBP_%s.WBP_%s_C"),Name,Name);
    return LoadClass<UUserWidget>(nullptr,*Path);
}
template<class T>
T* Control(UUserWidget* Screen,FName Name)
{
    T* W=Cast<T>(Screen->GetWidgetFromName(Name));
    if(!W) UE_LOG(LogTemp,Error,TEXT("Restore control %s in %s"),*Name.ToString(),*Screen->GetClass()->GetName());
    return W;
}
}
UBurgerHUD* UBurgerHUD::CreateScreens(ABurgerPilot* P)
{
    auto* Class=Layout(TEXT("HUD"));
    if(!Class || !Class->IsChildOf(StaticClass())) return nullptr;
    auto* HUD=CreateWidget<UBurgerHUD>(P,Class);
    if(!HUD) return nullptr;
    HUD->Pilot=P;
    HUD->Panels.Add(nullptr);
    // Keep panel order aligned with EPanel.
    for(auto Name:{TEXT("Shop"),TEXT("Pause"),TEXT("Settings"),TEXT("Result")})
    {
        UClass* PageClass=Layout(Name);
        if(!PageClass) return nullptr;
        HUD->Panels.Add(CreateWidget<UUserWidget>(P,PageClass));
        if(!HUD->Panels.Last()) return nullptr;
    }
    if(!HUD->BindScreens()) return nullptr;
    HUD->AddToViewport();
    for(auto Page:HUD->Panels) if(Page)
    {
        Page->SetVisibility(ESlateVisibility::Collapsed);
        Page->AddToViewport(10);
    }
    return HUD;
}
void UBurgerHUD::CloseScreens()
{
    for(auto Page:Panels) if(Page) Page->RemoveFromParent();
    RemoveFromParent();
}
bool UBurgerHUD::BindScreens()
{
    UUserWidget* Pause=Panels[int(EPanel::Pause)];
    UUserWidget* Shop=Panels[int(EPanel::Shop)];
    UUserWidget* Won=Panels[int(EPanel::Won)];
    SettingsBox=Panels[int(EPanel::Settings)];
    Stats=Control<UTextBlock>(this,"Stats");
    Machine=Control<UTextBlock>(this,"Machine");
    Hint=Control<UTextBlock>(this,"Hint");
    Toast=Control<UTextBlock>(this,"Toast");
    Reticle=Control<UWidget>(this,"Reticle");
    HintBox=Control<UWidget>(this,"HintBox");
    OrderBox=Control<UWidget>(this,"OrderBox");
    Order=Control<UProgressBar>(this,"OrderProgress");
    Percent=Control<UTextBlock>(SettingsBox,"Percent");
    ShopTitle=Control<UTextBlock>(Shop,"ShopTitle");
    MenuNote=Control<UTextBlock>(Shop,"Notice");
    Result=Control<UTextBlock>(Won,"Summary");
    SettingsButton=Control<UButton>(Pause,"SettingsButton");
    SensitivitySlider=Control<USlider>(SettingsBox,"SensitivitySlider");
    if(!Stats || !Machine || !Hint || !Toast || !Reticle || !HintBox || !OrderBox || !Order ||
       !Percent || !ShopTitle || !MenuNote || !Result || !SettingsButton || !SensitivitySlider) return false;
    BuildQualityPanel();
    SettingsButton->OnClicked.AddDynamic(this,&UBurgerHUD::OpenSettings);
    SensitivitySlider->OnValueChanged.AddDynamic(this,&UBurgerHUD::ChangeSensitivity);
    SensitivitySlider->OnMouseCaptureEnd.AddDynamic(this,&UBurgerHUD::StoreSensitivity);
    SensitivitySlider->SetMinValue(Pilot->MinSensitivity);
    SensitivitySlider->SetMaxValue(Pilot->MaxSensitivity);
#define BIND_BUTTON(Page,Name,Handler) do { auto* Button=Control<UButton>(Page,Name); if(!Button) return false; Button->OnClicked.AddDynamic(this,&UBurgerHUD::Handler); } while(false)
    BIND_BUTTON(Pause,"ResumeButton",Resume);
    BIND_BUTTON(Pause,"RestartButton",Restart);
    BIND_BUTTON(Pause,"QuitButton",Quit);
    BIND_BUTTON(SettingsBox,"BackButton",BackToPause);
    BIND_BUTTON(SettingsBox,"ResetButton",ResetSensitivity);
    BIND_BUTTON(Won,"RestartButton",Restart);
    BIND_BUTTON(Won,"QuitButton",Quit);
    BIND_BUTTON(Shop,"ResumeButton",Resume);
    BIND_BUTTON(Shop,"Offer0",Buy0);
    BIND_BUTTON(Shop,"Offer1",Buy1);
    BIND_BUTTON(Shop,"Offer2",Buy2);
    BIND_BUTTON(Shop,"Offer3",Buy3);
    BIND_BUTTON(Shop,"Offer4",Buy4);
    BIND_BUTTON(Shop,"Offer5",Buy5);
    BIND_BUTTON(Shop,"Offer6",Buy6);
    BIND_BUTTON(Shop,"Offer7",Buy7);
#undef BIND_BUTTON
    for(int I=0;I<Burger::Catalog().Num();++I)
    {
        auto* Row=Control<UTextBlock>(Shop,*FString::Printf(TEXT("Row%d"),I));
        if(!Row) return false;
        Rows.Add(Row);
    }
    return true;
}

void UBurgerHUD::BuildQualityPanel()
{
    auto* Root=CastChecked<UCanvasPanel>(WidgetTree->RootWidget);
    auto* Frame=WidgetTree->ConstructWidget<UBorder>();
    QualityBox=Frame;
    Frame->SetBrushColor({.005f,.028f,.06f,.96f});
    Frame->SetPadding(FMargin(18,12));
    auto* PanelSlot=Root->AddChildToCanvas(Frame);
    PanelSlot->SetAnchors(FAnchors(1,.5));
    PanelSlot->SetAlignment({1,.5});
    PanelSlot->SetPosition({-24,0});
    PanelSlot->SetSize({365,302});
    auto* Body=WidgetTree->ConstructWidget<UCanvasPanel>();
    Frame->SetContent(Body);
    auto Place=[&](UWidget* Child,double X,double Y,double W,double H)
    {
        auto* Layout=Body->AddChildToCanvas(Child);
        Layout->SetPosition({X,Y});
        Layout->SetSize({W,H});
    };
    auto Label=[&](const TCHAR* Name,double Y)
    {
        auto* Block=WidgetTree->ConstructWidget<UTextBlock>();
        Block->SetText(FText::FromString(Name));
        Block->SetFontSize(16);
        Place(Block,0,Y,329,30);
        return Block;
    };
    QualityTitle=Label(TEXT(""),0);
    QualityTitle->SetColorAndOpacity(FLinearColor(1,.73f,.15f));
    const TCHAR* Names[]={TEXT("熟度"),TEXT("脆壳"),TEXT("肉汁")};
    for(int I=0;I<3;++I)
    {
        const double Y=37+I*55;
        Label(Names[I],Y);
        QualityValues[I]=Label(TEXT(""),Y);
        QualityValues[I]->SetJustification(ETextJustify::Right);
        for(int J=0;J<(I==1?2:1);++J)
        {
            auto* Bar=WidgetTree->ConstructWidget<UProgressBar>();
            Meters[I==2?3:I+J]=Bar;
            Place(Bar,J*168,Y+31,I==1?161:329,10);
        }
    }
    Technique=WidgetTree->ConstructWidget<UTextBlock>();
    Technique->SetFontSize(14);
    Technique->SetColorAndOpacity(FLinearColor(.4f,1,.89f));
    Place(Technique,0,206,330,77);
    QualityBox->SetVisibility(ESlateVisibility::Collapsed);
}

void UBurgerHUD::RefreshQuality()
{
    using namespace Burger;
    const auto& R=Pilot->Mode->Run;
    const auto& G=R.Grid;
    const int I=G.Side==1?0:Pilot->Target==EStation::Grill?G.Target(Pilot->Aim):INDEX_NONE;
    const bool Active=I!=INDEX_NONE && G.Cells[I].Heat!=EHeat::Empty;
    const bool Pending=!R.Book.Portions.IsEmpty() && (G.Side==1 || Pilot->Target==EStation::Stack);
    const bool Visible=Pilot->Panel==EPanel::Play && !Pilot->Mode->Perf && (Active || Pending);
    QualityBox->SetVisibility(Visible?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);
    if(!Visible) return;
    const auto Q=Active?G.Cells[I].Quality():R.Book.Portions[0].Quality;
    const bool Lift=Active && G.Cells[I].Heat==EHeat::Done;
    FString Title;
    if(!Active || Lift)
    {
        const int Points=Active?G.Cells[I].Score(R.Tune,true):R.Book.NextGrade();
        Title=FString::Printf(TEXT("%s   /   %s   %d 金币"),Lift?TEXT("现在出锅"):TEXT("待装肉饼"),Grade(Points),R.Tune.Price+R.Tune.Bonus(Points));
    }
    else
    {
        const auto& C=G.Cells[I];
        Title=FString::Printf(TEXT("%s   /   %s   ·   翻面 %d 次"),G.PowerName(),
            C.Heat==EHeat::Flying?TEXT("腾空"):C.Pressing?TEXT("按压中"):C.Face()?TEXT("反面"):TEXT("正面"),C.Flips);
    }
    if(Active)
    {
        const auto& C=G.Cells[I];
        Technique->SetText(FText::FromString(FString::Printf(
            TEXT("正 / 反  ·  煎制 %.1f / %.1f 秒\n按压 %.2f / %.2f 秒    暴击 +%d\n翻面节点   20 / 40 / 60 / 80%%"),
            C.Contact[0],C.Contact[1],C.Pressed[0],C.Pressed[1],C.Criticals)));
    }
    else Technique->SetText(FText::FromString(FString::Printf(TEXT("品质 %d 分    出锅后品质锁定"),R.Book.NextGrade())));
    QualityTitle->SetText(FText::FromString(Title));
    const FLinearColor Gold(1,.52f,.08f), Mint(.13f,1,.56f), Red(1,.14f,.08f), Blue(.1f,.72f,1);
    auto Meter=[&](int Index,double Value,FLinearColor Color)
    {
        Meters[Index]->SetFillColorAndOpacity(Color);
        Meters[Index]->SetPercent(float(Value*.01));
    };
    Meter(0,Q.Doneness,Q.JustRight()?Mint:Q.Doneness>Q.Overdone?Red:Gold);
    Meter(1,Q.FirstCrust,Q.FirstBurnt?Red:Q.FirstCrust>=Q.Crisp?Mint:Gold);
    Meter(2,Q.SecondCrust,Q.SecondBurnt?Red:Q.SecondCrust>=Q.Crisp?Mint:Gold);
    Meter(3,Q.Juice,Q.Moist()?Blue:Red);
    const TCHAR* Cook=Q.JustRight()?TEXT("刚好"):Q.Doneness>Q.Overdone?TEXT("过熟"):Q.Doneness<1?TEXT("生肉"):TEXT("未熟");
    const TCHAR* Crust=Q.FirstBurnt || Q.SecondBurnt?TEXT("焦黑"):Q.Golden()?TEXT("双面金黄"):TEXT("正 / 反");
    const TCHAR* Juice=Q.Moist()?TEXT("多汁"):Q.Juice>30?TEXT("偏干"):TEXT("干柴");
    auto PercentOf=[](double Value){ return FMath::FloorToInt(Value+1e-7); };
    const int Done=Q.Doneness>Q.Overdone+1e-7?FMath::CeilToInt(Q.Doneness):PercentOf(Q.Doneness);
    QualityValues[0]->SetText(FText::FromString(FString::Printf(TEXT("%s    %d%%"),Cook,Done)));
    QualityValues[1]->SetText(FText::FromString(FString::Printf(TEXT("%s    %d%% / %d%%"),Crust,PercentOf(Q.FirstCrust),PercentOf(Q.SecondCrust))));
    QualityValues[2]->SetText(FText::FromString(FString::Printf(TEXT("%s    %d%%"),Juice,PercentOf(Q.Juice))));
}
void UBurgerHUD::OpenSettings(){ Pilot->Menu(EPanel::Settings); }
void UBurgerHUD::BackToPause(){ Pilot->Menu(EPanel::Pause); }
void UBurgerHUD::Resume(){ Pilot->Menu(EPanel::Play); }
void UBurgerHUD::Quit(){ UKismetSystemLibrary::QuitGame(Pilot,Pilot,EQuitPreference::Quit,false); }
void UBurgerHUD::Restart()
{
    UGameplayStatics::SetGamePaused(Pilot,false);
    UGameplayStatics::OpenLevel(Pilot,FName(*UGameplayStatics::GetCurrentLevelName(Pilot)));
}
void UBurgerHUD::ChangeSensitivity(float Value)
{
    Pilot->SetSensitivityPercent(FMath::RoundToInt(Value));
    Percent->SetText(FText::FromString(FString::Printf(TEXT("%d%%"),Pilot->GetSensitivityPercent())));
}
void UBurgerHUD::StoreSensitivity(){ Pilot->SaveSensitivity(); }
void UBurgerHUD::ResetSensitivity()
{
    ChangeSensitivity(Pilot->DefaultSensitivity);
    SensitivitySlider->SetValue(Pilot->GetSensitivityPercent());
    StoreSensitivity();
}
void UBurgerHUD::Buy(int Index)
{
    if(Pilot->Panel!=EPanel::Shop) return;
    Pilot->Mode->Run.Buy(Index);
    NextStats=0;
    Refresh(Pilot);
}
void UBurgerHUD::Refresh(ABurgerPilot* P)
{
    auto& R=P->Mode->Run;
    auto& B=R.Book;
    const bool Playing=P->Panel==EPanel::Play;
    auto Show=[](UWidget* W,bool On){W->SetVisibility(On?ESlateVisibility::SelfHitTestInvisible:ESlateVisibility::Collapsed);};
    for(int I=1;I<Panels.Num();++I) Show(Panels[I],I==int(P->Panel));
    Show(OrderBox,!P->Mode->Perf);
    Show(Reticle,Playing && !P->Mode->Perf);
    Show(HintBox,Playing && !P->Mode->Perf);
    Show(Toast,Playing && !P->Mode->Perf);
    RefreshQuality();
    if(P->Mode->Perf && Playing)
    {
        Stats->SetText(FText::FromString(P->Mode->Summary()));
        Machine->SetText(FText::FromString(TEXT("性能实验室    /    已创建数量包含被遮挡实例")));
        return;
    }
    Hint->SetText(FText::FromString(P->Prompt()));
    Toast->SetText(FText::FromString(R.Now<P->NoticeUntil?P->Notice:FString()));
    if(NextStats>R.Now) return;
    NextStats=R.Now+.12;
    Order->SetPercent(FMath::Min(1.f,float(B.Sold)/R.Tune.Goal));
    if(P->Panel==EPanel::Settings)
    {
        SensitivitySlider->SetValue(P->GetSensitivityPercent());
        ChangeSensitivity(P->GetSensitivityPercent());
    }
    if(P->Panel==EPanel::Won)
        Result->SetText(FText::FromString(FString::Printf(TEXT("用时 %02d:%02d     制作 %d     售出 %d     升级 %d / 8"),int(R.Now)/60,int(R.Now)%60,B.Made,B.Sold,R.Owned.Num())));
    if(P->Panel==EPanel::Shop)
    {
        ShopTitle->SetText(FText::FromString(FString::Printf(TEXT("潜艇补给站    /    %d 金币"),B.Coins)));
        MenuNote->SetText(FText::FromString(R.Now<P->NoticeUntil?P->Notice:TEXT("")));
        for(int I=0;I<Rows.Num();++I)
        {
            const auto& O=Burger::Catalog()[I];
            FString Why=R.Reason(I), Need=TEXT("初始");
            for(const auto& Other:Burger::Catalog()) if(Other.Id==O.Need) Need=Other.Name;
            Rows[I]->SetText(FText::FromString(FString::Printf(TEXT("%s    %d 金币    %s    前置 %s    •    %s"),*O.Name,O.Cost,*O.Detail,*Need,Why.IsEmpty()?TEXT("购买"):*Why)));
        }
    }
    Machine->SetText(FText::FromString(FString::Printf(TEXT("收集  %s     烤架  %s     出餐  %s     %s"),
        !R.Collector?TEXT("手动"):R.Grid.Count(Burger::EHeat::Done)?TEXT("运行"):TEXT("等熟肉"),
        !R.Robot?TEXT("手动"):B.Queue+B.Active+B.Meat>=R.Tune.Backlog?TEXT("等下游"):TEXT("运行"),
        !R.Dispatch?TEXT("手动"):B.Active||B.Stock?TEXT("运行"):TEXT("等原料"),
        B.Stock>588?*FString::Printf(TEXT("另存 %d"),B.Stock-588):TEXT(""))));
    const FString Assembly=R.Manual()?FString::Printf(TEXT("手动拼装 %d / %d"),B.Layers,Burger::LayerCount):
        FString::Printf(TEXT("排队 %d    拼装 %.0f%%    %.1f秒/个"),B.Queue,100*B.Progress,R.Tune.Assembly);
    FString Quality=FString::Printf(TEXT("库存价值 %d 金币"),B.Value(R.Tune.Price));
    if(!B.Portions.IsEmpty()) Quality+=FString::Printf(TEXT("    待装肉饼 %s · %d 金币"),
        Burger::Grade(B.NextGrade()),R.Tune.Price+R.Tune.Bonus(B.NextGrade()));
    Quality+=FString::Printf(TEXT("    火力 %d / 5  %s    端餐 %d  ·  %d 金币    %s"),
        R.Grid.Power+1,R.Grid.PowerName(),B.Carried,B.CarryValue(R.Tune.Price),
        P->Sprinting?(R.Now<P->DashUntil?TEXT("冲刺！"):TEXT("快跑")):R.Now<P->DashReady?TEXT("冲刺恢复中"):TEXT("Shift 冲刺"));
    Stats->SetText(FText::FromString(FString::Printf(
        TEXT("深海汉堡社    /    %02d:%02d      金币 %d      已售 %d / %d\n生肉 %d    熟肉 %d    %s    库存 %d    累计制作 %d\n锅铲 ×%d    烤架 %d 格    制作 %.1f /分    销售 %.1f /分    TAB 升级    P / ESC 暂停\n%s"),
        int(R.Now)/60,int(R.Now)%60,B.Coins,B.Sold,R.Tune.Goal,B.Raw,B.Meat,*Assembly,B.Stock,B.Made,R.Grid.Width*R.Grid.Width,R.Grid.Side*R.Grid.Side,R.Rate(false),R.Rate(true),*Quality)));
}
