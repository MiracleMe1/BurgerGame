#pragma once
#include "CoreMinimal.h"

namespace Burger
{
struct FTuning
{
    double Side=2, Flight=.46, Cooldown=.30, Assembly=2, AutoPeriod=.5, SalePeriod=8;
    int Price=5, Goal=500, Batch=8, Backlog=96;
    double CriticalChance=.40, NodeRadius=4, PressGoal=.35;
    double CookRate(int Power) const
    {
        constexpr double Rates[]={.35,.65,1.,1.3,1.55};
        return 40/Side*Rates[FMath::Clamp(Power,0,4)];
    }
    double CrustRate(int Power) const
    {
        constexpr double Rates[]={0.,.35,1.,1.7,2.35};
        return 80/Side*Rates[FMath::Clamp(Power,0,4)];
    }
    int Bonus(int Hits) const
    {
        constexpr int Values[]={0,1,3,5,7};
        return Values[FMath::Clamp(Hits,0,4)]+2*FMath::Max(0,Hits-4);
    }
    float Reach=300, Walk=330, Sprint=590, Dash=900, Sensitivity=.13f;
};

enum class EHeat : uint8 { Empty, First, Ready, Flying, Second, Done };
constexpr int LayerCount=5;
const TCHAR* Ingredient(int Index);
const TCHAR* Grade(int Hits);

// Game meters, in percent. Crust is measured independently on each face.
struct FPattyQuality
{
    double Doneness=0, FirstCrust=0, SecondCrust=0, Juice=100;
    bool FirstBurnt=false, SecondBurnt=false;
    static constexpr double Cooked=80, Overdone=94, Crisp=85, Juicy=65;
    bool JustRight() const { return Doneness+1e-7>=Cooked && Doneness<=Overdone+1e-7; }
    bool Golden() const { return FMath::Min(FirstCrust,SecondCrust)+1e-7>=Crisp; }
    bool Moist() const { return Juice+1e-7>=Juicy; }
};

struct FSlot
{
    EHeat Heat=EHeat::Empty;
    int Serial=0;
    double Age=0;
    double Contact[2]={}, Pressed[2]={}, Brown[2]={};
    double Cook=0, JuiceLoss=0;
    int Flips=0, Criticals=0;
    uint8 Tried=0;
    bool Pressing=false, HandFlipped=false;
    int Face() const {return Flips%2;}
    bool OnPlate() const {return Heat!=EHeat::Empty && Heat!=EHeat::Flying;}
    int Node(const FTuning& T) const;
    FPattyQuality Quality() const;
    int Score(const FTuning& T,bool HandLift) const;
    void Enter(EHeat Next,double Elapsed=0){ Heat=Next; Age=Elapsed; }
};

struct FGrill
{
    // Fixed stride. Expansion reveals new addresses without moving existing data.
    FSlot Cells[64];
    int Side=1, Width=1, Serial=0;
    double NextSwing=0;
    int Power=2;
    FRandomStream Dice{9173};
    int LastCriticals=0, LastRolls=0;
    int AdjustPower(int Delta){return Power=FMath::Clamp(Power+Delta,0,4);}
    const TCHAR* PowerName() const;
    bool Active(int I) const { return I>=0 && I<64 && I%8<Side && I/8<Side; }
    int Count(EHeat H) const;
    int Load();
    int Advance(double Dt,const FTuning& T);
    int Target(FVector2D Point) const;
    TArray<int> Select(FVector2D Point,EHeat State=EHeat::Ready,bool AllOnPlate=false) const;
    int Swing(FVector2D Point,double Now,const FTuning& T,bool Manual=true);
};
struct FLedger
{
    int Raw=0, Layers=0;
    int Collected=0, Meat=0, Queue=0, Active=0, Made=0, Stock=0, Sold=0, Coins=0, Spent=0;
    double Progress=0;
    // FIFO spans loose meat, the manual stack and the assembler until each burger is packed.
    struct FPortion
    {
        FPattyQuality Quality;
        int Points=0;
    };
    TArray<FPortion> Portions;
    int StockBonus=0, SoldBonus=0, Carried=0, CarriedBonus=0;
    int CarryValue(int Price) const {return Carried*Price+CarriedBonus;}
    int NextGrade() const { return Portions.IsEmpty()?0:Portions[0].Points; }
    int Value(int Price) const { return Stock*Price+StockBonus; }
    bool Balanced(int Price) const
    {
        return Raw>=0 && Meat>=0 && Layers>=0 && Layers<=LayerCount && !(Layers && Active)
            && Stock>=0 && Carried>=0 && Made==Stock+Carried+Sold && Coins+Spent==Price*Sold+SoldBonus && Collected==Meat+Queue+Active+Made+(Layers>=2)
            && Portions.Num()==Collected-Made;
    }
};
struct FFlow
{
    double At;
    int Made,Sold;
};
enum class EEffect { Blade, Grill, Speed, Collector, Robot, Dispatch };
struct FOffer
{
    FString Id, Name;
    int Cost;
    FString Need;
    EEffect Effect;
    double Value;
    FString Detail;
};
const TArray<FOffer>& Catalog();
bool Valid(const TArray<FOffer>& Data);
struct FRun
{
    FTuning Tune;
    FGrill Grid;
    FLedger Book;
    double Now=0;
    bool Won=false;
    TSet<FString> Owned;
    bool Assembler=false,Collector=false,Robot=false,Dispatch=false;
    double LayerAt=0;
    double NextAuto=0, LastSale=0;
    int Cursor=0;
    FString Reason(int Index) const;
    bool Buy(int Index);
    void Automate();
    int Flip(FVector2D Point);
    TArray<FFlow> Events;
    DECLARE_MULTICAST_DELEGATE_TwoParams(FFeedback,const FString&,int);
    FFeedback Feedback;
    void Step(double Delta);
    int TakeRaw();
    bool StartPress(FVector2D Point);
    void EndPress();
    int PressTarget=INDEX_NONE;
    int UseGrill(FVector2D Point);
    bool Manual() const { return Book.Layers || !(Assembler || Dispatch); }
    bool AddLayer(int Index);
    bool Pack();
    int Submit();
    int PickUp();
    int Sell();
    double Rate(bool Sales) const;
    void Check() const { ensure(Book.Balanced(Tune.Price)); }
private:
    void FinishBurger();
    int Collect(int Index,bool Manual);
};
}
