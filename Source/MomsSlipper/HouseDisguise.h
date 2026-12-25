#pragma once

#include "Components/ActorComponent.h"
#include "HouseMatchRules.h"
#include "HouseDisguise.generated.h"

class AHouseHider;
class AHouseProp;
class UBoxComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

USTRUCT()
struct FHouseDisguise
{
    GENERATED_BODY()

    /** What the kid is pretending to be. Null while they are just a kid. */
    UPROPERTY()
    TObjectPtr<AHouseProp> Prop;

    UPROPERTY()
    bool bLocked = false;

    UPROPERTY()
    float LockedYaw = 0.f;
};

USTRUCT()
struct FHouseTaunt
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 Count = 0;

    /** Server time. */
    UPROPERTY()
    double At = -100.0;
};

/**
 * Toy Prop Hunt: turns a kid into a copy of something standing around the house. While it is on, the slipper has to hit
 * the copy rather than the kid-sized air around it, and every twenty seconds or so a squeak or a giggle slips out.
 */
UCLASS()
class UHouseDisguiseComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseDisguiseComponent();

    virtual void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    bool IsDisguised() const { return State.Prop != nullptr; }
    bool IsLocked() const { return State.bLocked; }
    const AHouseProp* GetProp() const { return State.Prop; }
    float GetCooldownRemaining() const;
    /** Until the next squeak slips out. Known on the server and on the kid's own machine. */
    float GetTauntRemaining() const;
    uint8 GetTauntCount() const { return Taunt.Count; }
    /** True for the part of a disguise that a slipper can hit. */
    bool IsShell(const UPrimitiveComponent* Component) const;

    /** This kid is on their feet, in the right mode, with their hands free. */
    bool CanDisguise() const;
    /** On the kid's own machine: the prop in the middle of their view, if it is near enough and can be copied. */
    AHouseProp* FindPropInView() const;

    /** The E key. False when it has nothing to do with disguises right now. */
    bool HandleInteract();
    /** The R key while disguised. */
    void RequestToggleLock();

    /** Server. */
    bool Become(AHouseProp* Prop);
    /** Server: back to being a kid, if they were anything else. */
    void Drop();
    /** Server. */
    void SetLocked(bool bLock);
    /** Server: the next automatic squeak is a full wait away. A fart counts, too. */
    void PutOffTaunt();

private:
    UFUNCTION(Server, Reliable)
    void ServerBecome(AHouseProp* Prop);

    UFUNCTION(Server, Reliable)
    void ServerDrop();

    UFUNCTION(Server, Reliable)
    void ServerToggleLock();

    UFUNCTION()
    void OnRep_State();
    void ApplyDisguise();

    UFUNCTION()
    void OnRep_Taunt();

    AHouseHider& GetKid() const;
    bool CanReach(const AHouseProp& Prop, float Slack) const;
    void BuildShell(const AHouseProp& Prop);
    void ClearShell();
    void MoveShell(float DeltaSeconds);

    UPROPERTY(ReplicatedUsing = OnRep_State)
    FHouseDisguise State;

    UPROPERTY(ReplicatedUsing = OnRep_Taunt)
    FHouseTaunt Taunt;

    UPROPERTY(Replicated)
    double ReadyAt = 0.0;

    UPROPERTY()
    TObjectPtr<USoundBase> ChangeSound;

    UPROPERTY()
    TObjectPtr<USoundBase> TauntSound;

    /** Stands on the floor under the kid and turns on its own. */
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Shell;

    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> HitBox;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Parts;

    /** What the shell is a copy of on this machine. */
    UPROPERTY(Transient)
    TObjectPtr<AHouseProp> ShownProp;

    /** The kid gets to see this coming; nobody else does. */
    UPROPERTY(Replicated)
    double NextTauntAt = 0.0;

    float ShellYaw = 0.f;
    float ShellAge = 0.f;
};

/** Classic rules; only the words and one prize are different. The disguises look after themselves. */
UCLASS()
class UHousePropHuntRules : public UHouseMatchRules
{
    GENERATED_BODY()

public:
    virtual void BeginHunt() override;
    virtual FHouseVerdict Judge(EHouseEnding Ending) const override;
    virtual void AddAwards(TConstArrayView<const AHousePlayerState*> Players, bool bMomWon, TArray<FHouseAward>& Awards) const override;
};
