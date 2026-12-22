#include "BurgerWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextRenderActor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
double PitchCM(int Side){return Side==1?44.:22.;}
FVector TrayCenter(int I){ return {-46.,(I-2)*25.,0.}; }
// The imported metal wells sit below the cutting board, with lips at +1.94 cm.
constexpr double TrayBase=-1.3, TrayScale=.86;
FTransform LayerPose(int I,FVector Base,double Scale=1);
constexpr double LayerZ[]={2,6,8.7,10.2,14.2};
constexpr double LayerH[]={4,4,1.4,1.6,6.4};
FVector TrayOrigin(int I)
{
    const double Base=FMath::Max(TrayBase,2.6-TrayScale*LayerH[I]);
    return TrayCenter(I)+FVector(0,0,Base+TrayScale*(LayerH[I]*.5-LayerZ[I]));
}
void Paint(UStaticMeshComponent* Part,uint32 RGB,bool Square=true)
{
    Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Square?TEXT("/Engine/BasicShapes/Cube.Cube"):TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    auto* Mat=Part->CreateDynamicMaterialInstance(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
    if(Mat) Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(0xff000000|RGB)));
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
}
FVector Cell(int I,int Side,double Z)
{
    return {(I%8+.5-Side*.5)*PitchCM(Side),(I/8+.5-Side*.5)*PitchCM(Side),Z};
}
}
ABurgerCook::ABurgerCook()
{
    Eye=CreateDefaultSubobject<UCameraComponent>("Eye");
    Eye->SetupAttachment(RootComponent);
    Eye->SetRelativeLocation(FVector(0,0,68));
    Eye->bUsePawnControlRotation=true;
    Blade=CreateDefaultSubobject<UStaticMeshComponent>("Blade");
    Grip=CreateDefaultSubobject<UStaticMeshComponent>("Grip");
    for(auto* Part:{Blade.Get(),Grip.Get()})
    {
        Part->SetupAttachment(Eye);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void ABurgerCook::Pose(double Phase,int Width)
{
    if(!Blade->GetStaticMesh()){ Paint(Blade,0x9ee2ed); Paint(Grip,0xff632e); }
    const double Lift=FMath::Sin(PI*FMath::Clamp(Phase,0.,1.));
    FVector Pivot(23,18,-18);
    FRotator Tilt(8+24*Lift,-6,10+28*Lift);
    Grip->SetRelativeTransform(FTransform(Tilt,Pivot,FVector(.33,.028,.035)));
    Blade->SetRelativeTransform(FTransform(Tilt,Pivot+Tilt.Vector()*24,FVector(.19,.068*Width,.012)));
}

ABurgerFixture::ABurgerFixture()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Surface"));
    Counter=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Counter"));
    Counter->SetupAttachment(RootComponent);
    Counter->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Counter->SetCastShadow(false);
    Label=CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
    Label->SetupAttachment(RootComponent);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(21);
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

ABurgerRoom::ABurgerRoom()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>("Origin");
}

UStaticMeshComponent* ABurgerRoom::Box(FVector P,FVector Size,uint32 Tint,EStation Kind)
{
    auto* B=NewObject<UStaticMeshComponent>(this);
    B->SetupAttachment(RootComponent);
    Paint(B,Tint);
    B->SetRelativeTransform(FTransform(FQuat::Identity,P,Size/100));
    B->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    B->SetCollisionResponseToAllChannels(ECR_Block);
    B->RegisterComponent();
    Stations.Add(B,Kind);
    return B;
}

FBatch* ABurgerRoom::Group(uint32 Tint,bool Square,USceneComponent* Anchor,UStaticMesh* Model)
{
    auto* B=NewObject<FBatch>(this);
    B->SetupAttachment(Anchor?Anchor:RootComponent.Get());
    if(Model)
    {
        B->SetStaticMesh(Model);
        B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        B->SetCanEverAffectNavigation(false);
        B->SetCastShadow(false);
    }
    else Paint(B,Tint,Square);
    B->RegisterComponent();
    return B;
}

bool ABurgerRoom::BuildColdRoom()
{
    TInlineComponentArray<UStaticMeshComponent*> Parts(ColdRoom);
    for(auto* Part:Parts)
    {
        if(!Part->GetStaticMesh()) continue;
        const auto Name=Part->GetStaticMesh()->GetFName();
        if(Name==TEXT("SM_ColdDoorLeft")) Doors[0]=Part;
        if(Name==TEXT("SM_ColdDoorRight")) Doors[1]=Part;
    }
    if(!Doors[0] || !Doors[1]) return false;
    // Keep physical walls separate from the shelf interaction and the moving leaves.
    auto Block=[&](USceneComponent* Parent,FVector Center,FVector Extent,EStation Kind=EStation::None)
    {
        auto* Hit=NewObject<UBoxComponent>(this);
        Hit->SetupAttachment(Parent);
        Hit->SetRelativeLocation(Center);
        Hit->InitBoxExtent(Extent);
        Hit->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Hit->SetCanEverAffectNavigation(false);
        Hit->RegisterComponent();
        if(Kind!=EStation::None) Stations.Add(Hit,Kind);
    };
    auto* Root=ColdRoom->GetRootComponent();
    Block(Root,{0,-244,130},{180,8,130});
    Block(Root,{0,-126,267},{180,126,9});
    Block(Root,{0,-8,241},{180,8,27});
    for(int I=0;I<2;++I)
    {
        const double S=I?1.:-1.;
        Block(Root,{S*172,-126,130},{8,126,130});
        Block(Root,{S*129,-8,107},{51,8,107});
        const FVector Local=Doors[I]->GetRelativeRotation().UnrotateVector({S*41,12,107});
        Block(Doors[I],Local,{41,10,107},EStation::ColdDoor);
    }
    return true;
}

bool ABurgerRoom::InsideColdRoom(FVector Player) const
{
    if(!ColdRoom) return false;
    const FVector P=ColdRoom->GetActorTransform().InverseTransformPosition(Player);
    return P.Y<-35 && P.Y>-175 && FMath::Abs(P.X)<164 && P.Z>0 && P.Z<258;
}

void ABurgerRoom::OpenColdRoom(double Now)
{
    DoorOpen=true;
    DoorUntil=Now+5;
}

void ABurgerRoom::UpdateColdRoom(FVector Player,double Now,double Delta)
{
    if(!ColdRoom || (!DoorOpen && DoorTravel==0)) return;
    const FVector P=ColdRoom->GetActorTransform().InverseTransformPosition(Player);
    const bool Inside=InsideColdRoom(Player);
    Visited|=Inside;
    const bool Clear=P.Y>90 || FMath::Abs(P.X)>220;
    if(Clear && (Visited || Now>=DoorUntil))
    {
        DoorOpen=false;
        Visited=false;
    }
    // Reopen on a quick return. Never close across the player's capsule.
    if(!DoorOpen && !Clear) OpenColdRoom(Now);
    const double Next=FMath::FInterpConstantTo(DoorTravel,DoorOpen?1.:0.,Delta,2.);
    if(Next==DoorTravel) return;
    DoorTravel=Next;
    const double Offset=86*FMath::SmoothStep(0.,1.,Next);
    Doors[0]->SetRelativeLocation({-Offset,0,0});
    Doors[1]->SetRelativeLocation({Offset,0,0});
}

void ABurgerRoom::CreatePass(ABurgerFixture* Pass)
{
    auto* Mount=Pass->GetRootComponent();
    auto* Frame=Group(0x102e49,true,Mount);
    auto* Trim=Group(0xffb337,true,Mount);
    auto* Cream=Group(0xfff1d4,true,Mount);
    auto* Canopy=Group(0xf44a3c,true,Mount);
    auto* Lamp=Group(0x50f4dd,false,Mount);
    auto Add=[](FBatch* Part,FVector P,FVector S,double Pitch=0.)
    {
        Part->AddInstance(FTransform(FRotator(0,0,Pitch),P,S/100));
    };
    for(double X:{-53.,53.})
    {
        Add(Frame,{X,-20,61},{8,12,122});
        Add(Trim,{X,-27,61},{3,2,114});
        Add(Lamp,{X,-28,105},{7,7,3},90);
    }
    Add(Frame,{0,-21,113},{122,16,26});
    Add(Trim,{0,-30,101},{123,2,3});
    Add(Frame,{0,-37,2},{124,75,4});
    Add(Cream,{0,-40,4},{106,65,2});
    for(int I=0;I<11;++I)
    {
        const double X=(I-5)*11.;
        auto* Stripe=I%2?Cream:Canopy;
        Add(Stripe,{X,-35,133},{11,53,5},-14);
        Add(Stripe,{X,-60,123},{11,4,12});
    }
    Pass->Label->SetRelativeLocation({0,-32,107});
    Pass->Label->SetWorldSize(15);
    Pass->Label->SetText(FText::FromString(TEXT("SERVE")));
    auto* Opening=NewObject<UBoxComponent>(this);
    Opening->SetupAttachment(Mount);
    Opening->SetRelativeLocation({0,-30,53});
    Opening->InitBoxExtent({58,9,53});
    Opening->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Opening->SetCollisionResponseToAllChannels(ECR_Ignore);
    Opening->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Opening->RegisterComponent();
    Stations.Add(Opening,EStation::Sell);
}

void ABurgerRoom::UpdateTray(ABurgerCook* Cook,bool Visible)
{
    if(!CarryPlate && !Visible) return;
    if(!CarryPlate)
    {
        CarryPlate=Group(0xfff1d4,false,Cook->Eye);
        CarryPlate->AddInstance(FTransform(FQuat::Identity,{36,12,-13},{.162,.162,.009}));
        for(int I=0;I<Burger::LayerCount;++I)
        {
            CarryLayers[I]=Group(0xffffff,false,Cook->Eye,Stack[I]->GetStaticMesh());
            CarryLayers[I]->AddInstance(LayerPose(I,{36,12,-12.55},.51));
        }
    }
    CarryPlate->SetVisibility(Visible);
    for(auto* Part:CarryLayers) Part->SetVisibility(Visible);
    Cook->Blade->SetVisibility(!Visible);
    Cook->Grip->SetVisibility(!Visible);
}

bool ABurgerRoom::Build()
{
    TMap<EStation,ABurgerFixture*> ByRole;
    for(const auto& Fixture: Fixtures)
    {
        if(!IsValid(Fixture) || Fixture->StationType==EStation::None || ByRole.Contains(Fixture->StationType)) return false;
        ByRole.Add(Fixture->StationType,Fixture);
        Stations.Add(Fixture->Counter,Fixture->StationType);
    }
    if(!OrderSign || ByRole.Num()!=6) return false;
    Board=OrderSign->GetTextRender();
    Grill=ByRole[EStation::Grill];
    ColdRoom=ByRole[EStation::Supply];
    if(!BuildColdRoom()) return false;
    CreatePass(ByRole[EStation::Sell]);
    auto* Top=Grill->GetRootComponent();
    auto* Bench=ByRole[EStation::Stack]->GetRootComponent();
    Guide=Group(0xffcb16,true,Bench);
    for(int Edge=0;Edge<4;++Edge) Guide->AddInstance(FTransform::Identity);
    const uint32 Tints[]={0xf8ac49,0x672e22,0xffcb16,0x61cb36,0xff9840};
    for(int I=0;I<5;++I)
    {
        Layers[I]=Group(Tints[I],I==2,ByRole[EStation::Stock]->GetRootComponent());
        UStaticMesh* Ingredient=AssemblyIngredients.IsValidIndex(I)?AssemblyIngredients[I].Get():nullptr;
        Stack[I]=Group(Tints[I],I==2,Bench,Ingredient);
        Stack[I]->AddInstance(FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector));
        const FVector Center=TrayCenter(I);
        Trays[I]=Group(Tints[I],I==2,Bench,Ingredient);
        Trays[I]->AddInstance(LayerPose(I,TrayOrigin(I),TrayScale));
        auto* Hit=NewObject<UBoxComponent>(this);
        Hit->SetupAttachment(Bench);
        Hit->SetRelativeLocation(Center+FVector(0,0,4.25));
        Hit->InitBoxExtent({14,12.4,4.25});
        Hit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
        Hit->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Hit->RegisterComponent();
        Stations.Add(Hit,EStation::Stack);
        TrayIndices.Add(Hit,I);
    }
    for(uint32 C:{0u,0xf54152u,0xffb316u,0xd87530u,0x78412bu,0x5ceb84u,0xf54152u,0xf54152u,0xf54152u}) Heat.Add(Group(C,false,Top));
    Tiles=Group(0x586781,true,Top);
    auto* Dials=Group(0xcc3724,false,Top);
    DialGrip=Group(0xf65a32,true,Top);
    DialIndex=Group(0xfff4c4,true,Top);
    for(int I=0;I<3;++I)
    {
        const double Y=(I-1)*40.85;
        Dials->AddInstance(FTransform(FRotator(90,0,0),{-104,Y,-20.7},{.138,.138,.024}));
        DialGrip->AddInstance(FTransform::Identity);
        DialIndex->AddInstance(FTransform::Identity);
        auto* Hit=NewObject<UBoxComponent>(this);
        Hit->SetupAttachment(Top);
        Hit->SetRelativeLocation({-102,Y,-20.7});
        Hit->InitBoxExtent({7,11,11});
        Hit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
        Hit->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Hit->RegisterComponent();
        Stations.Add(Hit,EStation::HeatDial);
    }
    Crust=Group(0x4b2116,false,Top);
    Juices=Group(0xffbe69,false,Top);
    PressPlate=Group(0x99bec9,false,Top);
    PressPlate->AddInstance(FTransform::Identity);
    for(int I=0;I<32;++I)
    {
        const double Angle=I*2.39996, R=15*FMath::Sqrt((I+.5)/32.);
        const FVector P(R*FMath::Cos(Angle),R*FMath::Sin(Angle),7.1);
        Crust->AddInstance(FTransform(FRotator(0,17.*I,0),P-FVector(0,0,.3),{.055,.028,.004}));
        if(I%3==1) Juices->AddInstance(FTransform(FQuat::Identity,P-FVector(0,0,.08),{.016,.014,.006}));
    }
    TimerTrack=Group(0x102e49,true,Top);
    TimerZone=Group(0x26de86,true,Top);
    TimerHand=Group(0xffffff,true,Top);
    TimerTrack->AddInstance(FTransform(FQuat::Identity,{-30,0,1},{.09,.64,.02}));
    for(int I=0;I<4;++I) TimerZone->AddInstance(FTransform::Identity);
    TimerHand->AddInstance(FTransform::Identity);
    Marks=Group(0xffec62,true,Top);
    for(int I=0;I<3;++I)
    {
        MachineLights[I]=Group(0x50f4dd,false,Top);
        MachineLights[I]->AddInstance(FTransform(FRotator(90,0,0),{110,-33.+33*I,63},{.18,.18,.035}));
        MachineLights[I]->SetVisibility(false);
    }
    return true;
}

EStation ABurgerRoom::Trace(APlayerController* PC,float Reach,const Burger::FGrill& Grid,FVector2D& Aim,int& Tray) const
{
    FVector P; FRotator R;
    PC->GetPlayerViewPoint(P,R);
    Aim={-1,-1};
    Tray=INDEX_NONE;
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,P,P+R.Vector()*Reach,ECC_Visibility,
        FCollisionQueryParams(NAME_None,false,PC->GetPawn()))) return EStation::None;
    if(Grill && Hit.GetComponent()==Grill->Counter && FVector::DotProduct(Hit.ImpactNormal,Grill->GetActorUpVector())>.99)
    {
        const FTransform Surface=Grill->GetActorTransform();
        const FVector Q=Surface.InverseTransformPosition(Hit.ImpactPoint);
        const FVector Eye=Surface.InverseTransformPosition(P);
        // A near patty and a bare tile behind it can overlap in screen space.
        auto Project=[&](double Z)
        {
            const FVector V=Q+(Eye-Q)*(Z/(Eye.Z-Q.Z));
            return FVector2D(V.X/PitchCM(Grid.Side)+Grid.Side*.5,V.Y/PitchCM(Grid.Side)+Grid.Side*.5);
        };
        Aim=Project(.8);
        const auto Patty=Project(5.);
        const int I=Grid.Target(Patty), Tile=Grid.Target(Aim);
        auto Dist=[](FVector2D Point,int Index)
        {
            return (Point-FVector2D(Index%8+.5,Index/8+.5)).SizeSquared();
        };
        if(I!=INDEX_NONE && Grid.Cells[I].Heat!=Burger::EHeat::Empty &&
            (Tile==INDEX_NONE || Grid.Cells[Tile].Heat!=Burger::EHeat::Empty || Dist(Patty,I)<Dist(Aim,Tile)))
            Aim=Patty;
    }
    if(const int* Index=TrayIndices.Find(Hit.GetComponent())) Tray=*Index;
    return Stations.FindRef(Hit.GetComponent());
}

FTransform PattyPose(FVector Base,double U)
{
    Base.Z+=132*U*(1-U);
    return FTransform(FRotator(180*U,0,0),Base,FVector(.18,.18,.045));
}

void ABurgerRoom::Draw(const Burger::FGrill& Grid,const Burger::FTuning& Tune,FVector2D Aim)
{
    using namespace Burger;
    const bool Solo=Grid.Side==1;
    const auto& Patty=Grid.Cells[0];
    if(LastPower!=Grid.Power)
    {
        LastPower=Grid.Power;
        const double Angle=(Grid.Power-2)*33.;
        const FRotator Turn(0,0,Angle);
        for(int I=0;I<3;++I)
        {
            const FVector Base(-106,(I-1)*40.85,-20.7);
            DialGrip->UpdateInstanceTransform(I,FTransform(Turn,Base,{.024,.04,.11}),false,I==2,true);
            DialIndex->UpdateInstanceTransform(I,FTransform(Turn,Base+Turn.RotateVector({-1.5,0,3.1}),{.01,.018,.034}),false,I==2,true);
        }
    }
    const bool Pressing=Patty.Pressing;
    const bool Flipped=Solo && Patty.Flips>0 && Patty.OnPlate() && !Pressing;
    int Plate=INDEX_NONE;
    for(int I=0;I<64;++I) if(Grid.Cells[I].Pressing){Plate=I;break;}
    PressPlate->SetVisibility(Plate!=INDEX_NONE);
    if(Plate!=INDEX_NONE)
    {
        const double Size=Solo?.34:.17;
        PressPlate->UpdateInstanceTransform(0,FTransform(FQuat::Identity,Cell(Plate,Grid.Side,Solo?7.2:6.6),
            {Size,Size,.016}),false,true,true);
    }
    Crust->SetVisibility(Flipped);
    Juices->SetVisibility(Flipped);
    auto Tint=[](FBatch* Part,uint32 From,uint32 To,double Alpha)
    {
        auto Color=[](uint32 Hex){return FLinearColor::FromSRGBColor(FColor(0xff000000|Hex));};
        if(auto* Mat=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)))
            Mat->SetVectorParameterValue(TEXT("Color"),FMath::Lerp(Color(From),Color(To),float(Alpha)));
    };
    if(Solo && Patty.OnPlate())
    {
        const auto Q=Patty.Quality();
        Tint(Heat[int(EHeat::First)],0xf54152,0xbc6236,Q.Doneness/100);
        if(Patty.Flips)
        {
            const bool Burnt=Q.FirstBurnt || Q.SecondBurnt;
            const double Top=Patty.Face()?Q.FirstCrust:Q.SecondCrust;
            Tint(Heat[int(EHeat::Second)],0xad5630,0x29150f,Burnt?1.:1-Q.Juice/100);
            Tint(Crust,0xa7562a,0x32150e,Burnt?1.:Top/100);
            Crust->SetVisibility(Flipped && Top>15);
            const double Wet=Q.Juice/100;
            Juices->SetRelativeScale3D({1,1,Wet});
            Juices->SetRelativeLocation({0,0,6.75*(1-Wet)});
            Juices->SetVisibility(Flipped && Q.Juice>20);
        }
    }
    if(!Solo && LastSide==1)
    {
        Tint(Heat[int(EHeat::First)],0xf54152,0,0);
        Tint(Heat[int(EHeat::Second)],0x78412b,0,0);
    }
    const bool Show=Solo && Patty.Heat!=EHeat::Empty;
    for(auto* Part:{TimerTrack,TimerZone,TimerHand}) Part->SetVisibility(Show);
    if(Show)
    {
        for(int I=0;I<4;++I)
        {
            const double Node=(I+1)*20.;
            const bool Available=!(Patty.Tried & (1<<I)) && Patty.Cook<=Node+Tune.NodeRadius;
            const double Width=Available?1.2*Tune.NodeRadius/100:0;
            TimerZone->UpdateInstanceTransform(I,FTransform(FQuat::Identity,{-30,-30+.6*Node,2.2},{.08,Width,.006}),false,I==3,true);
        }
        TimerHand->UpdateInstanceTransform(0,FTransform(FQuat::Identity,{-30,-30+.6*FMath::Min(Patty.Cook,100.),3},{.11,.018,.012}),false,true,true);
    }
    const double Scale=Solo?2.:1.;
    bool Dirty=LastSide!=Grid.Side;
    if(Dirty)
    {
        Tiles->ClearInstances();
        for(int I=0;I<64;++I) if(Grid.Active(I))
            Tiles->AddInstance(FTransform(FQuat::Identity,Cell(I,Grid.Side,.4),{.205*Scale,.205*Scale,.008}));
        LastSide=Grid.Side;
    }
    const int Target=Grid.Target(Aim);
    const EHeat State=Target==INDEX_NONE?EHeat::Ready:Grid.Cells[Target].Heat;
    const auto Chosen=Grid.Select(Aim,State,State!=EHeat::Empty && State!=EHeat::Done);
    if(Dirty || Chosen!=Previous)
    {
        Marks->ClearInstances();
        for(int I:Chosen) Marks->AddInstance(FTransform(FQuat::Identity,Cell(I,Grid.Side,1),{.209*Scale,.209*Scale,.004}));
        Previous=Chosen;
    }
    for(int I=0;I<64;++I) Dirty|=Last[I]!=Grid.Cells[I].Heat;
    if(Dirty) for(auto* B:Heat) B->ClearInstances();
    bool Moving=false;
    for(int I=0;I<64;++I)
    {
        const FSlot& C=Grid.Cells[I];
        Last[I]=C.Heat;
        if(C.Heat==EHeat::Empty || (!Dirty && C.Heat!=EHeat::Flying)) continue;
        auto* B=Heat[int(Solo && C.Heat==EHeat::Done?EHeat::Second:
            Solo && C.Heat==EHeat::Ready?EHeat::First:C.Heat)];
        FTransform Pose=PattyPose(Cell(I,Grid.Side,4),C.Heat==EHeat::Flying?C.Age/Tune.Flight:0);
        if(Solo) Pose.SetScale3D({.36,.36,.055});
        if(Dirty) Indices[I]=B->AddInstance(Pose);
        else { B->UpdateInstanceTransform(Indices[I],Pose,false,false,true); Moving=true; }
    }
    if(Moving) Heat[int(EHeat::Flying)]->MarkRenderStateDirty();
}
namespace
{
FTransform LayerPose(int I,FVector Base,double Scale)
{
    const double W=I==2?15:(I==3?21:19);
    return FTransform(FRotator(0,I==2?32:0,0),Base+FVector(0,0,LayerZ[I]*Scale),FVector(W,W,LayerH[I])*Scale/100.);
}
}
void ABurgerRoom::Stock(int N,FVector Origin,int Across,int Depth)
{
    const int Old=Layers[0]->GetInstanceCount();
    if(Old==N) return;
    for(int I=0;I<5;++I)
    {
        if(N<Old) Layers[I]->ClearInstances();
        if(!N) continue;
        TArray<FTransform> New;
        New.Reserve(N>Old?N-Old:N);
        for(int J=N>Old?Old:0;J<N;++J)
        {
            FRandomStream Dice(2731+J);
            FVector P=Origin+FVector((J%Across-(Across-1)*.5)*22+Dice.FRand(),
                (J/Across%Depth-(Depth-1)*.5)*22+Dice.FRand(),J/(Across*Depth)*17.5);
            New.Add(LayerPose(I,P));
        }
        Layers[I]->AddInstances(New,false,false,false);
    }
}
void ABurgerRoom::Produce(const Burger::FRun& Run)
{
    const auto& B=Run.Book;
    MachineLights[0]->SetVisibility(Run.Collector);
    MachineLights[1]->SetVisibility(Run.Robot);
    MachineLights[2]->SetVisibility(Run.Dispatch);
    Stock(FMath::Min(B.Stock,588),FVector::ZeroVector,7,7);
    if(LastSold!=B.Sold)
    {
        Board->SetText(FText::FromString(FString::Printf(TEXT("ORDER   %d / %d"),B.Sold,Run.Tune.Goal)));
        LastSold=B.Sold;
    }
    Trays[1]->SetVisibility(B.Meat>0);
    const bool GuideOn=Run.Manual() && B.Layers<Burger::LayerCount && (B.Meat || B.Layers>=2);
    Guide->SetVisibility(GuideOn);
    if(GuideOn)
    {
        const FVector Center=TrayCenter(B.Layers)+FVector(0,0,2.2);
        for(int I=0;I<4;++I)
        {
            const double S=I%2?1.:-1.;
            const FVector Offset=I<2?FVector(S*12.8,0,0):FVector(0,S*10.7,0);
            const FVector Size=I<2?FVector(.019,.225,.008):FVector(.25,.019,.008);
            Guide->UpdateInstanceTransform(I,FTransform(FQuat::Identity,Center+Offset,Size),false,I==3,true);
        }
    }
    if(!Stacking && !B.Active && !B.Layers) return;
    Stacking=B.Active || B.Layers;
    for(int I=0;I<5;++I)
    {
        if(B.Layers)
        {
            const double T=I==B.Layers-1?FMath::Clamp((Run.Now-Run.LayerAt)/.22,0.,1.):1.;
            FVector Base=FMath::Lerp(TrayOrigin(I),FVector::ZeroVector,T);
            Base.Z+=80*T*(1-T);
            Stack[I]->UpdateInstanceTransform(0,LayerPose(I,Base,I<B.Layers?FMath::Lerp(TrayScale,2.,T):0),false,true,true);
            continue;
        }
        double T=FMath::Clamp(B.Progress*5-I,0.,1.);
        FVector Base(0,0,40*(1-T)*(1-T));
        Stack[I]->UpdateInstanceTransform(0,LayerPose(I,Base,B.Active && T>0?2:0),false,true,true);
    }
}
