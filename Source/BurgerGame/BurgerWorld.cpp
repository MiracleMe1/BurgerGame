#include "BurgerWorld.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "BurgerHUD.h"
#include "UnrealClient.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
constexpr auto ControlsSection=TEXT("BurgerGame.Controls");
constexpr auto SensitivityKey=TEXT("MouseSensitivityPercent");
}

ABurgerMode::ABurgerMode()
{
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=ABurgerCook::StaticClass();
    PlayerControllerClass=ABurgerPilot::StaticClass();
}
void ABurgerMode::BeginPlay()
{
    Super::BeginPlay();
    Perf=GetWorld()->GetMapName().EndsWith(TEXT("L_PerformanceTest"));
    if(Perf)
    {
        Room=GetWorld()->SpawnActor<ABurgerRoom>();
        Bench=FParse::Param(FCommandLine::Get(),TEXT("BurgerBench"));
        int Requested=1;
        FParse::Value(FCommandLine::Get(),TEXT("BurgerTier="),Requested);
        SetTier(Requested);
    }
    else
    {
        for(TActorIterator<ABurgerRoom> It(GetWorld());It;++It){ Room=*It; break; }
        if(!Room || !Room->Build())
        {
            UE_LOG(LogTemp,Error,TEXT("Missing Kitchen layout or duplicate role. Check Kitchen_Scenery, or run ./Burger.ps1 Init."));
            Room=nullptr;
        }
    }
}
void ABurgerMode::Tick(float Delta)
{
    Super::Tick(Delta);
    if(!Room) return;
    if(Perf){Sample(); return;}
    Run.Step(Delta);
    auto* P=Cast<ABurgerPilot>(GetWorld()->GetFirstPlayerController());
    if(P && P->GetPawn()) Room->UpdateColdRoom(P->GetPawn()->GetActorLocation(),Run.Now,Delta);
    if(FParse::Param(FCommandLine::Get(),TEXT("BurgerSmoke")) || FParse::Param(FCommandLine::Get(),TEXT("BurgerPackedSmoke"))) Smoke();
    Room->Produce(Run);
    if(auto* Cook=P?Cast<ABurgerCook>(P->GetPawn()):nullptr) Room->UpdateTray(Cook,Run.Book.Carried>0);
    Room->Draw(Run.Grid,Run.Tune,P?P->Aim:FVector2D(-1,-1));
}

void ABurgerPilot::SetupInputComponent()
{
    Super::SetupInputComponent();
    if(Mapping) return;
    auto* IC=CastChecked<UEnhancedInputComponent>(InputComponent);
    Mapping=NewObject<UInputMappingContext>(this);
    TArray<FKey> Keys={EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::MouseX,EKeys::MouseY,
        EKeys::LeftShift,EKeys::LeftMouseButton,EKeys::E,EKeys::Tab,EKeys::Escape,
        EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::R,EKeys::RightMouseButton,EKeys::MouseScrollUp,EKeys::MouseScrollDown};
    for(int K=0;K<Keys.Num();++K)
    {
        auto* Action=NewObject<UInputAction>(Mapping);
        if(K==4 || K==5) Action->ValueType=EInputActionValueType::Axis1D;
        Action->bTriggerWhenPaused=(K==10);
        Mapping->MapKey(Action,Keys[K]);
        // PIE can consume Escape before the player controller sees it.
        if(Keys[K]==EKeys::Escape) Mapping->MapKey(Action,EKeys::P);
        IC->BindAction(Action,K<6?ETriggerEvent::Triggered:ETriggerEvent::Started,this,&ABurgerPilot::Press,K);
        if(K==6 || K==19)
            for(auto Event:{ETriggerEvent::Completed,ETriggerEvent::Canceled})
                IC->BindAction(Action,Event,this,&ABurgerPilot::Release,K);
    }
}

void ABurgerPilot::BeginPlay()
{
    Super::BeginPlay();
    Mode=GetWorld()->GetAuthGameMode<ABurgerMode>();
    if(Mode && !FParse::Param(FCommandLine::Get(),TEXT("BurgerSmoke"))) Mode->Run.Grid.Dice.GenerateNewSeed();
    LoadSensitivity();
    if(auto* S=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        S->AddMappingContext(Mapping,0);
    SetControlRotation({-13,0,0});
    SetInputMode(FInputModeGameOnly());
    Release(6);
    View=UBurgerHUD::CreateScreens(this);
    if(!View) return;
    Mode->Run.Feedback.AddUObject(this,&ABurgerPilot::Feedback);
}
void ABurgerPilot::EndPlay(const EEndPlayReason::Type Reason)
{
    SaveSensitivity();
    if(auto* S=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        S->RemoveMappingContext(Mapping);
    if(Speaker) Speaker->Stop();
    if(Mode) Mode->Run.Feedback.RemoveAll(this);
    if(View) View->CloseScreens();
    Super::EndPlay(Reason);
}
void ABurgerPilot::SetSensitivityPercent(int Percent)
{
    SensitivityPercent=FMath::Clamp(Percent,MinSensitivity,MaxSensitivity);
}
void ABurgerPilot::LoadSensitivity(const FString& Filename)
{
    SensitivityIni=Filename.IsEmpty()?FPaths::ProjectSavedDir()/TEXT("Config/BurgerControls.ini"):Filename;
    int Percent=DefaultSensitivity;
    FConfigFile Controls;
    if(FPaths::FileExists(SensitivityIni)) Controls.Read(SensitivityIni);
    Controls.GetInt(ControlsSection,SensitivityKey,Percent);
    SetSensitivityPercent(Percent);
    SavedSensitivityPercent=SensitivityPercent;
}
void ABurgerPilot::SaveSensitivity()
{
    if(SensitivityPercent==SavedSensitivityPercent || SensitivityIni.IsEmpty()) return;
    FConfigFile Controls;
    Controls.SetInt64(ControlsSection,SensitivityKey,SensitivityPercent);
    if(Controls.Write(SensitivityIni,false)) SavedSensitivityPercent=SensitivityPercent;
    else UE_LOG(LogTemp,Warning,TEXT("Could not save mouse sensitivity to %s"),*SensitivityIni);
}
void ABurgerPilot::Press(const FInputActionValue& Value,int Key)
{
    auto* Cook=Cast<ABurgerCook>(GetPawn());
    if(!Cook || !Mode || !View) return;
    if(Key==10 && Panel!=EPanel::Won)
    {
        Menu(Panel==EPanel::Play || Panel==EPanel::Settings ? EPanel::Pause : EPanel::Play);
        return;
    }
    if(Mode->Perf)
    {
        if(Key>=11 && Key<=18 && Panel==EPanel::Play) Mode->SetTier(Key==18?Mode->Tier:Key-10);
        return;
    }
    if(Key==9 && (Panel==EPanel::Play || Panel==EPanel::Shop)){Menu(Panel==EPanel::Shop?EPanel::Play:EPanel::Shop);return;}
    if(Panel!=EPanel::Play) return;
    const float LookScale=Mode->Run.Tune.Sensitivity*(SensitivityPercent/100.f);
    switch(Key)
    {
        case 0: case 1: Cook->AddMovementInput(Cook->GetActorForwardVector(),Key==0?1:-1); break;
        case 2: case 3: Cook->AddMovementInput(Cook->GetActorRightVector(),Key==3?1:-1); break;
        case 4: AddYawInput(Value.Get<float>()*LookScale); break;
        case 5: AddPitchInput(-Value.Get<float>()*LookScale); break;
        case 6:
            Sprinting=true;
            if(Mode->Run.Now>=DashReady)
            {
                DashUntil=Mode->Run.Now+.22;
                DashReady=Mode->Run.Now+1.25;
            }
            Cook->GetCharacterMovement()->MaxWalkSpeed=Mode->Run.Now<DashUntil?Mode->Run.Tune.Dash:Mode->Run.Tune.Sprint;
            break;
        case 7:
            FocusTarget();
            if(Target==EStation::HeatDial) SetPower(1);
            else Swing();
            break;
        case 8: Use(); break;
        case 19:
            FocusTarget();
            if(Target==EStation::HeatDial) SetPower(-1);
            else if(Target==EStation::Grill) Mode->Run.StartPress(Aim);
            break;
        case 20: case 21:
            FocusTarget();
            if(Target==EStation::HeatDial) SetPower(Key==20?1:-1);
            break;
    }
}
void ABurgerPilot::SetPower(int Delta)
{
    auto& G=Mode->Run.Grid;
    G.AdjustPower(Delta);
    Feedback(FString::Printf(TEXT("火力 %d / 5    %s"),G.Power+1,G.PowerName()),1);
}
void ABurgerPilot::Release(int Key)
{
    if(Key==19 && Mode) Mode->Run.EndPress();
    if(Key==6 && Mode)
    {
        Sprinting=false;
        DashUntil=0;
        if(auto* Cook=Cast<ABurgerCook>(GetPawn())) Cook->GetCharacterMovement()->MaxWalkSpeed=Mode->Run.Tune.Walk;
    }
}
void ABurgerPilot::FocusTarget()
{
    if(Mode && Mode->Room) Target=Mode->Room->Trace(this,Mode->Run.Tune.Reach,Mode->Run.Grid,Aim,Tray);
}
void ABurgerPilot::Swing()
{
    if(Mode->Run.Now-SwingAt+1e-8<Mode->Run.Tune.Cooldown) return;
    FocusTarget();
    SwingAt=Mode->Run.Now;
    if(Target!=EStation::Grill || !Mode->Run.Flip(Aim)) Feedback(TEXT(""),4);
}
void ABurgerPilot::Use()
{
    FocusTarget();
    auto& R=Mode->Run;
    if(Target==EStation::Grill) R.UseGrill(Aim);
    else if(Target==EStation::ColdDoor)
    {
        Mode->Room->OpenColdRoom(R.Now);
        Feedback(TEXT("冷库门已打开，进库后瞄准肉饼架"),1);
    }
    else if(Target==EStation::Supply && GetPawn() && Mode->Room->InsideColdRoom(GetPawn()->GetActorLocation()))
        R.TakeRaw();
    else if(Target==EStation::Shop) Menu(EPanel::Shop);
    else if(Target==EStation::Stack)
    {
        if(!R.Manual()) R.Submit();
        else if(R.Book.Layers==Burger::LayerCount) R.Pack();
        else if(!R.AddLayer(Tray)) Feedback(R.Book.Layers==0 && !R.Book.Meat?
            TEXT("先去烤架收取熟肉"):FString::Printf(TEXT("请先放%s"),Burger::Ingredient(R.Book.Layers)),3);
    }
    else if(Target==EStation::Stock)
    {
        const int N=R.PickUp();
        if(N) Feedback(FString::Printf(TEXT("取餐 × %d   送到 SERVE 出餐口"),N),1);
    }
    else if(Target==EStation::Sell) R.Sell();
}
FString ABurgerPilot::Prompt() const
{
    using namespace Burger;
    const auto& R=Mode->Run;
    const auto& G=R.Grid;
    const auto& B=R.Book;
    const bool Inside=GetPawn() && Mode->Room && Mode->Room->InsideColdRoom(GetPawn()->GetActorLocation());
    if(Target==EStation::ColdDoor && !Mode->Room->DoorOpen)
        return TEXT("E  打开冷库门");
    if(!Inside && Mode->Room && Mode->Room->DoorOpen && !Mode->Room->Visited && !B.Raw)
        return TEXT("走进冷库，瞄准货架上的肉饼按 E");
    if(Target==EStation::HeatDial)
        return FString::Printf(TEXT("火力 %d / 5   %s    滚轮调节   左键升火 / 右键降火"),G.Power+1,G.PowerName());
    if(Target==EStation::Sell) return B.Carried?FString::Printf(TEXT("E  出餐 × %d   +%d 金币"),B.Carried,B.CarryValue(R.Tune.Price)):
        B.Stock?TEXT("先去 STOCK 取餐"):TEXT("请把做好的汉堡送来");
    if(Target==EStation::Stock && B.Stock) return FString::Printf(TEXT("E  端起库存 × %d    价值 %d"),B.Stock,B.Value(R.Tune.Price));
    if(B.Carried && !(Target==EStation::Stack && (B.Layers || B.Meat)) && Target!=EStation::Grill && !Inside)
        return FString::Printf(TEXT("手持 %d 份   送到条纹棚下的 SERVE 出餐口"),B.Carried);
    if(Target==EStation::Shop) return TEXT("E  打开升级终端");
    if(Target==EStation::Stack)
    {
        if(!R.Manual()) return B.Meat?FString::Printf(TEXT("E  提交 %d 块自动拼装"),B.Meat):B.Stock?TEXT("去 STOCK 取餐，再送到 SERVE 出餐口"):TEXT("自动拼装台  /  等待熟肉");
        if(B.Layers==LayerCount) return FString::Printf(TEXT("%s汉堡  %d 金币   E  端起送餐"),Grade(B.NextGrade()),R.Tune.Price+R.Tune.Bonus(B.NextGrade()));
        if(!B.Layers && !B.Meat) return TEXT("先去 GRILL 收取一块熟肉");
        return FString::Printf(TEXT("%d / %d    %s%s"),B.Layers+1,LayerCount,
            Tray==B.Layers?TEXT("E  放上"):TEXT("瞄准金边食材盘  /  "),Ingredient(B.Layers));
    }
    if(Target==EStation::Stock) return TEXT("库存为空");
    if(Inside)
    {
        if(R.Robot) return TEXT("已开启自动供料");
        const int N=FMath::Min(G.Count(EHeat::Empty)-B.Raw,G.Width*G.Width);
        if(N>0 && Target==EStation::Supply) return FString::Printf(TEXT("E  从冷库取生肉饼 × %d    手持 %d"),N,B.Raw);
        if(N>0 && !B.Raw) return TEXT("瞄准货架上的红色肉饼，按 E 取肉");
        return B.Raw?TEXT("带肉饼回 GRILL，按 E 下肉   /   离开后自动关门"):TEXT("烤架已满");
    }
    if(Target==EStation::Grill)
    {
        const int I=G.Target(Aim);
        if(I!=INDEX_NONE)
        {
            const auto& C=G.Cells[I];
            if(C.Heat==EHeat::Empty && B.Raw) return FString::Printf(TEXT("E  下肉 × %d"),FMath::Min(B.Raw,G.Select(Aim,C.Heat).Num()));
            if(C.Heat==EHeat::Flying) return TEXT("翻面中，腾空暂停受热");
            if(C.OnPlate())
            {
                const int Node=C.Node(R.Tune);
                if(Node!=INDEX_NONE)
                    return FString::Printf(TEXT("熟度 %d%% 节点   左键翻面   %.0f%% 暴击率%s"),(Node+1)*20,
                        R.Tune.CriticalChance*100,C.Heat==EHeat::Done?TEXT("   /   E 出锅"):TEXT(""));
                if(C.Heat==EHeat::Done) return FString::Printf(TEXT("E  出锅 × %d   /   左键继续翻面"),G.Select(Aim,C.Heat).Num());
                if(C.Pressing) return TEXT("按压中   松开右键停压   /   左键翻面");
                if(C.Cook>=40 && !C.Flips) return TEXT("左键翻面，让另一面接触烤盘");
                return TEXT("左键翻面   /   按住右键压肉   /   绿区翻面可暴击");
            }
        }
    }
    if(B.Carried) return TEXT("已端起汉堡，送到 SERVE 出餐口");
    if(G.Count(EHeat::Done) && !R.Collector) return TEXT("肉饼已熟，瞄准肉饼按 E 出锅");
    if(G.Count(EHeat::Ready) && !R.Robot) return TEXT("瞄准肉饼，左键翻面");
    if(B.Raw) return TEXT("瞄准 GRILL 空格，按 E 下肉");
    if(B.Layers || B.Meat) return R.Manual()?TEXT("到右侧 STACK 拼装汉堡"):TEXT("到 STACK 提交熟肉");
    if(B.Stock) return TEXT("去 STOCK 取餐，再送到 SERVE 出餐口");
    if(B.Coins>=Catalog()[0].Cost && R.Owned.IsEmpty()) return TEXT("按 Tab 购买加宽锅铲");
    if(B.Active) return TEXT("正在自动拼装，可继续烹饪");
    if(G.Count(EHeat::First) || G.Count(EHeat::Second) || G.Count(EHeat::Flying)) return TEXT("煎制中…  左键翻面，按住右键压肉");
    return R.Robot?TEXT("烤架自动运行中"):TEXT("去烤炉左侧的雪花冷库，按 E 开门");
}
void ABurgerPilot::PlayerTick(float Delta)
{
    Super::PlayerTick(Delta);
    if(!Mode || !Mode->Room || !View) return;
    if(Mode->Run.Won && Panel!=EPanel::Won) Menu(EPanel::Won);
    if(Panel!=EPanel::Play || Mode->Perf){View->Refresh(this);return;}
    FocusTarget();
    auto& R=Mode->Run;
    if(R.PressTarget!=INDEX_NONE && (Target!=EStation::Grill || R.Grid.Target(Aim)!=R.PressTarget ||
        !R.Grid.Cells[R.PressTarget].Pressing)) R.EndPress();
    if(auto* Cook=Cast<ABurgerCook>(GetPawn()))
    {
        auto* Move=Cook->GetCharacterMovement();
        Move->MaxWalkSpeed=!Sprinting?R.Tune.Walk:R.Now<DashUntil?R.Tune.Dash:R.Tune.Sprint;
        Move->MaxAcceleration=Sprinting && R.Now<DashUntil?6500:2048;
        Cook->Pose((R.Now-SwingAt)/R.Tune.Cooldown,R.Grid.Width);
    }
    View->Refresh(this);
}
void ABurgerPilot::Feedback(const FString& Message,int Sound)
{
    const double Now=Mode->Run.Now;
    if(!Message.IsEmpty()){ Notice=Message; NoticeUntil=Now+1.3; }
    if(Now-LastTone<.09 && Sound!=2) return;
    if(!Speaker)
    {
        Synth=NewObject<USoundWaveProcedural>(this);
        Synth->SetSampleRate(24000);
        Synth->NumChannels=1;
        Synth->Duration=INDEFINITELY_LOOPING_DURATION;
        Speaker=NewObject<UAudioComponent>(this);
        Speaker->bAutoActivate=false;
        Speaker->SetSound(Synth);
        Speaker->RegisterComponent();
        Speaker->Play();
    }
    LastTone=Now;
    const float Tones[]={155,600,875,115,325,475};
    const int Length=Sound==2?4800:2160;
    TArray<int16> PCM;
    PCM.Reserve(Length);
    double Phase=0;
    for(int I=0;I<Length;++I)
    {
        double U=double(I)/Length;
        Phase+=2*PI*Tones[Sound]*(Sound==2?(U<.5?1:1.5):1.4-.7*U)/24000;
        PCM.Add(int16(5100*FMath::Sin(Phase)*FMath::Sin(PI*U)));
    }
    Synth->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),Length*sizeof(int16));
}
void ABurgerPilot::Menu(EPanel Next)
{
    if(Panel==EPanel::Settings) SaveSensitivity();
    Panel=Next;
    Release(6);
    Release(19);
    UGameplayStatics::SetGamePaused(this,Panel==EPanel::Pause || Panel==EPanel::Settings || Panel==EPanel::Won);
    bShowMouseCursor=Panel!=EPanel::Play;
    if(bShowMouseCursor) SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    else SetInputMode(FInputModeGameOnly());
    if(!View) return;
    View->NextStats=0;
    View->Refresh(this);
}
void ABurgerMode::Smoke()
{
    auto* P=Cast<ABurgerPilot>(GetWorld()->GetFirstPlayerController());
    if(!P || !P->View || !P->GetPawn() || !P->Mapping)
    {
        if(Run.Now>15) FPlatformMisc::RequestExit(false);
        return;
    }
    if(Run.Now>115)
    {
        UE_LOG(LogTemp,Error,TEXT("Smoke timeout step %d position %s target %d aim %s"),Shot,*P->GetPawn()->GetActorLocation().ToString(),int(P->Target),*P->Aim.ToString());
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(Run.Now<ActionAt) return;
    auto* Cook=CastChecked<ABurgerCook>(P->GetPawn());
    const auto Look=[&](FVector Goal)
    {
        P->SetControlRotation((Goal-Cook->Eye->GetComponentLocation()).Rotation());
        ActionAt=Run.Now+.25;
        ++Shot;
    };
    auto Snap=[](const TCHAR* File){FScreenshotRequest::RequestScreenshot(File,true,false);};
    switch(Shot)
    {
        case 0:
            if(Run.Now<4) return;
            Snap(TEXT("BurgerStart.png"));
            ++Shot; ActionAt=Run.Now+.5; break;
        case 1:
            if(Cook->GetActorLocation().X<-208){P->Press(FInputActionValue(true),0);return;}
            ++Shot; ActionAt=Run.Now+.5; break;
        case 2: case 22:
            if(Cook->GetActorLocation().Y>-95){Cook->AddMovementInput(-FVector::RightVector);return;}
            Look({-207,-320,142}); Shot=40; break;
        case 40:
            if(P->Target!=EStation::ColdDoor || Room->DoorTravel!=0) return;
            Snap(TEXT("BurgerColdRoom.png"));
            Shot=41; ActionAt=Run.Now+.15; break;
        case 41:
            P->Use();
            if(!Room->DoorOpen || Run.Book.Raw) return;
            Shot=42; ActionAt=Run.Now+.65; break;
        case 42:
            // A visible shelf must still be out of reach from the corridor.
            Look({-195,-535,128}); break;
        case 43:
            Snap(TEXT("BurgerColdOpen.png"));
            Shot=46; break;
        case 46:
            if(Cook->GetActorLocation().Y>-250){Cook->AddMovementInput(-FVector::RightVector);return;}
            Look({-195,-535,128}); break;
        case 47:
            if(P->Target!=EStation::Supply || Room->InsideColdRoom(Cook->GetActorLocation())) return;
            P->Use();
            if(Run.Book.Raw) return;
            Shot=44; break;
        case 44:
            if(Cook->GetActorLocation().Y>-401){Cook->AddMovementInput(-FVector::RightVector);return;}
            Look({-195,-535,112}); break;
        case 45:
            if(P->Target!=EStation::Supply || !Room->Visited) return;
            Snap(TEXT("BurgerShelf.png"));
            Shot=Run.Grid.Side==1?3:23; ActionAt=Run.Now+.2; break;
        case 3: case 23:
            P->Use();
            if(Run.Book.Raw==Run.Grid.Side*Run.Grid.Side){ ++Shot; ActionAt=Run.Now+.25; }
            else ActionAt=Run.Now+.15;
            break;
        case 4: case 24:
            if(Cook->GetActorLocation().Y<-10){Cook->AddMovementInput(FVector::RightVector);return;}
            ++Shot; ActionAt=Run.Now+.35; break;
        case 5: case 25:
            if(Room->DoorTravel!=0) return;
            if(Shot==5 && Run.Book.Sold==0){Look({-106,0,69});Shot=50;break;}
            Look({0,0,91}); break;
        case 50:
            if(P->Target!=EStation::HeatDial) return;
            P->Press(FInputActionValue(true),20);
            if(Run.Grid.Power!=3) return;
            ++Shot; ActionAt=Run.Now+.3; break;
        case 51:
            Snap(TEXT("BurgerKnob.png")); ++Shot; ActionAt=Run.Now+.18; break;
        case 52:
            P->Press(FInputActionValue(true),21);
            if(Run.Grid.Power!=2) return;
            Look({0,0,91});Shot=6;break;
        case 6:
            P->Use(); Shot=30; ActionAt=Run.Now+.12; break;
        case 30:
            P->Press(FInputActionValue(true),19);
            Shot=31; ActionAt=Run.Now+.48; break;
        case 31:
            Snap(TEXT("BurgerPress.png"));
            P->Release(19);
            Shot=32; break;
        case 32:
        {
            const auto& C=Run.Grid.Cells[0];
            if(C.Cook<20*(C.Flips+1)-1.) return;
            Snap(TEXT("BurgerReady.png"));
            Shot=33; ActionAt=Run.Now+.06; break;
        }
        case 33:
            P->Press(FInputActionValue(true),7);
            Shot=34; ActionAt=Run.Now+Run.Tune.Flight+.1; break;
        case 34:
            if(Run.Grid.Cells[0].Flips==1) Shot=30;
            else if(Run.Grid.Cells[0].Flips==2) Shot=32;
            else Shot=9;
            break;
        case 9:
            if(!Run.Grid.Count(Burger::EHeat::Done)) return;
            Shot=35; ActionAt=Run.Now+.15; break;
        case 35:
            if(Run.Book.Sold==2){ Shot=36; ActionAt=Run.Now+2.4; break; }
            Snap(TEXT("BurgerCrust.png"));
            Shot=10; ActionAt=Run.Now+.08; break;
        case 36:
            Snap(TEXT("BurgerOverdone.png"));
            Shot=10; ActionAt=Run.Now+.15; break;
        case 10:
        {
            const auto& C=Run.Grid.Cells[0];
            if(C.Flips!=3 || C.Tried!=7 || C.Pressed[0]<.35 || C.Pressed[1]<.35) return;
            const int Score=C.Score(Run.Tune,true);
            if(Run.Book.Sold<2 && Score<4) return;
            UE_LOG(LogTemp,Display,TEXT("BURGER_COOK flips=%d crits=%d grade=%d"),C.Flips,C.Criticals,Score);
            P->Use();
            if(!Run.Book.Meat || Run.Book.NextGrade()!=Score) return;
            ++Shot; break;
        }
        case 11:
            if(Cook->GetActorLocation().Y<145){Cook->AddMovementInput(FVector::RightVector);return;}
            ++Shot; ActionAt=Run.Now+.5; break;
        case 12:
            if(Run.Book.Carried==1){Shot=17;return;}
            if(Run.Book.Layers==Burger::LayerCount) Look({0,244,96});
            else Look({-46,244.+25*(Run.Book.Layers-2),95});
            break;
        case 13:
            if(Run.Book.Layers==Burger::LayerCount)
            {
                Snap(TEXT("BurgerAssembly.png")); Shot=15; ActionAt=Run.Now+.15; break;
            }
            P->Use(); ++Shot; ActionAt=Run.Now+.24; break;
        case 15:
            P->Use(); Shot=14; ActionAt=Run.Now+.24; break;
        case 14:
            if(!Run.Book.Stock && Run.Book.Layers==4) Snap(TEXT("BurgerLayers.png"));
            Shot=12; ActionAt=Run.Now+.04; break;
        case 17:
            if(Cook->GetActorLocation().Y>98){Cook->AddMovementInput(-FVector::RightVector);return;}
            Look({-220,290,148}); break;
        case 18:
            if(Run.Book.Carried!=1 || P->Target!=EStation::Sell) return;
            Snap(TEXT("BurgerServe.png"));
            Shot=53;ActionAt=Run.Now+.3;break;
        case 53:
        {
            const int Expected=Run.Book.Coins+Run.Book.CarryValue(Run.Tune.Price);
            P->Use();
            if(Run.Book.Carried || Run.Book.Coins!=Expected) return;
            Shot=19; ActionAt=Run.Now+.5; break;
        }
        case 19:
            if(Run.Book.Sold<3){Shot=2;return;}
            UE_LOG(LogTemp,Display,TEXT("BURGER_PRICES delivered=3 total=%d"),Run.Book.Coins);
            P->Press(FInputActionValue(true),9); ++Shot; ActionAt=Run.Now+.5; break;
        case 20:
            Snap(TEXT("BurgerShop.png")); ++Shot; ActionAt=Run.Now+.5; break;
        case 21:
            if(P->Panel!=EPanel::Shop || !Run.Buy(0)) return;
            P->Menu(EPanel::Play); ++Shot; break;
        case 26: P->Use(); ++Shot; ActionAt=Run.Now+2.2; break;
        case 27:
            if(Run.Grid.Select(P->Aim).Num()!=4) return;
            P->Swing(); ++Shot; ActionAt=Run.Now+.18; break;
        case 28:
            if(Run.Grid.Count(Burger::EHeat::Flying)!=4) return;
            Snap(TEXT("BurgerBatch.png")); ++Shot; ActionAt=Run.Now+.7; break;
        case 29:
            UE_LOG(LogTemp,Display,TEXT("BURGER_OK kitchen pawn=%s components=%d actions=%d widget=%s sold=%d spent=%d width=%d"),
                *P->GetPawn()->GetName(),Room->Stations.Num(),P->Mapping->GetMappings().Num(),*P->View->GetName(),Run.Book.Sold,Run.Book.Spent,Run.Grid.Width);
            FPlatformMisc::RequestExit(false);
            ++Shot; break;
    }
}
