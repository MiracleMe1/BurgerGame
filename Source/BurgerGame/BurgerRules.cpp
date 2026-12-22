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
    return Names[FMath::Clamp(Hits,0,4)];
}

FPattyQuality FSlot::Quality(const FTuning& T) const
{
    // Age restarts on Ready/Done. Freeze the top face at takeoff and count
    // only contact time after landing, even when a frame spans a transition.
    const double A=Heat==EHeat::First?Age:Heat==EHeat::Ready?T.Side+Age:FirstSeconds;
    const double B=Heat==EHeat::Second?Age:Heat==EHeat::Done?T.Side+Age:0.;
    const double Normal=FMath::Min(A,T.Side)+FMath::Min(B,T.Side);
    const double Extra=FMath::Max(0.,A+B-Normal);
    FPattyQuality Q;
    Q.Doneness=FMath::Min(100.,40*Normal/T.Side+10*Extra);
    auto Crust=[&](double Seconds,bool& Burnt)
    {
        const double Late=Seconds-T.Side-T.PerfectWindow;
        Burnt=Late>.6;
        double Value=100*FMath::Min(1.,Seconds/T.Side);
        if(Late>1e-9) Value=FMath::Max(0.,FPattyQuality::Crisp-60*Late);
        else if(Seconds>T.Side) Value=100-15*(Seconds-T.Side)/T.PerfectWindow;
        return UnderPressed?Value*.70:Value;
    };
    Q.FirstCrust=Crust(A,Q.FirstBurnt);
    Q.SecondCrust=Crust(B,Q.SecondBurnt);
    const bool Squeezed=OverPressed || (Heat==EHeat::Pressing && Age>T.PressTime+T.PerfectWindow+1e-9);
    Q.Juice=FMath::Max(0.,100-(Squeezed?24:0)-4*Normal-10*Extra);
    return Q;
}

int FSlot::Score(const FPattyQuality& Q,bool HandLift) const
{
    if(Heat!=EHeat::Done || Q.Juice<=0) return 0;
    // With automatic prep, the first face replaces the seasoning point.
    // Machines never earn the player's flip or lift points.
    const int Prep=HandSeasoned?SeasonedOnTime:(HandFlipped && Q.FirstCrust+1e-7>=FPattyQuality::Crisp);
    return Prep+(HandFlipped && Q.Golden())+(HandLift && Q.JustRight())+(HandLift && Q.Moist());
}

int FGrill::Advance(double Dt,const FTuning& T)
{
    int Landed=0;
    for(FSlot& C:Cells)
    {
        if(C.Heat==EHeat::Flying)
        {
            C.Age+=Dt;
            if(C.Age+1e-9<T.Flight) continue;
            C.Enter(EHeat::Second,FMath::Max(0.,C.Age-T.Flight));
            ++Landed;
        }
        else if(C.Heat==EHeat::First || C.Heat==EHeat::Second) C.Age+=Dt;
        else
        {
            if(C.Heat==EHeat::Ready || C.Heat==EHeat::Done || C.Heat==EHeat::Pressing || C.Heat==EHeat::Season) C.Age+=Dt;
            continue;
        }
        if(C.Age+1e-9>=T.Side)
            C.Enter(C.Heat==EHeat::First?EHeat::Ready:EHeat::Done,FMath::Max(0.,C.Age-T.Side));
    }
    return Landed;
}

int FGrill::Target(FVector2D Point) const
{
    if(Point.X<0 || Point.Y<0 || Point.X>=Side || Point.Y>=Side) return INDEX_NONE;
    return int(Point.X)+8*int(Point.Y);
}

TArray<int> FGrill::Select(FVector2D Point,EHeat State) const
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
            if(Cells[I].Heat==State) Result.Add(I);
        }
    auto D=[&](int I){ return (Point-FVector2D(I%8+.5,I/8+.5)).SizeSquared(); };
    Result.Sort([&](int A,int B){ return D(A)==D(B)? A<B:D(A)<D(B); });
    return Result;
}

int FGrill::Swing(FVector2D Point,double Now,const FTuning& T,bool Manual)
{
    if(Now+1e-9<NextSwing) return 0;
    TArray<int> Selected=Select(Point);
    for(int I:Selected)
    {
        auto& C=Cells[I];
        C.FirstSeconds=T.Side+C.Age;
        C.HandFlipped=Manual;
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
    auto& C=Grid.Cells[0];
    if(Won || Grid.Target(Point)!=0 || C.Heat!=EHeat::Raw) return false;
    C.Enter(EHeat::Pressing);
    Feedback.Broadcast(TEXT(""),0);
    return true;
}
void FRun::EndPress(bool Cancel)
{
    auto& C=Grid.Cells[0];
    if(Won || C.Heat!=EHeat::Pressing) return;
    if(Cancel){ C.Enter(EHeat::Raw); return; }
    const bool Good=C.InPrepZone(Tune);
    C.UnderPressed=!Good && C.Age<Tune.PressTime;
    C.OverPressed=!Good && !C.UnderPressed;
    C.Enter(EHeat::Season);
    Feedback.Broadcast(Good?TEXT("厚薄刚好"):C.UnderPressed?TEXT("压得太轻，脆壳较薄"):TEXT("压得太久，流失了肉汁"),Good?1:0);
}
int FRun::Collect(int Index,bool ByHand)
{
    const auto& C=Grid.Cells[Index];
    const auto Q=C.Quality(Tune);
    const int Hits=C.Score(Q,ByHand);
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
            Grid.Cells[J]={Grid.Side==1?EHeat::Raw:EHeat::First,++Grid.Serial,0};
            ++N;
            if(!--Book.Raw) break;
        }
        Feedback.Broadcast(FString::Printf(TEXT("下锅 × %d"),N),0);
    }
    else if(H==EHeat::Season)
    {
        auto& C=Grid.Cells[I];
        const bool Good=C.InPrepZone(Tune);
        C.HandSeasoned=true;
        C.SeasonedOnTime=Good;
        C.Enter(EHeat::First);
        Feedback.Broadcast(Good?TEXT("调味恰好  +1"):TEXT("已撒盐和胡椒"),Good?1:0);
        N=1;
    }
    else if(H==EHeat::Done)
    {
        int Hits=0,Bonus=0;
        for(int J:Grid.Select(Point,H))
        {
            Hits=Collect(J,true);
            Bonus+=Tune.Bonus(Hits);
            ++N;
        }
        Feedback.Broadcast(N==1?FString::Printf(TEXT("%s肉饼  ·  %d / 4    售价 %d"),Grade(Hits),Hits,Tune.Price+Bonus):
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
    Feedback.Broadcast(FString::Printf(TEXT("%s汉堡入库   售价 %d"),Grade(Hits),Tune.Price+Tune.Bonus(Hits)),2);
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
int FRun::Sell()
{
    if(Won || !Book.Stock) return 0;
    const int N=Book.Stock;
    LastSale=Now;
    const int Revenue=Book.Value(Tune.Price);
    Book.SoldBonus+=Book.StockBonus;
    Book.StockBonus=0;
    Book.Stock=0;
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
        {TEXT("spatula_02"),TEXT("加宽锅铲"),20,{},EEffect::Blade,2,TEXT("四格，自动压肉调味")},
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
    if((Grid.Side>1 || Robot) && Grid.Cells[0].Preparing()) Grid.Cells[0].Enter(EHeat::First);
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
    int N=Grid.Swing(Point,Now,Tune);
    if(N && Grid.Side==1)
    {
        const auto Q=Grid.Cells[0].Quality(Tune);
        Feedback.Broadcast(Q.FirstBurnt?TEXT("第一面已焦，尽快煎熟出锅"):
            Q.FirstCrust>=FPattyQuality::Crisp?TEXT("第一面金黄，煎好另一面"):TEXT("第一面脆壳不足，留意肉汁"),1);
    }
    else if(N) Feedback.Broadcast(FString::Printf(TEXT("%s翻面 × %d"),N>=4?TEXT("浪涌！  "):TEXT(""),N),N>=4?5:4);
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
        if(Book.Stock>=Tune.Batch || Now-LastSale>=Tune.SalePeriod || Book.Sold+Book.Stock>=Tune.Goal) Sell();
    }
}
}
