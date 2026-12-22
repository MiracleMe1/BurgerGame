#include "BurgerRules.h"
namespace Burger
{
int FGrill::Count(EHeat H) const
{
    int N=0;
    for(int I=0;I<64;++I) N+=Active(I) && Cells[I].Heat==H;
    return N;
}

int FGrill::Load()
{
    int N=0;
    for(int I=0;I<64;++I)
        if(Active(I) && Cells[I].Heat==EHeat::Empty)
        {
            Cells[I]={EHeat::First,++Serial,0};
            ++N;
        }
    return N;
}

const TCHAR* Ingredient(int Index)
{
    static const TCHAR* const Names[]={TEXT("底包"),TEXT("肉饼"),TEXT("芝士"),TEXT("生菜"),TEXT("顶包")};
    static_assert(UE_ARRAY_COUNT(Names)==LayerCount);
    return Index>=0 && Index<LayerCount ? Names[Index] : TEXT("");
}

const TCHAR* Grade(int Hits)
{
    static const TCHAR* const Names[]={TEXT("普通"),TEXT("良好"),TEXT("优质"),TEXT("特优"),TEXT("完美")};
    return Hits>4?TEXT("极品"):Names[FMath::Clamp(Hits,0,4)];
}

const TCHAR* FGrill::PowerName() const
{
    static const TCHAR* const Names[]={TEXT("微火"),TEXT("小火"),TEXT("中火"),TEXT("大火"),TEXT("猛火")};
    return Names[Power];
}

int FSlot::Node(const FTuning& T) const
{
    for(int I=0;I<4;++I)
        if(!(Tried & (1<<I)) && FMath::Abs(Cook-(I+1)*20)<=T.NodeRadius+1e-7) return I;
    return INDEX_NONE;
}

FPattyQuality FSlot::Quality() const
{
    auto Crust=[](double Value){return FMath::Clamp(FMath::Min(Value,210.-Value),0.,100.);};
    FPattyQuality Q;
    Q.Doneness=FMath::Min(100.,Cook);
    Q.FirstCrust=Crust(Brown[0]);
    Q.SecondCrust=Crust(Brown[1]);
    Q.FirstBurnt=Brown[0]>140;
    Q.SecondBurnt=Brown[1]>140;
    Q.Juice=FMath::Max(0.,100-JuiceLoss);
    return Q;
}

int FSlot::Score(const FTuning& T,bool HandLift) const
{
    const auto Q=Quality();
    if(Heat!=EHeat::Done || Q.Juice<=0) return 0;
    const bool PressedBoth=FMath::Min(Pressed[0],Pressed[1])+1e-7>=T.PressGoal;
    return Criticals+PressedBoth+(HandFlipped && Q.Golden())+(HandLift && Q.JustRight())+(HandLift && Q.Moist());
}

int FGrill::Advance(double Dt,const FTuning& T)
{
    int Landed=0;
    for(auto& C:Cells)
    {
        if(C.Heat==EHeat::Empty) continue;
        double Seconds=Dt;
        if(C.Heat==EHeat::Flying)
        {
            C.Age+=Dt;
            if(C.Age+1e-9<T.Flight) continue;
            Seconds=FMath::Max(0.,C.Age-T.Flight);
            C.Enter(EHeat::Second);
            ++Landed;
        }
        C.Age+=Seconds;
        const int Face=C.Face();
        const double Press=C.Pressing?Seconds:0.;
        C.Contact[Face]+=Seconds;
        C.Pressed[Face]+=Press;
        // Integrate with the current setting only. Changing a knob never
        // retroactively changes heat already absorbed on either face.
        const double Before=C.Cook;
        C.Cook+=T.CookRate(Power)*Seconds;
        C.Brown[Face]+=T.CrustRate(Power)*(Seconds+.35*Press);
        const double Excess=FMath::Max(0.,C.Cook-90.)-FMath::Max(0.,Before-90.);
        C.JuiceLoss+=.16*(C.Cook-Before)+7*Press+.9*Excess;
        if(C.Cook>=FPattyQuality::Cooked-1e-7 && FMath::Min(C.Contact[0],C.Contact[1])>=.25-1e-7)
            C.Heat=EHeat::Done;
        else if(!C.Flips) C.Heat=C.Cook>=40-1e-7?EHeat::Ready:EHeat::First;
        else C.Heat=EHeat::Second;
    }
    return Landed;
}

int FGrill::Target(FVector2D Point) const
{
    if(Point.X<0 || Point.Y<0 || Point.X>=Side || Point.Y>=Side) return INDEX_NONE;
    return int(Point.X)+8*int(Point.Y);
}

TArray<int> FGrill::Select(FVector2D Point,EHeat State,bool AllOnPlate) const
{
    TArray<int> Result;
    if(Target(Point)==INDEX_NONE) return Result;
    const int Span=FMath::Min(Side,Width);
    auto Start=[&](double Axis){ return FMath::Clamp(FMath::FloorToInt(Axis-.5*Span+.5),0,Side-Span); };
    const int X=Start(Point.X), Y=Start(Point.Y);
    for(int A=0;A<Span;++A)
        for(int B=0;B<Span;++B)
        {
            const int I=X+A+8*(Y+B);
            if(AllOnPlate?Cells[I].OnPlate():Cells[I].Heat==State) Result.Add(I);
        }
    auto D=[&](int I){ return (Point-FVector2D(I%8+.5,I/8+.5)).SizeSquared(); };
    Result.Sort([&](int A,int B){ return D(A)==D(B)? A<B:D(A)<D(B); });
    return Result;
}

int FGrill::Swing(FVector2D Point,double Now,const FTuning& T,bool Manual)
{
    LastCriticals=LastRolls=0;
    if(Now+1e-9<NextSwing) return 0;
    const auto Selected=Select(Point,EHeat::Ready,Manual);
    for(int I:Selected)
    {
        auto& C=Cells[I];
        const int Node=C.Node(T);
        if(Manual && Node!=INDEX_NONE)
        {
            C.Tried|=1<<Node;
            ++LastRolls;
            if(Dice.FRand()<T.CriticalChance){ ++C.Criticals; ++LastCriticals; }
        }
        C.HandFlipped|=Manual;
        ++C.Flips;
        C.Pressing=false;
        C.Enter(EHeat::Flying);
    }
    if(Selected.Num()) NextSwing=Now+T.Cooldown;
    return Selected.Num();
}

int FRun::TakeRaw()
{
    if(Won || Robot) return 0;
    const int N=FMath::Clamp(Grid.Count(EHeat::Empty)-Book.Raw,0,Grid.Width*Grid.Width);
    Book.Raw+=N;
    if(N) Feedback.Broadcast(FString::Printf(TEXT("生肉 +%d   手持 %d"),N,Book.Raw),0);
    return N;
}
bool FRun::StartPress(FVector2D Point)
{
    const int I=Grid.Target(Point);
    if(Won || I==INDEX_NONE || !Grid.Cells[I].OnPlate()) return false;
    EndPress();
    PressTarget=I;
    for(int J:Grid.Select(Point,EHeat::Ready,true)) Grid.Cells[J].Pressing=true;
    return true;
}
void FRun::EndPress()
{
    for(auto& C:Grid.Cells) C.Pressing=false;
    PressTarget=INDEX_NONE;
}
int FRun::Collect(int Index,bool ByHand)
{
    const auto& C=Grid.Cells[Index];
    const auto Q=C.Quality();
    const int Hits=C.Score(Tune,ByHand);
    Book.Portions.Add({Q,Hits});
    Grid.Cells[Index]={};
    ++Book.Collected;
    ++Book.Meat;
    return Hits;
}
int FRun::UseGrill(FVector2D Point)
{
    const int I=Grid.Target(Point);
    if(Won || I==INDEX_NONE) return 0;
    const EHeat H=Grid.Cells[I].Heat;
    int N=0;
    if(H==EHeat::Empty && Book.Raw)
    {
        for(int J:Grid.Select(Point,H))
        {
            Grid.Cells[J]={EHeat::First,++Grid.Serial,0};
            ++N;
            if(!--Book.Raw) break;
        }
        Feedback.Broadcast(FString::Printf(TEXT("下锅 × %d"),N),0);
    }
    else if(H==EHeat::Done)
    {
        EndPress();
        int Hits=0,Bonus=0;
        for(int J:Grid.Select(Point,H))
        {
            Hits=Collect(J,true);
            Bonus+=Tune.Bonus(Hits);
            ++N;
        }
        Feedback.Broadcast(N==1?FString::Printf(TEXT("%s肉饼  ·  %d 分    售价 %d"),Grade(Hits),Hits,Tune.Price+Bonus):
            FString::Printf(TEXT("收肉 × %d   品质加价 +%d"),N,Bonus),1);
    }
    Check();
    return N;
}
bool FRun::AddLayer(int Index)
{
    if(Won || !Manual() || Index!=Book.Layers || Index>=LayerCount || (Index<=1 && !Book.Meat)) return false;
    if(Index==1) --Book.Meat;
    ++Book.Layers;
    LayerAt=Now;
    Feedback.Broadcast(FString::Printf(TEXT("%d / %d   %s"),Book.Layers,LayerCount,Ingredient(Index)),1);
    Check();
    return true;
}
void FRun::FinishBurger()
{
    Book.StockBonus+=Tune.Bonus(Book.NextGrade());
    Book.Portions.RemoveAt(0,1,EAllowShrinking::No);
    ++Book.Stock;
    ++Book.Made;
    Events.Add({Now,1,0});
}
bool FRun::Pack()
{
    if(Won || Book.Layers!=LayerCount) return false;
    const int Hits=Book.NextGrade();
    Book.Layers=0;
    FinishBurger();
    PickUp();
    Feedback.Broadcast(FString::Printf(TEXT("端起%s汉堡   售价 %d"),Grade(Hits),Tune.Price+Tune.Bonus(Hits)),2);
    Check();
    return true;
}
int FRun::Submit()
{
    if(Won || Manual()) return 0;
    const int N=Book.Meat;
    Book.Queue+=N;
    Book.Meat=0;
    Check();
    return N;
}
int FRun::PickUp()
{
    if(Won || !Book.Stock) return 0;
    const int N=Book.Stock;
    Book.Carried+=N;
    Book.CarriedBonus+=Book.StockBonus;
    Book.Stock=Book.StockBonus=0;
    Check();
    return N;
}
int FRun::Sell()
{
    if(Won || !Book.Carried) return 0;
    const int N=Book.Carried;
    LastSale=Now;
    const int Revenue=Book.CarryValue(Tune.Price);
    Book.SoldBonus+=Book.CarriedBonus;
    Book.CarriedBonus=Book.Carried=0;
    Book.Sold+=N;
    Book.Coins+=Revenue;
    Won=Book.Sold>=Tune.Goal;
    Events.Add({Now,0,N});
    Check();
    Feedback.Broadcast(FString::Printf(TEXT("售出 %d   +%d 金币"),N,Revenue),2);
    return N;
}
double FRun::Rate(bool Sales) const
{
    double N=0;
    for(auto E:Events) N+=Sales?E.Sold:E.Made;
    return Now>0?60*N/FMath::Min(Now,30.):0.;
}
void FRun::Step(double Delta)
{
    while(Delta>1e-9 && !Won)
    {
        const double Dt=FMath::Min(.05,Delta);
        Delta-=Dt;
        Now+=Dt;
        if(Grid.Advance(Dt,Tune)) Feedback.Broadcast(TEXT(""),0);
        if(!Book.Active && Book.Queue){ --Book.Queue; Book.Active=1; }
        if(Book.Active)
        {
            Book.Progress+=Dt/Tune.Assembly;
            if(Book.Progress+1e-9>=1)
            {
                Book.Progress=Book.Queue?FMath::Max(0.,Book.Progress-1):0;
                Book.Active=0;
                FinishBurger();
                Feedback.Broadcast(TEXT(""),1);
            }
        }
        if(Collector && Now+1e-9>=NextAuto)
        {
            NextAuto=Now+Tune.AutoPeriod;
            Automate();
        }
        while(Events.Num() && Events[0].At<=Now-30) Events.RemoveAt(0,1,EAllowShrinking::No);
        Check();
    }
}
const TArray<FOffer>& Catalog()
{
    static const TArray<FOffer> Data={
        {TEXT("spatula_02"),TEXT("加宽锅铲"),20,{},EEffect::Blade,2,TEXT("四格，批量按压翻面")},
        {TEXT("grill_02"),TEXT("扩建烤架"),40,TEXT("spatula_02"),EEffect::Grill,4,TEXT("容量 4 → 16 格")},
        {TEXT("assembly_02"),TEXT("快速装配台"),60,{},EEffect::Speed,1.2,TEXT("提交后自动拼装 1.2 秒/个")},
        {TEXT("spatula_03"),TEXT("巨型锅铲"),100,TEXT("spatula_02"),EEffect::Blade,4,TEXT("取放、翻面、收肉 ×16")},
        {TEXT("grill_03"),TEXT("大型烤架"),150,TEXT("grill_02"),EEffect::Grill,8,TEXT("容量 16 → 64 格")},
        {TEXT("collector_01"),TEXT("批量收集器"),200,{},EEffect::Collector,1,TEXT("手动 → 自动收熟肉")},
        {TEXT("auto_grill_01"),TEXT("自动翻肉机"),300,TEXT("collector_01"),EEffect::Robot,1,TEXT("手动 → 自动上料翻面")},
        {TEXT("auto_delivery_01"),TEXT("自动出餐机"),500,TEXT("auto_grill_01"),EEffect::Dispatch,1,TEXT("手动 → 自动装配销售")}
    };
    return Data;
}
bool Valid(const TArray<FOffer>& Data)
{
    TMap<FString,const FOffer*> Map;
    for(const auto& O:Data)
    {
        if(O.Id.IsEmpty() || Map.Contains(O.Id) || O.Cost<0 || !FMath::IsFinite(O.Value) || O.Value<=0) return false;
        switch(O.Effect)
        {
            case EEffect::Blade: if(O.Value!=2 && O.Value!=4) return false; break;
            case EEffect::Grill: if(O.Value!=4 && O.Value!=8) return false; break;
            case EEffect::Speed: if(O.Value>=FTuning().Assembly) return false; break;
            case EEffect::Collector: case EEffect::Robot: case EEffect::Dispatch: if(O.Value!=1) return false; break;
            default: return false;
        }
        Map.Add(O.Id,&O);
    }
    for(const auto& O:Data)
    {
        FString Key=O.Need;
        for(int I=0;!Key.IsEmpty();++I)
        {
            if(I>=Data.Num() || !Map.Contains(Key)) return false;
            Key=Map[Key]->Need;
        }
    }
    return true;
}

FString FRun::Reason(int Index) const
{
    if(Won || !Catalog().IsValidIndex(Index) || !Valid(Catalog())) return TEXT("不可用");
    const auto& O=Catalog()[Index];
    if(Owned.Contains(O.Id)) return TEXT("已购买");
    if(!O.Need.IsEmpty() && !Owned.Contains(O.Need)) return TEXT("未解锁");
    if(Book.Coins<O.Cost) return FString::Printf(TEXT("还差 %d 金币"),O.Cost-Book.Coins);
    if((O.Effect==EEffect::Blade && Grid.Width*2!=O.Value)
       || (O.Effect==EEffect::Grill && Grid.Side*2!=O.Value)
       || (O.Effect==EEffect::Speed && Tune.Assembly<=O.Value)) return TEXT("效果不可用");
    return {};
}

bool FRun::Buy(int Index)
{
    FString Why=Reason(Index);
    if(!Why.IsEmpty()){ Feedback.Broadcast(Why,3); return false; }
    const FOffer& O=Catalog()[Index];
    switch(O.Effect)
    {
        case EEffect::Blade:
            Grid.Width=int(O.Value);
            Grid.Side=FMath::Max(Grid.Side,2);
            break;
        case EEffect::Grill: Grid.Side=int(O.Value); break;
        case EEffect::Speed: Assembler=true; Tune.Assembly=O.Value; break;
        case EEffect::Collector: Collector=true; break;
        case EEffect::Robot: Robot=true; break;
        case EEffect::Dispatch: Dispatch=true; LastSale=Now; break;
        default: return false;
    }
    EndPress();
    Book.Coins-=O.Cost;
    Book.Spent+=O.Cost;
    Owned.Add(O.Id);
    Check();
    Feedback.Broadcast(O.Name+TEXT("  ")+O.Detail,2);
    return true;
}

int FRun::Flip(FVector2D Point)
{
    if(Won) return 0;
    const int N=Grid.Swing(Point,Now,Tune);
    if(N) EndPress();
    if(Grid.LastCriticals)
        Feedback.Broadcast(FString::Printf(TEXT("翻面暴击！  品质 +%d"),Grid.LastCriticals),2);
    else if(N && Grid.Side==1)
        Feedback.Broadcast(FString::Printf(TEXT("第 %d 次翻面  ·  %s"),Grid.Cells[0].Flips,
            Grid.LastRolls?TEXT("未触发暴击"):TEXT("两面受热继续累计")),1);
    else if(N) Feedback.Broadcast(FString::Printf(TEXT("翻面 × %d"),N),N>=4?5:4);
    return N;
}

void FRun::Automate()
{
    if(Won || !Collector) return;
    for(int I=0;I<64;++I)
        if(Grid.Cells[I].Heat==EHeat::Done) Collect(I,false);
    if(Robot)
    {
        if(Book.Queue+Book.Active+Book.Meat<Tune.Backlog)
        {
            const int Loaded=Grid.Load();
            Book.Raw=FMath::Max(0,Book.Raw-Loaded);
        }
        for(int N=0;N<64;++N)
        {
            const int I=Cursor++%64;
            if(Grid.Cells[I].Heat==EHeat::Ready)
            {
                Grid.Swing({I%8+.5,I/8+.5},Now,Tune,false);
                break;
            }
        }
    }
    if(Dispatch)
    {
        Submit();
        if(Book.Stock+Book.Carried>=Tune.Batch || Now-LastSale>=Tune.SalePeriod || Book.Sold+Book.Stock+Book.Carried>=Tune.Goal)
        {
            PickUp();
            Sell();
        }
    }
}
}
