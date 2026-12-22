#include "BurgerWorld.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceConstant.h"
#include "UObject/SavePackage.h"

// Author the initial layout once. All geometry lives in the level after saving.
bool ABurgerRoom::BakeKitchen()
{
    if(GetWorld()->IsGameWorld() || Fixtures.Num()) return false;
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(!Cube || !Cylinder || !Parent) return false;
    bool bSaved=true;
    TMap<uint32,UMaterialInstanceConstant*> Swatches;
    auto Paint=[&](UStaticMeshComponent* Mesh,uint32 Color,bool Round=false)
    {
        auto& Mat=Swatches.FindOrAdd(Color);
        if(!Mat)
        {
            const FString Name=FString::Printf(TEXT("MI_%06X"),Color);
            const FString Path=TEXT("/Game/ProjectBurger/Materials/")+Name;
            if(FPackageName::DoesPackageExist(Path))
                Mat=LoadObject<UMaterialInstanceConstant>(nullptr,*(Path+TEXT(".")+Name));
            else
            {
                auto* Package=CreatePackage(*Path);
                Mat=NewObject<UMaterialInstanceConstant>(Package,*Name,RF_Public|RF_Standalone|RF_Transactional);
                Mat->SetParentEditorOnly(Parent);
                Mat->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Color")),FLinearColor::FromSRGBColor(FColor(0xff000000|Color)));
                Mat->PostEditChange();
                FAssetRegistryModule::AssetCreated(Mat);
                FSavePackageArgs Args;
                Args.TopLevelFlags=RF_Standalone|RF_Public;
                bSaved &= UPackage::SavePackage(Package,Mat,*FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension()),Args);
            }
        }
        if(!Mat) bSaved=false;
        Mesh->SetStaticMesh(Round?Cylinder:Cube);
        Mesh->SetMaterial(0,Mat);
        Mesh->SetCastShadow(false);
    };
    SetActorLabel(TEXT("Kitchen_Scenery"));
    SetFolderPath(TEXT("Kitchen/Scenery"));
    int Index=0;
    for(int X:{-350,350}) for(int Y:{-300,300})
    {
        auto* Lamp=GetWorld()->SpawnActor<APointLight>(FVector(X,Y,355),FRotator::ZeroRotator);
        Lamp->SetActorLabel(FString::Printf(TEXT("Galley_Light_%d"),++Index));
        Lamp->SetFolderPath(TEXT("Kitchen/Lights"));
        auto* Light=Lamp->PointLightComponent.Get();
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetIntensity(4500);
        Light->SetAttenuationRadius(1150);
    }
    auto Shell=[&](const TCHAR* Name,FVector P,FVector Size,uint32 Tint)
    {
        auto* A=GetWorld()->SpawnActor<AStaticMeshActor>(P,FRotator::ZeroRotator);
        A->SetActorLabel(Name);
        A->SetFolderPath(TEXT("Kitchen/Shell"));
        Paint(A->GetStaticMeshComponent(),Tint);
        A->SetActorScale3D(Size/100.);
    };
    Shell(TEXT("Floor"),{0,0,-10},{1200,1200,20},0x4c98a2);
    Shell(TEXT("Ceiling"),{0,0,450},{1200,1200,20},0x3193a6);
    for(int S:{-1,1})
    {
        Shell(S>0?TEXT("Front"):TEXT("Back"),{610.*S,0,220},{20,1240,440},0x17516a);
        Shell(S>0?TEXT("Right"):TEXT("Left"),{0,610.*S,220},{1200,20,440},0x206380);
    }
    TMap<EStation,ABurgerFixture*> ByRole;
    auto Station=[&](EStation StationType,const TCHAR* Name,FVector P,FVector Size,uint32 Tint,const TCHAR* Caption,FVector Offset,double Yaw=180.)
    {
        auto* A=GetWorld()->SpawnActor<ABurgerFixture>(P,FRotator::ZeroRotator);
        A->SetActorLabel(Name);
        A->SetFolderPath(TEXT("Kitchen/Stations"));
        A->StationType=StationType;
        Paint(A->Counter,Tint);
        A->Counter->SetRelativeTransform(FTransform(FQuat::Identity,{0,0,-Size.Z*.5},Size/100));
        A->Label->SetRelativeLocationAndRotation(Offset,FRotator(0,Yaw,0));
        A->Label->SetText(FText::FromString(Caption));
        Fixtures.Add(A);
        ByRole.Add(StationType,A);
    };
    Station(EStation::Grill,TEXT("01_Grill"),{0,0,90},{190,190,90},0x233048,TEXT("01   GRILL"),{102,0,26});
    Station(EStation::Stack,TEXT("02_Assembly"),{0,244,90},{125,128,90},0x178ba2,TEXT("02  STACK"),{60,0,56});
    Station(EStation::Stock,TEXT("03_Stock"),{200,292,64},{160,160,64},0x245387,TEXT("STOCK"),{72,0,211});
    Station(EStation::Sell,TEXT("04_Sales"),{-220,320,90},{115,145,90},0x2eb476,TEXT("03  SELL"),{0,0,20},-90);
    Station(EStation::Shop,TEXT("05_Upgrade"),{-434,261,140},{74,110,140},0x8556c7,TEXT("UPGRADE"),{44,0,10},0);
    Station(EStation::Supply,TEXT("06_ColdRoom"),{-195,-335,0},{252,60,174},0x102e49,TEXT("COLD ROOM    -18 C"),{0,8,234},90);
    ByRole[EStation::Supply]->Counter->SetRelativeLocation({0,-205,87});
    auto Sign=[&](const TCHAR* Name,FVector P,const TCHAR* Text,int Size)
    {
        auto* A=GetWorld()->SpawnActor<ATextRenderActor>(P,FRotator(0,180,0));
        A->SetActorLabel(Name);
        A->SetFolderPath(TEXT("Kitchen/Scenery"));
        A->GetTextRender()->SetHorizontalAlignment(EHTA_Center);
        A->GetTextRender()->SetWorldSize(Size);
        A->GetTextRender()->SetText(FText::FromString(Text));
        return A;
    };
    OrderSign=Sign(TEXT("Order_Display"),{575,0,224},TEXT("ORDER   0 / 500"),45);

    AActor* Host=this;
    TMap<uint64,FBatch*> Bins;
    auto Select=[&](ABurgerFixture* Counter){Host=Counter; Bins.Reset();};
    auto Part=[&](FVector Pos,FVector Size,uint32 Color,bool Round=false,FRotator Rot=FRotator::ZeroRotator)
    {
        auto& B=Bins.FindOrAdd(Color+uint64(Round)*0x1000000);
        if(!B)
        {
            B=NewObject<FBatch>(Host,*FString::Printf(TEXT("Trim_%06X_%s"),Color,Round?TEXT("Round"):TEXT("Box")),RF_Transactional);
            Host->AddInstanceComponent(B);
            B->SetupAttachment(Host->GetRootComponent());
            Paint(B,Color,Round);
            B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            B->RegisterComponent();
        }
        B->AddInstance(FTransform(Rot,Pos-Host->GetActorLocation(),Size/100));
    };
    auto Disc=[&](double X,double Y,double Z,double W,double H,uint32 C)
    {
        Part({X,Y,Z},{H,W,3},C,true,{90,0,0});
    };
    constexpr uint32 Deep=0x102e49, Brass=0xffac30, White=0xfff0b8, Aqua=0x50f4dd;
    for(int X=0;X<12;++X) for(int Y=0;Y<12;++Y)
        Part({X*100.-550,Y*100.-550,.1},{98,98,.2},(X+Y)%2?0x448894:0x62a2a6);
    // Brass portholes, bubble trails and a school of lanternfish.
    for(double Y:{-375.,375.})
    {
        Disc(597,Y,232,325,325,Deep);
        Disc(593,Y,232,311,311,Brass);
        Disc(590,Y,232,272,272,Deep);
        Disc(586,Y,232,256,256,0x126899);
        for(int I=0;I<12;++I)
        {
            double A=I*PI/6;
            Disc(589,Y+146*FMath::Cos(A),232+146*FMath::Sin(A),9,9,White);
        }
        for(int I=0;I<3;++I)
        {
            const double U=Y+(I==0?25.:-38.), Z=181+I*48;
            const uint32 Color=I==1?0xff684a:Brass;
            Part({581,U-33,Z},{3,23,23},Color,false,{0,0,45});
            Disc(578,U,Z,64,36,Color);
            Disc(574,U+15,Z+4,13,13,White);
            Disc(570,U+17,Z+4,7,7,Deep);
            Disc(578,Y+68+I%2*14,242+20*I,7+I*3,7+I*3,Aqua);
        }
    }
    for(double Y:{-594.,594.}) for(int Z:{35,300,315})
        Part({0,Y,double(Z)},{1200,10,8},Z==300?Brass:Deep);
    Part({590,0,252},{10,408,118},Brass);
    Part({581,0,252},{10,396,106},Deep);
    Sign(TEXT("Kitchen_Title"),{574,0,279},TEXT("~  THE  BUBBLE  GALLEY  ~"),21);
    // Counter fascia and indicator lamps.
    for(const auto& Fixture:Fixtures)
    {
        if(Fixture->StationType==EStation::Supply || Fixture->StationType==EStation::Stack) continue;
        Select(Fixture);
        auto* C=Fixture->Counter.Get();
        FVector P=C->GetComponentLocation(), S=C->GetComponentScale()*100;
        Part(P+FVector(0,0,S.Z*.5-5),{S.X+1,S.Y+1,7},Deep);
        Part(P+FVector(0,0,S.Z*.5-10),{S.X+1,S.Y+1,3},Brass);
        Part({P.X,P.Y,9},{S.X+1,S.Y+1,12},Deep);
        for(int I:{-1,1})
            Part(P+FVector(-S.X*.5,I*(S.Y*.5-5),0),{2,6,S.Z-35},White);
    }
    Select(ByRole[EStation::Grill]);
    for(int I=-2;I<=2;++I)
    {
        Disc(-97,I*32,54,22,22,Deep);
        Disc(-100,I*32,54,16,16,I?Brass:0xff4224);
        Disc(-102,I*32,58,4,4,White);
    }
    for(int I=-5;I<=5;++I) Part({-96,I*12.,27},{2,8,4},0x080f20);
    Select(ByRole[EStation::Shop]);
    for(int I=0;I<4;++I) Part({-394,232.+19*I,110},{5,10,10},I%2?Brass:Aqua);
    Select(ByRole[EStation::Grill]);
    for(int I=0;I<3;++I) Disc(114,-33+33*I,153,27,27,Deep);
    GetWorld()->EditorViews.SetNum(FMath::Max(4,GetWorld()->EditorViews.Num()));
    for(auto& View:GetWorld()->EditorViews)
    {
        View.CamPosition=FVector(-480,-70,250);
        View.CamRotation=FRotator(-16,13,0);
    }
    return bSaved;
}
#endif
