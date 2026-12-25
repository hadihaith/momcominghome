#pragma once

#include "HouseChaosEvents.h"
#include "HouseMatchRules.h"
#include "HouseCookieHeist.generated.h"

class UAudioComponent;
class UCapsuleComponent;

/**
 * A giant cookie jar. It comes out of the oven too hot to touch; once cool, a kid empties it by holding E, with
 * crunching loud enough to bring Mom. Letting go, wandering off or being bonked starts it over.
 */
UCLASS()
class AHouseCookieJar : public AHouseHeldPickup
{
    GENERATED_BODY()

public:
    AHouseCookieJar();

    /** Level markers (Scripts/place_mischief.py). */
    static inline const FName PointTag = FName(TEXT("CookieJar"));

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual bool IsAvailable() const override { return !bStolen && IsCool() && Super::IsAvailable(); }
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Steal"); }
    virtual bool ShowsWaypoint() const override { return false; }
    virtual float GetHoldSeconds() const override { return HouseHeistTuning::HeistSeconds; }

    /** The jar this kid has both hands in, on any machine. */
    static AHouseCookieJar* FindRobbedBy(const AHouseHider& Kid) { return Cast<AHouseCookieJar>(FindHeldBy(Kid)); }

    /** Server: when the cookies can be touched. */
    void SetCoolAt(double ServerTime);
    bool IsCool() const;
    bool IsStolen() const { return bStolen; }
    /** Seconds until it has cooled, or a negative number while Mom is still away. */
    float GetHeatRemaining() const;

protected:
    virtual void BuildLook() override;
    virtual void FinishHold(AHouseHider& Kid) override;

private:
    UFUNCTION()
    void OnRep_Stolen();

    UPROPERTY(Replicated)
    double CoolAt = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_Stolen)
    bool bStolen = false;

    UPROPERTY(Replicated)
    double StolenAt = -100.0;

    /** Solid, so nobody stands inside it. Sight goes over it. */
    UPROPERTY(VisibleAnywhere, Category = "Heist")
    TObjectPtr<UCapsuleComponent> Solid;

    UPROPERTY(VisibleAnywhere, Category = "Heist")
    TObjectPtr<USceneComponent> Jar;

    UPROPERTY(VisibleAnywhere, Category = "Heist")
    TObjectPtr<USceneComponent> Lid;

    UPROPERTY(VisibleAnywhere, Category = "Heist")
    TObjectPtr<USceneComponent> Cookies;

    UPROPERTY(VisibleAnywhere, Category = "Heist")
    TObjectPtr<UPointLightComponent> Glow;

    /** Puffs of steam while it is hot, crumbs while it is being robbed. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Steam;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Crumbs;

    UPROPERTY()
    TObjectPtr<USoundBase> CrunchSound;

    UPROPERTY()
    TObjectPtr<USoundBase> EmptySound;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Crunch;
};

/** Kids win the moment the last jar is empty. The clock is on Mom's side. */
UCLASS()
class UHouseCookieHeistRules : public UHouseMatchRules
{
    GENERATED_BODY()

public:
    virtual void BeginRound() override;
    virtual void BeginHunt() override;
    virtual void EndRound() override;
    virtual FHouseVerdict Judge(EHouseEnding Ending) const override;
    virtual void AddAwards(TConstArrayView<const AHousePlayerState*> Players, bool bMomWon, TArray<FHouseAward>& Awards) const override;

    void OnJarEmptied(AHouseHider& Kid, const FVector& Where);
};
