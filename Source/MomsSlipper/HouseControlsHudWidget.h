#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "HouseBindings.h"
#include "Widgets/SCompoundWidget.h"

class AHouseAppliance;
class AHouseEventPhone;
class AHouseFixture;
class AHouseHider;
class AHouseHUD;
class AHouseProp;
class AHouseSeeker;
class AHouseSpot;
class APawn;
class SBorder;
class SHouseCapturedPill;
class SWidget;

/**
 * The keys: a strip along the bottom with everything the player can do, for as long as they can do it, and one prompt on
 * the thing in front of them.
 */
class SHouseControlsHudWidget final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseControlsHudWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    /** How long a reminder stays, like how to get out of a hiding spot. */
    static constexpr float HintSeconds = 3.f;

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
    /** Everything but the placing of the prompt. */
    void Refresh(float DeltaSeconds);

    /** From the bottom of the safe frame to the top of whatever is showing. */
    float GetBottomUsed() const;
    bool IsStripShowing() const { return StripShow > 0.f; }
    /** Keys on screen, those still fading away included. */
    int32 CountKeys() const;
    /** "E Hide", or nothing. */
    FString GetPrompt() const;

private:
    enum class EAbility : uint8
    {
        Cry, Slipper, Interact, Cam, Monitor, Jump, Crouch, Roll, Faint, Yeet, Lego, Fart, Voice, Count
    };
    static constexpr int32 AbilityCount = static_cast<int32>(EAbility::Count);

    struct FAbilityState
    {
        /** Belongs in this player's strip. */
        bool bListed = false;
        /** Just became possible: lit up for a moment. */
        bool bNews = false;
        bool bUsable = true;
        bool bLit = false;
        float Seconds = 0.f;
        float Ratio = 0.f;
    };
    struct FAbility
    {
        FAbilityState Now;
        TSharedPtr<SWidget> Tile;
        EHouseAction Action = EHouseAction::Interact;
        bool bWasNews = false;
        bool bDown = false;
        float HintLeft = 0.f;
        float Show = 0.f;
    };
    struct FPrompt
    {
        EHouseAction Action = EHouseAction::Interact;
        /** One verb. Null for no prompt. */
        const TCHAR* Words = nullptr;
        /** Shown after the words when there are any. */
        int32 Seconds = 0;
        /** Where in the house it belongs; otherwise it sits low in the middle. */
        TOptional<FVector> Place;
        bool bUsable = true;
        bool bUrgent = false;
        /** Seconds left to answer, 1 to 0, or how much of a long press is done. */
        float Ratio = -1.f;
    };

    TSharedRef<SWidget> BuildPrompt();
    TSharedRef<SWidget> BuildTile(EAbility Ability, TAttribute<FText> Words);
    FAbilityState& Ability(const EAbility Which) { return Abilities[static_cast<int32>(Which)].Now; }
    void SetCooldown(EAbility Which, float Seconds, float Total);
    void ReadKid(AHouseHUD& HUD, AHouseHider& Kid, bool bLook, float DeltaSeconds);
    void ReadMom(const AHouseSeeker& Mom, bool bLook);
    /** Whichever of the two is nearer the middle of the view. */
    bool IsFirstInView(const APlayerController& Player, const FVector& First, const FVector& Second) const;
    static void Reveal(SWidget& Part, float Show);
    void WritePrompt();
    void PlacePrompt(const FVector2f& Size, float DeltaSeconds);

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    FAbility Abilities[AbilityCount];
    FPrompt Prompt;
    /** What the prompt said last, kept while it fades. */
    FPrompt Shown;
    FText PromptText;
    /** What LMB does for a kid right now. */
    FText CryWord;
    TSharedPtr<SWidget> PromptBox;
    TSharedPtr<SBorder> Strip;
    TSharedPtr<SHouseCapturedPill> CapturedPill;
    FText FaintWord;
    FText CamWord;
    /** What the interact key does wherever the player is standing. */
    FText InteractWord;
    FSlateRoundedBoxBrush PillBrush = FSlateRoundedBoxBrush(FLinearColor::White, 13.f);
    FSlateRoundedBoxBrush StripBrush = FSlateRoundedBoxBrush(FLinearColor::White, 15.f);
    FVector2f PromptAt = FVector2f::ZeroVector;
    float PromptShow = 0.f;
    float StripShow = 0.f;
    const TCHAR* Reminder = nullptr;
    float ReminderAge = 0.f;
    bool bCarried = false;
    bool bPromptDown = false;
    bool bPromptMoved = false;

    /** Looked for a few times a second, not every frame. */
    TWeakObjectPtr<APawn> LookedFor;
    float NextLook = 0.f;
    TWeakObjectPtr<AHouseProp> NearbyProp;
    TWeakObjectPtr<AHouseSpot> NearbySpot;
    TWeakObjectPtr<AActor> NearbyMischief;
    TWeakObjectPtr<AHouseProp> NearbyDisguise;
    TWeakObjectPtr<AHouseAppliance> NearbyNoise;
    TWeakObjectPtr<AHouseEventPhone> NearbyPhone;
    TWeakObjectPtr<AHouseFixture> NearbyFixture;
    /** A cam would hold where Mom looks. */
    bool bNearbyMount = false;
    bool bNearbyPlaypen = false;
    bool bNearbyDownedKid = false;
};
