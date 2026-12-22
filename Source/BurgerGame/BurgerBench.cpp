#include "BurgerWorld.h"
#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "DynamicRHI.h"
#include "Scalability.h"
#include "UnrealClient.h"

FTransform PattyPose(FVector Base,double U);

void ABurgerMode::SetTier(int Number)
{
    if(!Room || !Perf) return;
    if(!TestBatch)
    {
        auto* Sun=NewObject<UDirectionalLightComponent>(Room);
        Sun->SetWorldRotation(FRotator(-50,28,0));
        Sun->SetCastShadows(false);
        Sun->SetIntensity(5);
        Sun->RegisterComponent();
        Room->Box({0,0,-30},{6500,6500,30},0x124564);
        TestBatch=Room->Group(0xaf5125);
        const uint32 Palette[]={0xf8ac49,0x672e22,0xffcb16,0x61cb36,0xff9840};
        for(int I=0;I<5;++I) Room->Layers[I]=Room->Group(Palette[I],I==2);
        Overview=GetWorld()->SpawnActor<ACameraActor>();
    }
    const int Sizes[]={1000,5000,10000,50000,64,256,1024};
    Tier=FMath::Clamp(Number,1,7);
    Logical=Sizes[Tier-1];
    for(auto* B:Room->Layers) B->ClearInstances();
    TestBatch->ClearInstances();
    Flips.Reset();
    Frames.Reset();
    GameMs=DrawMs=GpuMs=Calls=0;
    double Begin=FPlatformTime::Seconds();
    if(Tier<=4) Room->Stock(Logical,{0,0,0},100,100);
    else
    {
        int Edge=FMath::RoundToInt(FMath::Sqrt(double(Logical)));
        for(int I=0;I<Logical;++I)
            Flips.Add(PattyPose({(I%Edge-(Edge-1)*.5)*24,(I/Edge-(Edge-1)*.5)*24,4},0));
        TestBatch->AddInstances(Flips,false,false,false);
    }
    Born=PreviousFrame=FPlatformTime::Seconds();
    BuildMs=(Born-Begin)*1000;
    const FVector Eye=Tier<=4?FVector(-1600,0,2200):FVector(-530,0,810);
    Overview->SetActorLocationAndRotation(Eye,(-Eye).Rotation());
    if(auto* P=GetWorld()->GetFirstPlayerController())
    {
        P->SetViewTarget(Overview);
        if(APawn* Pawn=P->GetPawn()) Pawn->SetActorHiddenInGame(true);
    }
    UE_LOG(LogTemp,Display,TEXT("BURGER_TIER %s"),*Summary());
}
int ABurgerMode::Instances() const
{
    int N=TestBatch?TestBatch->GetInstanceCount():0;
    for(auto* B:Room->Layers) if(B) N+=B->GetInstanceCount();
    return N;
}
FString ABurgerMode::Summary() const
{
    return FString::Printf(TEXT("档位 %d    数量 %d    实例 %d    翻转 %d    创建 %.2f ms    1–7 切换 / R 重置"),
        Tier,Logical,Instances(),Flips.Num(),BuildMs);
}
void ABurgerMode::Sample()
{
    const double Time=FPlatformTime::Seconds();
    const double Age=Time-Born;
    if(Flips.Num())
    {
        double U=FMath::Fmod(Age,Run.Tune.Flight)/Run.Tune.Flight;
        for(auto& X:Flips)
        {
            FVector P=X.GetTranslation(); P.Z=4;
            X=PattyPose(P,U);
        }
        TestBatch->BatchUpdateInstancesTransforms(0,Flips,false,true,true);
    }
    if(Bench && Age>=5)
    {
        Frames.Add((Time-PreviousFrame)*1000);
        GameMs+=FPlatformTime::ToMilliseconds(GGameThreadTime);
        DrawMs+=FPlatformTime::ToMilliseconds(GRenderThreadTime);
        GpuMs+=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
        Calls+=GNumDrawCallsRHI[0];
        if(Age>=35)
        {
            Frames.Sort();
            int N=Frames.Num();
            FVector2D Size;
            GetWorld()->GetGameViewport()->GetViewportSize(Size);
            UE_LOG(LogTemp,Display,TEXT("BURGER_RESULT tier=%d count=%d instances=%d build=%.3f seconds=%.2f frames=%d avg=%.3f p95=%.3f game=%.3f draw=%.3f gpu=%.3f calls=%.1f ramMB=%llu size=%.0fx%.0f quality=%d cap=%.1f"),
                Tier,Logical,Instances(),BuildMs,Age-5,N,(Age-5)*1000/N,Frames[FMath::CeilToInt(.95*N)-1],
                GameMs/N,DrawMs/N,GpuMs/N,Calls/N,uint64(FPlatformMemory::GetStats().UsedPhysical>>20),Size.X,Size.Y,
                Scalability::GetQualityLevels().GetSingleQualityLevel(),GEngine->GetMaxFPS());
            if(Tier<7) SetTier(Tier+1);
            else
            {
                UE_LOG(LogTemp,Display,TEXT("BURGER_OK"));
                FPlatformMisc::RequestExit(false);
            }
        }
    }
    PreviousFrame=Time;
}
