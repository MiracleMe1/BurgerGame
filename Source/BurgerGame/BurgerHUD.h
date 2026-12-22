#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BurgerHUD.generated.h"

class ABurgerPilot;
class UTextBlock;
class UButton;
class USlider;

UCLASS()
class UBurgerHUD : public UUserWidget
{
    GENERATED_BODY()
public:
    static UBurgerHUD* CreateScreens(ABurgerPilot* P);
    void CloseScreens();
    void Refresh(ABurgerPilot* P);
    double NextStats=0;
    UButton* SettingsButton=nullptr;
    UUserWidget* SettingsBox=nullptr;
    USlider* SensitivitySlider=nullptr;

private:
    UPROPERTY(Transient) TArray<TObjectPtr<UUserWidget>> Panels;
    UPROPERTY(Transient) TObjectPtr<ABurgerPilot> Pilot;
    // Non-owning references into the live WidgetTrees, resolved once during setup.
    UTextBlock *Stats=nullptr,*Hint=nullptr,*Toast=nullptr,*Machine=nullptr,*Percent=nullptr;
    UTextBlock *ShopTitle=nullptr,*MenuNote=nullptr,*Result=nullptr;
    UWidget *Reticle=nullptr,*HintBox=nullptr,*OrderBox=nullptr;
    class UProgressBar* Order=nullptr;
    UWidget* QualityBox=nullptr;
    UTextBlock* QualityTitle=nullptr;
    UTextBlock* Technique=nullptr;
    UTextBlock* QualityValues[3]={};
    UProgressBar* Meters[4]={};
    void BuildQualityPanel();
    void RefreshQuality();
    TArray<UTextBlock*> Rows;
    bool BindScreens();
    void Buy(int Index);
    UFUNCTION() void OpenSettings();
    UFUNCTION() void BackToPause();
    UFUNCTION() void Resume();
    UFUNCTION() void Restart();
    UFUNCTION() void Quit();
    UFUNCTION() void ResetSensitivity();
    UFUNCTION() void ChangeSensitivity(float Value);
    UFUNCTION() void StoreSensitivity();
    UFUNCTION() void Buy0(){ Buy(0); }
    UFUNCTION() void Buy1(){ Buy(1); }
    UFUNCTION() void Buy2(){ Buy(2); }
    UFUNCTION() void Buy3(){ Buy(3); }
    UFUNCTION() void Buy4(){ Buy(4); }
    UFUNCTION() void Buy5(){ Buy(5); }
    UFUNCTION() void Buy6(){ Buy(6); }
    UFUNCTION() void Buy7(){ Buy(7); }
};
