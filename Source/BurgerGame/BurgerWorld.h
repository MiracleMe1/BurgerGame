#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "BurgerRules.h"
#include "BurgerWorld.generated.h"

class UInputMappingContext;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UTextRenderComponent;
struct FInputActionValue;
using FBatch = UInstancedStaticMeshComponent;
UENUM()
enum class EStation : uint8 { None, Grill, Supply, Stack, Stock, Sell, Shop, ColdDoor, HeatDial };
enum class EPanel { Play, Shop, Pause, Settings, Won };

UCLASS()
class ABurgerCook : public ACharacter
{
    GENERATED_BODY()
public:
    ABurgerCook();
    UPROPERTY() TObjectPtr<UCameraComponent> Eye;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Grip;
    void Pose(double Phase,int Width);
};

// Pivot is the centre of the work surface. Move/rotate the actor, not its collision mesh.
UCLASS()
class ABurgerFixture : public AActor
{
    GENERATED_BODY()
public:
    ABurgerFixture();
    UPROPERTY(VisibleAnywhere,Category="Kitchen") EStation StationType=EStation::None;
    UPROPERTY(VisibleAnywhere,Category="Kitchen") TObjectPtr<UStaticMeshComponent> Counter;
    UPROPERTY(VisibleAnywhere,Category="Kitchen") TObjectPtr<UTextRenderComponent> Label;
};

UCLASS()
class ABurgerRoom : public AActor
{
    GENERATED_BODY()
public:
    ABurgerRoom();
    bool Build();
    UPROPERTY(EditInstanceOnly,Category="Kitchen") TArray<TObjectPtr<ABurgerFixture>> Fixtures;
    UPROPERTY(EditInstanceOnly,Category="Kitchen") TArray<TObjectPtr<UStaticMesh>> AssemblyIngredients;
    UPROPERTY(EditInstanceOnly,Category="Kitchen") TObjectPtr<class ATextRenderActor> OrderSign;
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable,Category="Kitchen")
    bool BakeKitchen();
    UFUNCTION(BlueprintCallable,Category="Kitchen")
    static bool CreateLayouts();
#endif
    FBatch* MachineLights[3]={};
    bool Stacking=false;
    void Produce(const Burger::FRun& Run);
    void Stock(int N,FVector Origin,int Across,int Depth);
    FBatch* Layers[5]={};
    FBatch* Stack[5]={};
    FBatch* Trays[Burger::LayerCount]={};
    FBatch* Guide=nullptr;
    TMap<UPrimitiveComponent*,int> TrayIndices;
    UTextRenderComponent* Board=nullptr;
    int LastSold=-1;
    void Draw(const Burger::FGrill& Grid,const Burger::FTuning& Tune,FVector2D Aim);
    EStation Trace(APlayerController* PC,float Reach,const Burger::FGrill& Grid,FVector2D& Aim,int& Tray) const;
    UStaticMeshComponent* Box(FVector P,FVector Size,uint32 Tint,EStation Kind=EStation::None);
    FBatch* Group(uint32 Tint,bool Square=false,USceneComponent* Anchor=nullptr,UStaticMesh* Model=nullptr);
    TMap<UPrimitiveComponent*,EStation> Stations;
    ABurgerFixture* Grill=nullptr;
    ABurgerFixture* ColdRoom=nullptr;
    UStaticMeshComponent* Doors[2]={};
    double DoorTravel=0, DoorUntil=0;
    bool DoorOpen=false, Visited=false;
    bool BuildColdRoom();
    void OpenColdRoom(double Now);
    void UpdateColdRoom(FVector Player,double Now,double Delta);
    bool InsideColdRoom(FVector Player) const;
    TArray<FBatch*> Heat;
    FBatch* DialGrip=nullptr;
    FBatch* DialIndex=nullptr;
    FBatch* CarryPlate=nullptr;
    FBatch* CarryLayers[Burger::LayerCount]={};
    int LastPower=-1;
    void CreatePass(ABurgerFixture* Pass);
    void UpdateTray(ABurgerCook* Cook,bool Visible);
    FBatch* Crust=nullptr;
    FBatch* Juices=nullptr;
    FBatch* PressPlate=nullptr;
    FBatch* TimerTrack=nullptr;
    FBatch* TimerZone=nullptr;
    FBatch* TimerHand=nullptr;
    FBatch* Tiles=nullptr;
    FBatch* Marks=nullptr;
    int LastSide=0;
    int Indices[64]={};
    Burger::EHeat Last[64]={};
    TArray<int> Previous;
};

UCLASS()
class ABurgerMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABurgerMode();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    UPROPERTY() TObjectPtr<ABurgerRoom> Room;
    Burger::FRun Run;
    bool Perf=false, Bench=false;
    int Tier=0, Logical=0;
    double Born=0, PreviousFrame=0, BuildMs=0, GameMs=0, DrawMs=0, GpuMs=0, Calls=0;
    TArray<double> Frames;
    TArray<FTransform> Flips;
    FBatch* TestBatch=nullptr;
    UPROPERTY() TObjectPtr<class ACameraActor> Overview;
    void SetTier(int Number);
    void Sample();
    int Instances() const;
    FString Summary() const;
    int Shot=0;
    double ActionAt=0;
    void Smoke();
};

UCLASS()
class ABurgerPilot : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void PlayerTick(float Delta) override;
    void Press(const FInputActionValue& Value,int Key);
    void Release(int Key);
    void Menu(EPanel Next);
    static constexpr int MinSensitivity=10, DefaultSensitivity=100, MaxSensitivity=300;
    int GetSensitivityPercent() const { return SensitivityPercent; }
    void SetSensitivityPercent(int Percent);
    void LoadSensitivity(const FString& Filename=FString());
    void SaveSensitivity();
    void Use();
    void Swing();
    void FocusTarget();
    FString Prompt() const;
    UPROPERTY() TObjectPtr<class UBurgerHUD> View;
    UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY() TObjectPtr<ABurgerMode> Mode;
    EPanel Panel=EPanel::Play;
    EStation Target=EStation::None;
    FVector2D Aim{-1,-1};
    int Tray=INDEX_NONE;
    double SwingAt=-1;
    bool Sprinting=false;
    double DashUntil=0, DashReady=0;
    void SetPower(int Delta);
    FString Notice;
    double NoticeUntil=0, LastTone=-1;
    UPROPERTY() TObjectPtr<class UAudioComponent> Speaker;
    UPROPERTY() TObjectPtr<class USoundWaveProcedural> Synth;
    void Feedback(const FString& Message,int Sound);
private:
    FString SensitivityIni;
    int SensitivityPercent=DefaultSensitivity;
    int SavedSensitivityPercent=DefaultSensitivity;
};
