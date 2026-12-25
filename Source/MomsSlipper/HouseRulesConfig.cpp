#include "HouseRulesConfig.h"
#include "Engine/World.h"
#include "HouseGameState.h"

namespace HouseRulesInternal
{
    using namespace HouseRulesTuning;

    struct FPresetInfo
    {
        const TCHAR* Name;
        /** What there is to say about it in a few words. */
        EHouseRule Headline;
        FHouseRulesConfig Rules;
    };

    TArray<FPresetInfo> MakePresets()
    {
        FHouseRulesConfig Pinball;
        Pinball.SlipperRicochets = MaxRicochets;
        Pinball.SlipperFlightSpeedScale = 1.4f;
        Pinball.CooldownScale = 0.5f;
        FHouseRulesConfig Turbo;
        Turbo.KidSpeedScale = 1.45f;
        Turbo.MomSpeedScale = 1.3f;
        Turbo.bSugarOverload = true;
        Turbo.RoundSeconds = 120;
        FHouseRulesConfig Horror;
        Horror.bLightsOut = true;
        Horror.KidSpeedScale = Horror.MomSpeedScale = 0.9f;
        FHouseRulesConfig Gassy;
        Gassy.CooldownScale = 0.25f;
        Gassy.bSugarOverload = true;
        return {
            {TEXT("STANDARD HOUSE"), EHouseRule::Count, FHouseRulesConfig()},
            {TEXT("PINBALL CHANCLA"), EHouseRule::Ricochets, Pinball},
            {TEXT("TURBO TODDLERS"), EHouseRule::KidSpeed, Turbo},
            {TEXT("LIGHTS-OUT HORROR"), EHouseRule::LightsOut, Horror},
            {TEXT("GASSY ANARCHY"), EHouseRule::Cooldowns, Gassy}};
    }

    const TArray<FPresetInfo>& GetPresets()
    {
        static const TArray<FPresetInfo> Presets = MakePresets();
        return Presets;
    }

    template<typename T, int32 Num>
    int32 FindNearest(const T (&Values)[Num], const T Value)
    {
        int32 Best = 0;
        for (int32 Index = 1; Index < Num; ++Index)
        {
            if (FMath::Abs(Values[Index] - Value) < FMath::Abs(Values[Best] - Value)) { Best = Index; }
        }
        return Best;
    }

    /** Scales are whole twentieths, which come to the very same number on every machine. */
    int32 ToSteps(const float Scale) { return FMath::RoundToInt32(Scale * StepsPerUnit); }
    float FromSteps(const int32 Steps) { return static_cast<float>(Steps) / StepsPerUnit; }
    float Snap(const float Scale, const float Min, const float Max) { return FromSteps(ToSteps(FMath::IsFinite(Scale) ? FMath::Clamp(Scale, Min, Max) : 1.f)); }

    /** Whether a value is no more help to somebody than the usual one. */
    bool IsNoHelp(const float Value, const float Usual, const bool bMoreHelps) { return bMoreHelps ? Value <= Usual : Value >= Usual; }
}

const FHouseRulesConfig& HouseRules::Get(const UWorld* World)
{
    static const FHouseRulesConfig Usual;
    const AHouseGameState* Game = World ? World->GetGameState<AHouseGameState>() : nullptr;
    return Game ? Game->GetHouseRules() : Usual;
}

void FHouseRulesConfig::Clamp()
{
    using namespace HouseRulesInternal;
    RoundSeconds = HouseRulesTuning::RoundSeconds[FindNearest(HouseRulesTuning::RoundSeconds, FMath::Clamp(RoundSeconds, 0, 3600))];
    MomSpeedScale = Snap(MomSpeedScale, MinSpeed, MaxMomSpeed);
    KidSpeedScale = Snap(KidSpeedScale, MinSpeed, MaxKidSpeed);
    SlipperRicochets = FMath::Clamp(SlipperRicochets, 0, MaxRicochets);
    SlipperFlightSpeedScale = Snap(SlipperFlightSpeedScale, MinSlipperSpeed, MaxSlipperSpeed);
    CooldownScale = Cooldowns[FindNearest(Cooldowns, FMath::IsFinite(CooldownScale) ? CooldownScale : 1.f)];
}

void FHouseRulesConfig::Step(const EHouseRule Rule, const int32 Direction)
{
    using namespace HouseRulesInternal;
    const int32 Way = FMath::Sign(Direction);
    const auto Along = [Way]<typename T, int32 Num>(const T (&Values)[Num], const T Value) { return Values[FMath::Clamp(FindNearest(Values, Value) + Way, 0, Num - 1)]; };
    switch (Rule)
    {
    case EHouseRule::RoundTime: RoundSeconds = Along(HouseRulesTuning::RoundSeconds, RoundSeconds); break;
    case EHouseRule::MomSpeed: MomSpeedScale = FromSteps(ToSteps(MomSpeedScale) + Way); break;
    case EHouseRule::KidSpeed: KidSpeedScale = FromSteps(ToSteps(KidSpeedScale) + Way); break;
    case EHouseRule::Ricochets: SlipperRicochets += Way; break;
    case EHouseRule::SlipperSpeed: SlipperFlightSpeedScale = FromSteps(ToSteps(SlipperFlightSpeedScale) + Way); break;
    case EHouseRule::Cooldowns: CooldownScale = Along(Cooldowns, CooldownScale); break;
    case EHouseRule::LightsOut: bLightsOut = !bLightsOut; break;
    case EHouseRule::SugarOverload: bSugarOverload = !bSugarOverload; break;
    case EHouseRule::HardcoreKids: bHardcoreKids = !bHardcoreKids; break;
    default: break;
    }
    Clamp();
}

const FHouseRulesConfig& FHouseRulesConfig::GetPreset(const EHouseRulesPreset Preset)
{
    const TArray<HouseRulesInternal::FPresetInfo>& Presets = HouseRulesInternal::GetPresets();
    const int32 Index = static_cast<int32>(Preset);
    return Presets[Presets.IsValidIndex(Index) ? Index : 0].Rules;
}

const TCHAR* FHouseRulesConfig::GetPresetName(const EHouseRulesPreset Preset)
{
    const TArray<HouseRulesInternal::FPresetInfo>& Presets = HouseRulesInternal::GetPresets();
    const int32 Index = static_cast<int32>(Preset);
    return Presets.IsValidIndex(Index) ? Presets[Index].Name : TEXT("CUSTOM RULES");
}

EHouseRulesPreset FHouseRulesConfig::FindPreset() const
{
    const int32 Index = HouseRulesInternal::GetPresets().IndexOfByPredicate([this](const HouseRulesInternal::FPresetInfo& Each) { return Each.Rules == *this; });
    return Index == INDEX_NONE ? EHouseRulesPreset::Custom : static_cast<EHouseRulesPreset>(Index);
}

bool FHouseRulesConfig::IsChanged(const EHouseRule Rule) const
{
    const FHouseRulesConfig Usual;
    switch (Rule)
    {
    case EHouseRule::RoundTime: return RoundSeconds != Usual.RoundSeconds;
    case EHouseRule::MomSpeed: return MomSpeedScale != Usual.MomSpeedScale;
    case EHouseRule::KidSpeed: return KidSpeedScale != Usual.KidSpeedScale;
    case EHouseRule::Ricochets: return SlipperRicochets != Usual.SlipperRicochets;
    case EHouseRule::SlipperSpeed: return SlipperFlightSpeedScale != Usual.SlipperFlightSpeedScale;
    case EHouseRule::Cooldowns: return CooldownScale != Usual.CooldownScale;
    case EHouseRule::LightsOut: return bLightsOut;
    case EHouseRule::SugarOverload: return bSugarOverload;
    case EHouseRule::HardcoreKids: return bHardcoreKids;
    default: return false;
    }
}

int32 FHouseRulesConfig::CountChanges() const
{
    int32 Count = 0;
    for (int32 Index = 0; Index < HouseRulesTuning::RuleCount; ++Index) { Count += IsChanged(static_cast<EHouseRule>(Index)) ? 1 : 0; }
    return Count;
}

bool FHouseRulesConfig::IsStandardOrHarderForMom() const
{
    using namespace HouseRulesInternal;
    const FHouseRulesConfig Usual;
    // A longer clock gives her more time, and a shorter one brings Bedtime Overdrive into the first minute and a half. Cooldowns are hers
    // and theirs at once, so neither way is clearly harder. Sugar and the dark only ever help the kids.
    return RoundSeconds == Usual.RoundSeconds && IsNoHelp(MomSpeedScale, Usual.MomSpeedScale, true) && IsNoHelp(KidSpeedScale, Usual.KidSpeedScale, false) &&
        IsNoHelp(SlipperRicochets, Usual.SlipperRicochets, true) && IsNoHelp(SlipperFlightSpeedScale, Usual.SlipperFlightSpeedScale, true) &&
        CooldownScale == Usual.CooldownScale && !bHardcoreKids;
}

bool FHouseRulesConfig::IsStandardOrHarderForKids() const
{
    using namespace HouseRulesInternal;
    const FHouseRulesConfig Usual;
    return IsNoHelp(RoundSeconds, Usual.RoundSeconds, false) && IsNoHelp(MomSpeedScale, Usual.MomSpeedScale, false) && IsNoHelp(KidSpeedScale, Usual.KidSpeedScale, true) &&
        IsNoHelp(SlipperRicochets, Usual.SlipperRicochets, false) && IsNoHelp(SlipperFlightSpeedScale, Usual.SlipperFlightSpeedScale, false) &&
        CooldownScale == Usual.CooldownScale && !bLightsOut && !bSugarOverload;
}

const TCHAR* FHouseRulesConfig::GetRuleName(const EHouseRule Rule)
{
    static const TCHAR* const Names[] = {TEXT("Round time"), TEXT("Mom speed"), TEXT("Kid speed"), TEXT("Ricochets"), TEXT("Slipper speed"),
        TEXT("Cooldowns"), TEXT("Lights out"), TEXT("Sugar overload"), TEXT("Hardcore kids")};
    static_assert(UE_ARRAY_COUNT(Names) == HouseRulesTuning::RuleCount);
    return Names[FMath::Clamp(static_cast<int32>(Rule), 0, HouseRulesTuning::RuleCount - 1)];
}

FString FHouseRulesConfig::DescribeValue(const EHouseRule Rule) const
{
    const auto Times = [](const float Scale) { return FString::Printf(TEXT("%.2fx"), Scale); };
    const auto Switch = [](const bool bOn) { return FString(bOn ? TEXT("ON") : TEXT("OFF")); };
    switch (Rule)
    {
    case EHouseRule::RoundTime: return FString::Printf(TEXT("%d:%02d"), RoundSeconds / 60, RoundSeconds % 60);
    case EHouseRule::MomSpeed: return Times(MomSpeedScale);
    case EHouseRule::KidSpeed: return Times(KidSpeedScale);
    case EHouseRule::Ricochets: return FString::FromInt(SlipperRicochets);
    case EHouseRule::SlipperSpeed: return Times(SlipperFlightSpeedScale);
    case EHouseRule::Cooldowns: return Times(CooldownScale);
    case EHouseRule::LightsOut: return Switch(bLightsOut);
    case EHouseRule::SugarOverload: return Switch(bSugarOverload);
    case EHouseRule::HardcoreKids: return Switch(bHardcoreKids);
    default: return FString();
    }
}

FString FHouseRulesConfig::DescribeRule(const EHouseRule Rule) const
{
    switch (Rule)
    {
    case EHouseRule::RoundTime: return DescribeValue(Rule) + TEXT(" Rounds");
    case EHouseRule::MomSpeed: return DescribeValue(Rule) + TEXT(" Mom");
    case EHouseRule::KidSpeed: return DescribeValue(Rule) + TEXT(" Kids");
    case EHouseRule::Ricochets: return DescribeValue(Rule) + TEXT("x Ricochets");
    case EHouseRule::SlipperSpeed: return DescribeValue(Rule) + TEXT(" Slipper");
    case EHouseRule::Cooldowns: return DescribeValue(Rule) + TEXT(" Cooldowns");
    case EHouseRule::LightsOut: return TEXT("Permanent Blackout");
    case EHouseRule::SugarOverload: return TEXT("Sugar Overload");
    case EHouseRule::HardcoreKids: return TEXT("Hardcore Kids");
    default: return FString();
    }
}

FString FHouseRulesConfig::DescribeChanges(const int32 Most) const
{
    TArray<FString> Said;
    for (int32 Index = 0; Index < HouseRulesTuning::RuleCount && Said.Num() < Most; ++Index)
    {
        if (IsChanged(static_cast<EHouseRule>(Index))) { Said.Add(DescribeRule(static_cast<EHouseRule>(Index))); }
    }
    const int32 More = CountChanges() - Said.Num();
    return FString::Join(Said, TEXT(" · ")) + (More > 0 ? FString::Printf(TEXT(" · +%d"), More) : FString());
}

FString FHouseRulesConfig::DescribeButton() const
{
    switch (const EHouseRulesPreset Preset = FindPreset())
    {
    case EHouseRulesPreset::Standard: return TEXT("HOUSE RULES: STANDARD");
    case EHouseRulesPreset::Custom: return FString::Printf(TEXT("HOUSE RULES: CUSTOM (%d)"), CountChanges());
    default: return FString(TEXT("PRESET: ")) + GetPresetName(Preset);
    }
}

FString FHouseRulesConfig::DescribeTag() const
{
    const EHouseRulesPreset Preset = FindPreset();
    if (Preset == EHouseRulesPreset::Standard)
    {
        return FString();
    }
    const FString Start = FString(GetPresetName(Preset)) + TEXT(" · ");
    return Start + (Preset == EHouseRulesPreset::Custom ? DescribeChanges(2) : DescribeRule(HouseRulesInternal::GetPresets()[static_cast<int32>(Preset)].Headline));
}

float FHouseRulesConfig::GetRubber() const
{
    constexpr float Usual = HouseSlipperTuning::MaxTotalBounces;
    return FMath::Clamp((SlipperRicochets - Usual) / (HouseRulesTuning::MaxRicochets - Usual), 0.f, 1.f);
}

float FHouseRulesConfig::GetSlipperBounciness(const float Usual) const { return FMath::Lerp(Usual, HouseRulesTuning::RubberBounciness, GetRubber()); }

float FHouseRulesConfig::GetSlipperFriction(const float Usual) const { return FMath::Lerp(Usual, HouseRulesTuning::RubberFriction, GetRubber()); }

float FHouseRulesConfig::GetFlightLimit(const float Usual) const
{
    const int32 Extra = FMath::Max(0, SlipperRicochets - HouseSlipperTuning::MaxTotalBounces);
    return Usual * (1.f + HouseRulesTuning::FlightPerRicochet * Extra) / FMath::Min(1.f, SlipperFlightSpeedScale);
}

bool FHouseRulesConfig::NetSerialize(FArchive& Ar, UPackageMap*, bool& bOutSuccess)
{
    using namespace HouseRulesInternal;
    // Every value goes as its place in a list, so nothing else can ever come out at the other end.
    const auto Exchange = [&Ar](const int32 Place, const int32 Count)
    {
        uint32 Value = static_cast<uint32>(FMath::Clamp(Place, 0, Count - 1));
        Ar.SerializeInt(Value, static_cast<uint32>(Count));
        return FMath::Min(static_cast<int32>(Value), Count - 1);
    };
    const auto ExchangeScale = [&Exchange](float& Scale, const float Max) { Scale = FromSteps(Exchange(ToSteps(Scale), ToSteps(Max) + 1)); };
    const auto ExchangeSwitch = [&Exchange](bool& bOn) { bOn = Exchange(bOn ? 1 : 0, 2) == 1; };
    RoundSeconds = HouseRulesTuning::RoundSeconds[Exchange(FindNearest(HouseRulesTuning::RoundSeconds, RoundSeconds), UE_ARRAY_COUNT(HouseRulesTuning::RoundSeconds))];
    ExchangeScale(MomSpeedScale, MaxMomSpeed);
    ExchangeScale(KidSpeedScale, MaxKidSpeed);
    SlipperRicochets = Exchange(SlipperRicochets, MaxRicochets + 1);
    ExchangeScale(SlipperFlightSpeedScale, MaxSlipperSpeed);
    CooldownScale = Cooldowns[Exchange(FindNearest(Cooldowns, CooldownScale), UE_ARRAY_COUNT(Cooldowns))];
    ExchangeSwitch(bLightsOut);
    ExchangeSwitch(bSugarOverload);
    ExchangeSwitch(bHardcoreKids);
    Clamp();
    bOutSuccess = !Ar.IsError();
    return true;
}
