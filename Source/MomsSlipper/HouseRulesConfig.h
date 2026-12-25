#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"
#include "HouseRulesConfig.generated.h"

/** The house rules one click sets. Custom is anything the host has put together by hand. */
enum class EHouseRulesPreset : uint8
{
    Standard, PinballChancla, TurboToddlers, LightsOutHorror, GassyAnarchy, Custom
};

/** Each thing the host may change, in the order of the lobby's list. */
enum class EHouseRule : uint8
{
    RoundTime, MomSpeed, KidSpeed, Ricochets, SlipperSpeed, Cooldowns, LightsOut, SugarOverload, HardcoreKids, Count
};

namespace HouseRulesTuning
{
    inline constexpr int32 PresetCount = static_cast<int32>(EHouseRulesPreset::Custom);
    inline constexpr int32 RuleCount = static_cast<int32>(EHouseRule::Count);

    inline constexpr int32 RoundSeconds[] = {90, 120, 180, 240, 300};
    inline constexpr float Cooldowns[] = {0.25f, 0.5f, 1.f, 1.5f};
    inline constexpr int32 StepsPerUnit = 20;
    inline constexpr float MinSpeed = 0.8f, MaxMomSpeed = 1.5f, MaxKidSpeed = 1.6f;
    inline constexpr float MinSlipperSpeed = 0.75f, MaxSlipperSpeed = 1.75f;
    inline constexpr int32 MaxRicochets = 10;

    /** A slipper that may bounce ten times is all rubber: it has to keep its speed for that long. */
    inline constexpr float RubberBounciness = 0.93f, RubberFriction = 0.03f;
    /** How much longer it may stay in the air for every bounce over the usual. */
    inline constexpr float FlightPerRicochet = 0.1f;
    inline constexpr int32 SugarFactor = 2;
    inline constexpr int32 HardcoreCues = 2;
}

/**
 * The house rules: what the host may change about a round, and what every machine plays by. It lives on AHouseGameState,
 * travels as one piece and only ever holds values from the lists above, so nobody can be playing by half of a change.
 */
USTRUCT(BlueprintType)
struct FHouseRulesConfig
{
    GENERATED_BODY()

    /** The hunt. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    int32 RoundSeconds = 180;

    /** Tattletales count as Mom. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    float MomSpeedScale = 1.f;

    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    float KidSpeedScale = 1.f;

    /** How often a slipper bounces before it gives up. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    int32 SlipperRicochets = HouseSlipperTuning::MaxTotalBounces;

    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    float SlipperFlightSpeedScale = 1.f;

    /** Fart, dodge roll, cry and the slipper's way back. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    float CooldownScale = 1.f;

    /** The lights stay off from the moment the kids are let loose. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    bool bLightsOut = false;

    /** Twice the candy, and half the crash. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    bool bSugarOverload = false;

    /** Longer tunes on the playpen's lock. */
    UPROPERTY(BlueprintReadOnly, Category = "Rules")
    bool bHardcoreKids = false;

    /** Moves every value to the nearest one there is. */
    void Clamp();
    /** The next value of one rule, up or down. Whatever is on or off just turns. */
    void Step(EHouseRule Rule, int32 Direction);

    static const FHouseRulesConfig& GetPreset(EHouseRulesPreset Preset);
    static const TCHAR* GetPresetName(EHouseRulesPreset Preset);
    /** Which preset this is, whoever put it together and however. */
    EHouseRulesPreset FindPreset() const;
    bool IsStandard() const { return FindPreset() == EHouseRulesPreset::Standard; }
    bool IsChanged(EHouseRule Rule) const;
    int32 CountChanges() const;

    /**
     * Whether a feat under these rules is worth as much as one under the usual ones. Anything that makes it easier for
     * that side, or could, says no.
     */
    bool IsStandardOrHarderForMom() const;
    bool IsStandardOrHarderForKids() const;

    static const TCHAR* GetRuleName(EHouseRule Rule);
    /** The value alone, as the lobby lists it: "1.45x", "2:00", "ON". */
    FString DescribeValue(EHouseRule Rule) const;
    /** The value and what it is, for a line that stands alone: "10x Ricochets". */
    FString DescribeRule(EHouseRule Rule) const;
    /** The first Most changes in a row, and how many more there are: "10x Ricochets · 1.40x Slipper · +1". */
    FString DescribeChanges(int32 Most = HouseRulesTuning::RuleCount) const;
    /** The button in the lobby: "HOUSE RULES: STANDARD". */
    FString DescribeButton() const;
    /** One line that says what is different this time, or nothing at all: "PINBALL CHANCLA · 10x Ricochets". */
    FString DescribeTag() const;

    /** A bank shot can still hit, and the last bounce of several only makes noise. */
    int32 GetLethalRicochets() const { return SlipperRicochets > 1 ? SlipperRicochets - 1 : SlipperRicochets; }
    float GetSlipperBounciness(float Usual) const;
    float GetSlipperFriction(float Usual) const;
    float GetFlightLimit(float Usual) const;
    float GetSugarCrashMultiplier() const { return bSugarOverload ? 0.5f * (1.f + HouseSlapstickTuning::SugarCrashMultiplier) : HouseSlapstickTuning::SugarCrashMultiplier; }
    int32 ScaleCandy(const int32 Usual) const { return bSugarOverload ? Usual * HouseRulesTuning::SugarFactor : Usual; }
    int32 GetExtraCues() const { return bHardcoreKids ? HouseRulesTuning::HardcoreCues : 0; }

    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess);
    bool operator==(const FHouseRulesConfig& Other) const = default;

private:
    /** 0 for a slipper that bounces as usual or less, 1 for the most it can. */
    float GetRubber() const;
};

template<>
struct TStructOpsTypeTraits<FHouseRulesConfig> : TStructOpsTypeTraitsBase2<FHouseRulesConfig>
{
    enum
    {
        WithNetSerializer = true,
        WithIdenticalViaEquality = true
    };
};

namespace HouseRules
{
    /** What this world plays by: the usual rules where there is no game to ask. */
    const FHouseRulesConfig& Get(const UWorld* World);
}
