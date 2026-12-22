#include "BurgerRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "BurgerWorld.h"
#include "BurgerHUD.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/Engine.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
using namespace Burger;
#define BURGER_TEST(Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBurger##Name,"ProjectBurger." #Name,EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter) bool FBurger##Name::RunTest(const FString& Parameters)

BURGER_TEST(Cooking)
{
    FRun R;
    auto& G=R.Grid;
    G.Side=2;
    auto& T=R.Tune;
    TestEqual(TEXT("fill"),G.Load(),4);
    G.Advance(1.999,T);
    TestEqual(TEXT("raw"),G.Swing({.5,.5},0,T,false),0);
    G.Advance(.001,T);
    TestEqual(TEXT("ready"),G.Count(EHeat::Ready),4);
    for(int I=0;I<4;++I)
    {
        FVector2D Point(I%2+.5,I/2+.5);
        TestEqual(TEXT("single"),G.Swing(Point,I,T),1);
        TestEqual(TEXT("locked"),G.Swing(Point,I+.4,T),0);
    }
    G.Advance(T.Flight+1.999,T);
    TestEqual(TEXT("not done"),R.UseGrill({.5,.5}),0);
    G.Advance(.001,T);
    TestEqual(TEXT("collect"),R.UseGrill({.5,.5}),1);
    TestEqual(TEXT("empty"),R.UseGrill({.5,.5}),0);
    return true;
}
BURGER_TEST(Quality)
{
    FRun R;
    R.Tune.CriticalChance=1;
    const FVector2D P(.5,.5);
    TestEqual(TEXT("take one"),R.TakeRaw(),1);
    TestEqual(TEXT("capacity"),R.TakeRaw(),0);
    R.UseGrill(P);
    const auto& C=R.Grid.Cells[0];
    for(int I=0;I<4;++I)
    {
        TestTrue(TEXT("hold right"),R.StartPress(P));
        R.Step(.22);
        R.EndPress();
        R.Step(.78);
        TestEqual(TEXT("next node"),C.Node(R.Tune),I);
        const auto Q=C.Quality();
        TestEqual(TEXT("flip"),R.Flip(P),1);
        TestEqual(TEXT("one crit per node"),C.Criticals,I+1);
        TestFalse(TEXT("air cannot press"),R.StartPress(P));
        TestEqual(TEXT("no double flip"),R.Flip(P),0);
        R.Step(R.Tune.Flight);
        TestTrue(TEXT("flight freezes heat"),FMath::IsNearlyEqual(C.Cook,Q.Doneness,1e-5));
    }
    TestTrue(TEXT("contact adds on both faces"),FMath::IsNearlyEqual(C.Contact[0],2.) && FMath::IsNearlyEqual(C.Contact[1],2.));
    TestTrue(TEXT("press time accumulates"),FMath::IsNearlyEqual(C.Pressed[0],.44) && FMath::IsNearlyEqual(C.Pressed[1],.44));
    TestEqual(TEXT("all nodes spent"),C.Node(R.Tune),INDEX_NONE);
    TestEqual(TEXT("base plus four crits"),C.Score(R.Tune,true),8);
    TestEqual(TEXT("lift"),R.UseGrill(P),1);
    TestEqual(TEXT("quality preserved"),R.Book.NextGrade(),8);
    for(int I=0;I<LayerCount;++I) R.AddLayer(I);
    R.Pack();
    TestEqual(TEXT("not paid before delivery"),R.Book.Coins,0);
    TestEqual(TEXT("carry crits"),R.Book.CarryValue(5),20);
    TestEqual(TEXT("deliver"),R.Sell(),1);
    TestEqual(TEXT("money"),R.Book.Coins,20);
    TestEqual(TEXT("no double payment"),R.Sell(),0);
    return true;
}

BURGER_TEST(PattyMeters)
{
    FRun R;
    R.Tune.CriticalChance=0;
    const FVector2D P(.5,.5);
    R.Grid.Load();
    const auto& C=R.Grid.Cells[0];
    R.Step(1);
    R.Flip(P);
    R.Step(R.Tune.Flight);
    R.Tune.CriticalChance=1;
    R.Flip(P);
    TestEqual(TEXT("misses cannot reroll"),C.Criticals,0);
    R.Step(R.Tune.Flight);
    R.StartPress(P);
    R.Step(.5);
    R.Flip(P);
    TestFalse(TEXT("flip releases press"),C.Pressing);
    R.Step(R.Tune.Flight+.6);
    TestEqual(TEXT("not ready"),R.UseGrill(P),0);
    R.Step(2);
    TestTrue(TEXT("cooked"),C.Quality().JustRight());
    R.Step(3);
    TestTrue(TEXT("overcook dries and burns"),!C.Quality().Moist() && C.Quality().SecondBurnt);
    R.UseGrill(P);
    const auto Juice=R.Book.Portions[0].Quality.Juice;
    R.Step(30);
    TestEqual(TEXT("off heat frozen"),R.Book.Portions[0].Quality.Juice,Juice);
    return true;
}

BURGER_TEST(Power)
{
    FRun R;
    R.Grid.Load();
    auto& G=R.Grid;
    const auto& C=G.Cells[0];
    TestEqual(TEXT("clamp low"),G.AdjustPower(-9),0);
    R.Step(1);
    TestTrue(TEXT("simmer cooks without crust"),C.Cook>0 && C.Brown[0]==0);
    const double Before=C.Cook;
    TestEqual(TEXT("clamp high"),G.AdjustPower(9),4);
    TestEqual(TEXT("no retroactive heating"),C.Cook,Before);
    R.Step(1);
    TestTrue(TEXT("crust accelerates faster"),(C.Cook-Before)/20<C.Brown[0]/40);
    const auto& T=R.Tune;
    for(int I=1;I<5;++I)
        TestTrue(TEXT("increasing rates"),T.CookRate(I)>T.CookRate(I-1) && T.CrustRate(I)>T.CrustRate(I-1));
    TestTrue(TEXT("low suppresses crust more"),T.CrustRate(1)/T.CrustRate(2)<T.CookRate(1)/T.CookRate(2));
    FGrill A,B;
    A.Load(); B.Load();
    A.Cells[0].Pressing=B.Cells[0].Pressing=true;
    A.Advance(3,T);
    for(int I=0;I<300;++I) B.Advance(.01,T);
    TestTrue(TEXT("time independent of frame rate"),FMath::IsNearlyEqual(A.Cells[0].Brown[0],B.Cells[0].Brown[0],1e-6));
    return true;
}

BURGER_TEST(PrepUpgrade)
{
    FRun R;
    const FVector2D P(.5,.5);
    R.Book.Made=R.Book.Stock=R.Book.Collected=4;
    TestEqual(TEXT("cannot sell storage remotely"),R.Sell(),0);
    R.PickUp();
    R.Sell();
    R.TakeRaw();
    R.UseGrill(P);
    R.StartPress(P);
    R.Step(1);
    TestTrue(TEXT("expand while pressing"),R.Buy(0));
    TestFalse(TEXT("press released"),R.Grid.Cells[0].Pressing);
    TestTrue(TEXT("retains progress"),R.Grid.Cells[0].Cook>19);
    R.Step(1);
    TestEqual(TEXT("kept patty"),R.Flip(P),1);
    R.Step(2.5);
    TestEqual(TEXT("lift"),R.UseGrill(P),1);
    R.TakeRaw();
    TestEqual(TEXT("batch loads four"),R.UseGrill(P),4);
    R.StartPress(P);
    R.Step(.5);
    R.EndPress();
    R.Step(1.5);
    TestEqual(TEXT("batch flips four"),R.Flip(P),4);
    R.Step(R.Tune.Flight);
    R.StartPress(P);
    R.Step(.5);
    R.EndPress();
    R.Step(1.5);
    TestEqual(TEXT("batch lifts four"),R.UseGrill(P),4);
    TestTrue(TEXT("batch scores independently"),R.Book.Portions.Last().Points>=3);
    R.Assembler=true;
    R.Submit();
    R.Step(R.Tune.Assembly*5);
    const int Value=R.Book.Value(5);
    TestTrue(TEXT("stock preserves quality"),Value>25 && !R.Sell());
    TestEqual(TEXT("pick up order"),R.PickUp(),5);
    R.Sell();
    TestEqual(TEXT("stock price"),R.Book.Coins,Value);
    return true;
}
BURGER_TEST(FirstSale)
{
    FRun R;
    R.Grid.Side=2;
    const FVector2D A(.5,.5);
    TestFalse(TEXT("requires cooked meat"),R.AddLayer(0));
    TestEqual(TEXT("no free loading"),R.UseGrill(A),0);
    for(int I=0;I<4;++I) TestEqual(TEXT("take one"),R.TakeRaw(),1);
    TestEqual(TEXT("tray capacity"),R.TakeRaw(),0);
    TestEqual(TEXT("outside"),R.UseGrill({-1,.5}),0);
    for(int I=0;I<4;++I)
    {
        const FVector2D P(.5+I%2,.5+I/2);
        TestEqual(TEXT("load one"),R.UseGrill(P),1);
        TestEqual(TEXT("occupied"),R.UseGrill(P),0);
    }
    R.Step(10);
    TestEqual(TEXT("never auto flip"),R.Grid.Count(EHeat::Ready),4);
    for(int I=0;I<4;++I)
    {
        TestEqual(TEXT("flip one"),R.Flip({.5+I%2,.5+I/2}),1);
        R.Step(.3);
    }
    R.Step(3);
    for(int I=0;I<4;++I) TestEqual(TEXT("collect one"),R.UseGrill({.5+I%2,.5+I/2}),1);
    TestEqual(TEXT("no auto submission"),R.Submit(),0);
    for(int N=0;N<4;++N)
    {
        TestFalse(TEXT("wrong order"),R.AddLayer(1));
        for(int I=0;I<LayerCount;++I)
        {
            TestFalse(TEXT("not finished"),R.Pack());
            TestTrue(TEXT("place"),R.AddLayer(I));
            TestFalse(TEXT("no duplicate"),R.AddLayer(I));
            R.Step(5);
            TestEqual(TEXT("wait preserves layers"),R.Book.Layers,I+1);
            TestEqual(TEXT("only layer two costs meat"),R.Book.Meat,4-N-int(I>=1));
            TestEqual(TEXT("not stocked yet"),R.Book.Carried,N);
        }
        TestTrue(TEXT("pack"),R.Pack());
        TestFalse(TEXT("cannot pack twice"),R.Pack());
    }
    TestEqual(TEXT("sold"),R.Sell(),4);
    TestEqual(TEXT("again"),R.Sell(),0);
    TestEqual(TEXT("balance"),R.Book.Coins,20);
    TestTrue(TEXT("invariants"),R.Book.Balanced(5));
    return true;
}
BURGER_TEST(Selection)
{
    FGrill G;
    G.Side=2;
    FTuning T;
    G.Load(); G.Advance(2,T); G.Width=2;
    TestEqual(TEXT("outside"),G.Select({2,.5}).Num(),0);
    TestEqual(TEXT("corner"),G.Swing({0,0},0,T),4);
    G.Advance(.12,T);
    G.Side=4;
    TestEqual(TEXT("fill new"),G.Load(),12);
    TestEqual(TEXT("preserved"),G.Count(EHeat::Flying),4);
    G.Advance(.2,T);
    G.Side=8;
    TestEqual(TEXT("remaining"),G.Load(),48);
    G.Advance(1.8,T);
    TestEqual(TEXT("cooking retained"),G.Count(EHeat::Ready),12);
    G.Advance(.2,T);
    G.Width=4;
    TestEqual(TEXT("far"),G.Swing({7.99,7.99},3,T),16);
    TestEqual(TEXT("cooldown"),G.Swing({.5,7},3.29,T),0);
    TestEqual(TEXT("again"),G.Swing({.5,7},3.30,T),16);
    TestEqual(TEXT("same region"),G.Select({0,7}).Num(),0);
    return true;
}
BURGER_TEST(Store)
{
    FRun R;
    auto D=Catalog();
    TestTrue(TEXT("catalog"),Valid(D));
    D[0].Need=D[3].Id;
    TestFalse(TEXT("cycle"),Valid(D));
    D=Catalog(); D[0].Cost=-1;
    TestFalse(TEXT("negative"),Valid(D));
    D=Catalog(); D[0].Id=D[1].Id;
    TestFalse(TEXT("duplicate"),Valid(D));
    TestFalse(TEXT("poor"),R.Buy(0));
    R.Book.Collected=R.Book.Made=R.Book.Stock=274;
    R.PickUp();
    R.Sell();
    TestFalse(TEXT("locked"),R.Buy(6));
    R.Grid.Width=2;
    TestFalse(TEXT("reject invalid effect"),R.Buy(0));
    TestEqual(TEXT("rollback"),R.Book.Coins,1370);
    R.Grid.Width=1;
    R.Book.Collected+=2; R.Book.Meat+=2; R.Book.Portions.AddDefaulted(2); R.AddLayer(0); R.AddLayer(1);
    R.TakeRaw();
    for(int I=0;I<8;++I)
    {
        TestTrue(TEXT("buy"),R.Buy(I));
        TestFalse(TEXT("repeat"),R.Buy(I));
    }
    TestEqual(TEXT("spent"),R.Book.Spent,1370);
    TestEqual(TEXT("exact"),R.Book.Coins,0);
    TestEqual(TEXT("partial preserved"),R.Book.Layers,2);
    TestEqual(TEXT("finish manual first"),R.Submit(),0);
    for(int I=2;I<LayerCount;++I) R.AddLayer(I);
    TestTrue(TEXT("still packable"),R.Pack());
    TestEqual(TEXT("submit after upgrade"),R.Submit(),1);
    R.Step(.6);
    TestEqual(TEXT("robot uses held meat"),R.Book.Raw,0);
    TestTrue(TEXT("progress"),FMath::IsNearlyEqual(R.Book.Progress,.5));
    R.Step(.6);
    TestEqual(TEXT("completed faster"),R.Book.Stock+R.Book.Carried,2);
    return true;
}
BURGER_TEST(Automation)
{
    FRun R;
    R.Book.Collected=R.Book.Made=R.Book.Stock=274;
    R.PickUp();
    R.Sell();
    R.Buy(5);
    R.Step(4);
    TestEqual(TEXT("no auto fill"),R.Grid.Serial,0);
    R.Buy(6);
    R.Step(10);
    TestTrue(TEXT("collect only"),R.Book.Meat>0 && !R.Book.Queue);
    R.Buy(7);
    R.Step(12);
    TestTrue(TEXT("sale timeout"),R.Book.Sold>274);
    R.Step(1500);
    TestTrue(TEXT("win"),R.Won && R.Book.Sold>=500);
    double Finish=R.Now;
    R.Step(20);
    TestTrue(TEXT("frozen"),R.Now==Finish && R.Sell()==0);
    return true;
}

BURGER_TEST(Win)
{
    for(int Extra:{1,6})
    {
        FRun R;
        R.Book.Collected=R.Book.Stock=R.Book.Made=499;
        R.PickUp();
        R.Sell();
        TestFalse(TEXT("499"),R.Won);
        R.Book.Collected+=Extra; R.Book.Meat=Extra; R.Book.Portions.AddDefaulted(Extra);
        for(int N=0;N<Extra;++N)
        {
            for(int I=0;I<LayerCount;++I) R.AddLayer(I);
            R.Pack();
        }
        TestFalse(TEXT("made only"),R.Won);
        TestEqual(TEXT("last"),R.Sell(),Extra);
        TestTrue(TEXT("reached"),R.Won && R.Book.Sold==499+Extra);
        TestEqual(TEXT("once"),R.Sell(),0);
    }
    return true;
}
BURGER_TEST(FullRun)
{
    FRun R;
    // No balance fixture. Travel/aim represented by timed decisions.
    double First=0,Upgrade=0,Large=0,Auto=0;
    int Stage=0, Next=0;
    double At=2;
    for(int Iter=0;Iter<12000 && !R.Won;++Iter)
    {
        R.Step(.1);
        if(R.Won || R.Now<At || R.Dispatch) continue;
        At=R.Now+.4;
        if(Stage==0)
        {
            if(R.Robot && R.Book.Stock>=4){ Stage=2; At=R.Now+1.5; continue; }
            if(R.Robot && R.Book.Meat){ Stage=1; At=R.Now+1.5; continue; }
            if(R.Robot) continue;
            if(!R.Grid.Count(EHeat::Empty) || R.Grid.Count(EHeat::Ready) || R.Grid.Count(EHeat::Done) || R.Book.Meat)
            {
                if(R.Grid.Count(EHeat::Empty)==R.Grid.Side*R.Grid.Side && R.Book.Meat)
                { Stage=1; At=R.Now+1.5; continue; }
                for(int I=0;I<64;++I)
                {
                    const FVector2D Point(I%8+.5,I/8+.5);
                    if(R.Grid.Cells[I].Heat==EHeat::Ready){R.Flip(Point);break;}
                    if(R.Grid.Cells[I].Heat==EHeat::Done){R.UseGrill(Point);break;}
                }
                continue;
            }
            if(R.TakeRaw()) continue;
            for(int I=0;I<64;++I) if(R.UseGrill({I%8+.5,I/8+.5})) break;
        }
        else if(Stage==1)
        {
            if(R.Manual())
            {
                if(R.Book.Layers==LayerCount) R.Pack();
                else if(R.Book.Meat || R.Book.Layers) R.AddLayer(R.Book.Layers);
                if(R.Book.Layers || R.Book.Meat) continue;
            }
            else R.Submit();
            Stage=2; At=R.Now+1.5;
        }
        else
        {
            R.PickUp();
            if(R.Sell() && !First) First=R.Now;
            while(Next<8 && R.Reason(Next).IsEmpty())
            {
                R.Buy(Next++);
                if(Next==1) Upgrade=R.Now;
                if(Next==5) Large=R.Now;
                if(Next==8) Auto=R.Now;
            }
            Stage=0; At=R.Now+2;
        }
    }
    AddInfo(FString::Printf(TEXT("BURGER_PACE first=%.2f upgrade=%.2f large=%.2f auto=%.2f finish=%.2f sold=%d"),First,Upgrade,Large,Auto,R.Now,R.Book.Sold));
    TestTrue(TEXT("all stages"),Auto>0 && R.Won && R.Book.Spent==1370 && R.Book.Balanced(5));
    return true;
}
BURGER_TEST(Settings)
{
    UWorld* W=GEngine->GetCurrentPlayWorld();
    auto* P=W?Cast<ABurgerPilot>(W->GetFirstPlayerController()):nullptr;
    if(!TestTrue(TEXT("HUD ready"),P && P->View && P->View->SensitivitySlider!=nullptr)) return false;

    const FString File=FPaths::ProjectSavedDir()/TEXT("Automation/BurgerControls.ini");
    P->LoadSensitivity(File);
    P->SetSensitivityPercent(ABurgerPilot::DefaultSensitivity);
    P->SaveSensitivity();
    P->Menu(EPanel::Pause);
    TestTrue(TEXT("settings entry"),P->View->SettingsButton->GetVisibility()!=ESlateVisibility::Collapsed);
    P->View->SettingsButton->OnClicked.Broadcast();
    TestTrue(TEXT("settings visible"),P->View->SettingsBox->GetVisibility()!=ESlateVisibility::Collapsed);
    const FGeometry Geometry=FGeometry::MakeRoot(FVector2f(400,32),FSlateLayoutTransform());
    const FVector2f Mid(200,16);
    const TSet<FKey> Buttons={EKeys::LeftMouseButton};
    const FPointerEvent Click(0,Mid,Mid,Buttons,EKeys::LeftMouseButton,0,FModifierKeysState());
    TestTrue(TEXT("slider click"),P->View->SensitivitySlider->TakeWidget()->OnMouseButtonDown(Geometry,Click).IsEventHandled());
    const int Expected=(P->MinSensitivity+P->MaxSensitivity)/2;
    TestEqual(TEXT("midpoint"),P->GetSensitivityPercent(),Expected);
    P->Menu(EPanel::Pause);
    P->LoadSensitivity(File);
    TestEqual(TEXT("reloaded from disk"),P->GetSensitivityPercent(),Expected);
    P->LoadSensitivity();
    P->Menu(EPanel::Play);
    return true;
}
BURGER_TEST(World)
{
    auto* W=GEngine->GetCurrentPlayWorld();
    if(!TestNotNull(TEXT("game"),W)) return false;
    auto* M=W->GetAuthGameMode<ABurgerMode>();
    auto* P=Cast<ABurgerPilot>(W->GetFirstPlayerController());
    if(!TestNotNull(TEXT("mode"),M) || !TestNotNull(TEXT("controller"),P)) return false;
    TestTrue(TEXT("cook"),P->GetPawn() && P->GetPawn()->IsA<ABurgerCook>());
    auto* S=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(P->GetLocalPlayer());
    if(!TestTrue(TEXT("mapped"),S && P->Mapping && S->HasMappingContext(P->Mapping))) return false;
    if(!TestTrue(TEXT("widget blueprint loaded"),P->View && P->View->GetClass()->GetName()==TEXT("WBP_HUD_C"))) return false;
    const auto& Keys=P->Mapping->GetMappings();
    TestEqual(TEXT("keys"),Keys.Num(),23);
    TestTrue(TEXT("right mouse and wheel"),Keys.ContainsByPredicate([](const auto& K){return K.Key==EKeys::RightMouseButton;}) &&
        Keys.ContainsByPredicate([](const auto& K){return K.Key==EKeys::MouseScrollUp;}) &&
        Keys.ContainsByPredicate([](const auto& K){return K.Key==EKeys::MouseScrollDown;}));
    const auto* PauseKey=Keys.FindByPredicate([](const auto& Item){return Item.Key==EKeys::P;});
    const auto* EscapeKey=Keys.FindByPredicate([](const auto& Item){return Item.Key==EKeys::Escape;});
    TestTrue(TEXT("PIE pause shortcut"),PauseKey && EscapeKey && PauseKey->Action==EscapeKey->Action);
    P->Menu(EPanel::Pause);
    TestTrue(TEXT("pause"),UGameplayStatics::IsGamePaused(P));
    P->Menu(EPanel::Play);
    TestFalse(TEXT("resume"),UGameplayStatics::IsGamePaused(P));
    if(M->Perf)
    {
        const int Counts[]={5000,25000,50000,250000,64,256,1024};
        for(int I=0;I<7;++I)
        {
            M->SetTier(I+1);
            TestEqual(TEXT("amount"),M->Instances(),Counts[I]);
            TestEqual(TEXT("isolated"),M->Run.Book.Made,0);
        }
        M->SetTier(1);
        TestEqual(TEXT("reset"),M->Instances(),5000);
    }
    else
    {
        TestTrue(TEXT("map"),W->GetMapName().EndsWith(TEXT("L_Kitchen")));
        const int OriginalPercent=P->GetSensitivityPercent();
        P->Press(FInputActionValue(true),10);
        P->Menu(EPanel::Settings);
        TestTrue(TEXT("settings stay paused"),UGameplayStatics::IsGamePaused(P));
        P->Press(FInputActionValue(true),10);
        TestTrue(TEXT("escape returns to pause"),P->Panel==EPanel::Pause && UGameplayStatics::IsGamePaused(P));
        P->Press(FInputActionValue(true),10);
        TestTrue(TEXT("second escape resumes"),P->Panel==EPanel::Play && !UGameplayStatics::IsGamePaused(P));
        P->SetSensitivityPercent(0);
        TestEqual(TEXT("minimum"),P->GetSensitivityPercent(),ABurgerPilot::MinSensitivity);
        P->SetSensitivityPercent(999);
        TestEqual(TEXT("maximum"),P->GetSensitivityPercent(),ABurgerPilot::MaxSensitivity);
        P->SetSensitivityPercent(ABurgerPilot::DefaultSensitivity);
        const FRotator SavedInput=P->RotationInput;
        P->RotationInput=FRotator::ZeroRotator;
        P->AddPitchInput(M->Run.Tune.Sensitivity);
        P->AddYawInput(M->Run.Tune.Sensitivity);
        const FRotator Reference=P->RotationInput;
        P->RotationInput=FRotator::ZeroRotator;
        P->Press(FInputActionValue(1.f),5);
        P->Press(FInputActionValue(1.f),4);
        TestTrue(TEXT("Mouse Y reversed"),Reference.Pitch!=0 && P->RotationInput.Pitch==-Reference.Pitch);
        TestTrue(TEXT("Mouse X unchanged"),Reference.Yaw!=0 && P->RotationInput.Yaw==Reference.Yaw);
        P->SetSensitivityPercent(50);
        P->RotationInput=FRotator::ZeroRotator;
        P->Press(FInputActionValue(1.f),5);
        P->Press(FInputActionValue(1.f),4);
        TestTrue(TEXT("half speed both axes"),P->RotationInput.Pitch==-Reference.Pitch*.5 && P->RotationInput.Yaw==Reference.Yaw*.5);
        P->SetSensitivityPercent(OriginalPercent);
        P->RotationInput=SavedInput;
        if(!TestTrue(TEXT("six stations"),M->Room && M->Room->Fixtures.Num()==6 && M->Room->Grill && M->Room->Tiles)) return false;
        auto* Move=CastChecked<ABurgerCook>(P->GetPawn())->GetCharacterMovement();
        P->Press(FInputActionValue(true),6);
        TestEqual(TEXT("dash"),Move->MaxWalkSpeed,M->Run.Tune.Dash);
        P->Release(6);
        TestEqual(TEXT("walk"),Move->MaxWalkSpeed,M->Run.Tune.Walk);
        P->Press(FInputActionValue(true),6);
        TestEqual(TEXT("cooldown still sprints"),Move->MaxWalkSpeed,M->Run.Tune.Sprint);
        P->Release(6);
        TestEqual(TEXT("initial"),M->Room->Tiles->GetInstanceCount(),1);
        auto* Room=M->Room.Get();
        if(!TestTrue(TEXT("cold room and both sliding doors"),Room->ColdRoom && Room->Doors[0] && Room->Doors[1])) return false;
        const auto Entry=Room->ColdRoom->GetActorTransform();
        const auto Hall=Entry.TransformPosition({0,180,90});
        const auto Threshold=Entry.TransformPosition({0,0,90});
        const auto Inside=Entry.TransformPosition({0,-90,90});
        TestFalse(TEXT("no pickup through door"),Room->InsideColdRoom(Hall));
        TestFalse(TEXT("no pickup at threshold"),Room->InsideColdRoom(Threshold));
        TestTrue(TEXT("walk inside to collect"),Room->InsideColdRoom(Inside));
        Room->OpenColdRoom(0);
        Room->UpdateColdRoom(Hall,.5,.5);
        TestTrue(TEXT("open both leaves"),Room->Doors[0]->GetRelativeLocation().X<-80 && Room->Doors[1]->GetRelativeLocation().X>80);
        Room->UpdateColdRoom(Inside,10,1);
        Room->UpdateColdRoom(Threshold,11,1);
        TestTrue(TEXT("door stays clear during exit"),Room->Visited && Room->DoorTravel==1);
        Room->UpdateColdRoom(Hall,12,1);
        TestTrue(TEXT("automatic close"),Room->DoorTravel==0 && !Room->DoorOpen);
        Room->OpenColdRoom(15);
        Room->UpdateColdRoom(Hall,15.5,.5);
        Room->UpdateColdRoom(Hall,21,1);
        TestTrue(TEXT("unused door resets"),Room->DoorTravel==0 && !Room->Visited);
        TestEqual(TEXT("five tray targets"),Room->TrayIndices.Num(),LayerCount);
        if(!TestEqual(TEXT("five modelled ingredients"),Room->AssemblyIngredients.Num(),LayerCount)) return false;
        for(int I=0;I<LayerCount;++I)
            TestTrue(TEXT("matching tray and stack models"),Room->AssemblyIngredients[I] &&
                Room->Trays[I]->GetStaticMesh()==Room->AssemblyIngredients[I] &&
                Room->Stack[I]->GetStaticMesh()==Room->AssemblyIngredients[I]);
        auto* Grill=M->Room->Grill;
        const FTransform Original=Grill->GetActorTransform();
        Grill->SetActorLocationAndRotation(Original.GetLocation()+FVector(12,30,5),FRotator(0,90,0));
        FTransform Tile;
        const bool Follows=M->Room->Tiles->GetInstanceTransform(0,Tile,true) &&
            Tile.GetLocation().Equals(Grill->GetActorTransform().TransformPosition(FVector(0,0,.4)),.01);
        Grill->SetActorTransform(Original);
        TestTrue(TEXT("tile follows moved and rotated station"),Follows);
        M->Room->Stock(5,{0,0,0},7,7);
        TestEqual(TEXT("layers"),M->Instances(),25);
        M->Room->Stock(0,{0,0,0},7,7);
        TestEqual(TEXT("cleared"),M->Instances(),0);
    }
    return true;
}
#endif
