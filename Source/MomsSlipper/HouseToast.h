#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HouseHudPaint.h"
#include "HouseToast.generated.h"

class SHouseCornerToast;
class USoundBase;

struct FHouseToast
{
    FString Heading;
    FString Title;
    FString Line;
    EHouseIcon Icon = EHouseIcon::Alert;
    FLinearColor Color = HouseHud::Coral;
};

/**
 * Small cards that slide into the top right corner, one after another, on every screen: the home screen, the lobby,
 * a match and in between. They outlive map loads.
 */
UCLASS()
class UHouseToastSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UHouseToastSubsystem();

    static UHouseToastSubsystem* Get(const UObject* WorldContext);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    void Show(const FHouseToast& Toast);
    /** A problem the player should know about, such as a lobby that filled up, with a soft chime. */
    void ShowNotice(const FString& Title, const FString& Line = FString());
#if WITH_DEV_AUTOMATION_TESTS
    /** Every card asked for since the game started, shown or still waiting. */
    const TArray<FHouseToast>& GetHistory() const { return History; }
#endif

private:
    /** A map load empties the viewport; a card shown just before it, such as why a connection dropped, carries on after. */
    void Reattach(UWorld* World);

    UPROPERTY()
    TObjectPtr<USoundBase> NoticeSound;

    TSharedPtr<SHouseCornerToast> Widget;
#if WITH_DEV_AUTOMATION_TESTS
    TArray<FHouseToast> History;
#endif
};
