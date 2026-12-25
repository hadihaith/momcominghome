#include "HouseRosterActions.h"
#include "Engine/World.h"
#include "HouseBots.h"
#include "HouseCharacter.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHudPaint.h"
#include "HouseKidColors.h"
#include "HouseModeration.h"
#include "HousePlayerState.h"
#include "HouseSocialSettings.h"
#include "HouseVoiceClips.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    /** A mint tick once they are ready, a faint ring until then. */
    class SReadyCheck final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SReadyCheck) {}
            SLATE_ATTRIBUTE(bool, Ready)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args) { Ready = Args._Ready; }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(22.0, 22.0); }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
            const int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            const FHouseHudPainter Face(Geometry, Elements, Layer, Style);
            const FVector2f Middle = Face.GetSize() * .5f;
            if (Ready.Get(false))
            {
                Face.Stroke(Middle + FVector2f(-6.f, 0.f), Middle + FVector2f(-1.5f, 5.f), 3.f, HouseMenu::Mint);
                Face.Stroke(Middle + FVector2f(-1.5f, 5.f), Middle + FVector2f(7.f, -5.f), 3.f, HouseMenu::Mint);
            }
            else
            {
                Face.Ring(Middle, 6.f, 1.6f, 1.f, HouseMenu::Muted.CopyWithNewOpacity(.55f));
            }
            return Face.GetTopLayer();
        }

    private:
        TAttribute<bool> Ready;
    };

    /** With Hide names on, everybody else goes by what they are. */
    FString GetShownName(const AHousePlayerState& Member, const bool bYou)
    {
        const FHouseSocialSettings& Social = FHouseSocialSettings::Get();
        return Social.HidesLobbyNames() && !bYou && Member.IsMom() ? FString(TEXT("Mom")) : Social.DisplayPlayerName(Member.GetPlayerName(), Member.ColorIndex, bYou);
    }
}

FText HouseRoster::FQuestion::GetQuestion() const
{
    const TCHAR* Words = Action == EAction::Ban ? TEXT("Ban %s?") : Action == EAction::Kick ? TEXT("Kick %s?") : TEXT("Vote %s out?");
    return FText::FromString(FString(Words).Replace(TEXT("%s"), *Name));
}

FText HouseRoster::FQuestion::GetConfirm() const
{
    return HouseMenu::Text(Action == EAction::Ban ? TEXT("Ban") : Action == EAction::Kick ? TEXT("Kick") : TEXT("Start vote"));
}

void HouseRoster::FQuestion::Run(AHouseController& Player) const
{
    if (Action == EAction::Vote) { Player.LobbyCallVote(PlayerId); }
    else if (Action != EAction::None) { Player.LobbyRemove(PlayerId, Action == EAction::Ban); }
}

void SHouseRosterList::Construct(const FArguments& Args)
{
    OwnerHUD = Args._OwnerHUD;
    Kit.HUD = OwnerHUD;
    OnAsk = Args._OnAsk;
    bLobby = Args._Lobby;
    ChildSlot[SAssignNew(Rows, SVerticalBox)];
}

AHouseController* SHouseRosterList::Controller() const
{
    return OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->PlayerOwner) : nullptr;
}

UHouseVoiceClips* SHouseRosterList::Clips() const
{
    return OwnerHUD.IsValid() ? UHouseVoiceClips::Get(OwnerHUD->GetWorld()) : nullptr;
}

void SHouseRosterList::Toggle(const int32 PlayerId)
{
    OpenId = OpenId == PlayerId ? INDEX_NONE : PlayerId;
}

bool SHouseRosterList::Refresh()
{
    AHouseController* Player = Controller();
    const AHouseGameState* Game = Player ? Player->GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    if (!Game)
    {
        return false;
    }
    // A vote may be called once enough people are around.
    FString Next = FString::Printf(TEXT("%d:%d"), OpenId, HouseBots::CountHumans(Player->GetWorld()) >= HouseModeration::FewestHumansToVote);
    for (const APlayerState* Each : Game->PlayerArray)
    {
        if (const AHousePlayerState* Member = Cast<AHousePlayerState>(Each))
        {
            Next += FString::Printf(TEXT("|%d:%d:%d:%d:%d:%d:%s"), Member->GetPlayerId(), static_cast<int32>(Member->HouseRole), Member->bTattletale,
                Member->ColorIndex, Member->bHost, Member->GetUniqueId().IsValid(), *GetShownName(*Member, Member == Player->PlayerState));
        }
    }
    if (Next == Key)
    {
        return false;
    }
    Key = MoveTemp(Next);
    int32 FocusedId = INDEX_NONE;
    for (const TPair<int32, TSharedPtr<SWidget>>& Line : Lines)
    {
        if (Line.Value->HasFocusedDescendants()) { FocusedId = Line.Key; }
    }
    Lines.Reset();
    Rows->ClearChildren();
    for (const APlayerState* Each : Game->PlayerArray)
    {
        const AHousePlayerState* Member = Cast<AHousePlayerState>(Each);
        if (!Member) { continue; }
        const int32 Id = Member->GetPlayerId();
        const bool bYou = Member == Player->PlayerState;
        const TWeakObjectPtr<const AHousePlayerState> Weak = Member;
        const TSharedRef<SWidget> Mark = Member->IsMom()
            ? StaticCastSharedRef<SWidget>(SNew(SImage).Image(HouseHud::GetIcon(EHouseIcon::Slipper)).DesiredSizeOverride(FVector2D(20, 20))
                .ColorAndOpacity(HouseMenu::Gold).ToolTipText(HouseMenu::Text(TEXT("Mom"))))
            : StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(14).HeightOverride(14).ToolTipText(HouseMenu::Text(HouseKidColors::GetName(Member->ColorIndex)))
                [SNew(SImage).Image(&HouseMenu::FStyles::Get().DotBrush).ColorAndOpacity(HouseKidColors::Get(Member->ColorIndex))]);
        const TSharedRef<STextBlock> Name = HouseMenu::Label(FText::FromString(GetShownName(*Member, bYou)), 17, HouseMenu::Cream, bYou);
        // Lights up while they talk.
        Name->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([Weak]
        {
            const AHousePlayerState* Who = Weak.Get();
            const AHouseCharacter* Body = Who ? Who->GetPawn<AHouseCharacter>() : nullptr;
            return FSlateColor(FMath::Lerp(HouseMenu::Cream, HouseMenu::Mint, Body ? FMath::Clamp(Body->GetVoiceLevel() * 3.f, 0.f, 1.f) : 0.f));
        }));
        const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(28).HAlign(HAlign_Left).VAlign(VAlign_Center)[Mark]]
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Name];
        if (bLobby)
        {
            Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
            [SNew(SReadyCheck).Ready_Lambda([Weak] { return Weak.IsValid() && Weak->IsReady(); })];
        }
        const TArray<TSharedRef<SWidget>> Actions = BuildActions(*Player, *Member);
        // Lines up with the rows that have a button.
        TSharedRef<SWidget> More = SNew(SBox).WidthOverride(48).HeightOverride(38);
        if (!Actions.IsEmpty())
        {
            const TSharedRef<SButton> Button = Kit.Button(HouseMenu::Text(TEXT("•••")), [this, Id] { Toggle(Id); Refresh(); }, true, true,
                &HouseMenu::FStyles::Get().KeyStyle);
            Button->SetToolTipText(HouseMenu::Text(TEXT("More")));
            More = SNew(SBox).WidthOverride(48).HeightOverride(38)[Button];
        }
        Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[More];
        const TSharedRef<SVerticalBox> Row = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Line];
        if (Id == OpenId)
        {
            const TSharedRef<SWrapBox> Strip = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6.0, 6.0));
            for (const TSharedRef<SWidget>& Action : Actions) { Strip->AddSlot()[Action]; }
            Row->AddSlot().AutoHeight().Padding(0, 7, 0, 4)[Strip];
        }
        Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
        [SNew(SBorder).BorderImage(&HouseMenu::FStyles::Get().RowBrush).Padding(FMargin(12, 5, 6, 5))[Row]];
        Lines.Add(Id, Row);
    }
    if (FocusedId == INDEX_NONE)
    {
        return false;
    }
    // Back to the same player's [•••].
    TArray<TSharedPtr<SWidget>> Buttons;
    if (const TSharedPtr<SWidget> Line = Lines.FindRef(FocusedId)) { HouseMenu::CollectFocusable(Line, Buttons); }
    return Buttons.IsEmpty() || !FSlateApplication::Get().SetKeyboardFocus(Buttons[0], EFocusCause::SetDirectly);
}

TArray<TSharedRef<SWidget>> SHouseRosterList::BuildActions(AHouseController& Player, const AHousePlayerState& Member)
{
    using HouseMenu::Text;
    TArray<TSharedRef<SWidget>> Actions;
    const AHouseGameState* Game = Player.GetWorld()->GetGameState<AHouseGameState>();
    const AHousePlayerState* Me = Player.GetPlayerState<AHousePlayerState>();
    const int32 Id = Member.GetPlayerId();
    const bool bYou = &Member == Me;
    const auto Add = [this, &Actions](TAttribute<FText> Caption, TFunction<void()> Run, TAttribute<bool> Enabled = true)
    {
        Actions.Add(Kit.Button(MoveTemp(Caption), MoveTemp(Run), MoveTemp(Enabled), false, &HouseMenu::FStyles::Get().SmallStyle));
    };
    if (bLobby && !Member.IsMom() && Game->PlayerArray.Num() >= 2 && (Player.HasAuthority() || (Me && Me->IsMom())))
    {
        Add(Text(bYou ? TEXT("Be Mom") : TEXT("Make Mom")), [this, Id] { if (AHouseController* Chooser = Controller()) { Chooser->LobbyAssignMom(Id); } });
    }
    if (Member.IsABot())
    {
        if (bLobby && Player.HasAuthority())
        {
            Add(Text(TEXT("Remove")), [this, Id] { if (AHouseController* Host = Controller()) { Host->LobbyKickBot(Id); } });
        }
        return Actions;
    }
    if (bYou)
    {
        return Actions;
    }
    const auto AddMute = [this, &Actions](const TCHAR* What, TFunction<bool()> IsMuted, TFunction<void()> Run)
    {
        Actions.Add(Kit.Toggle(FString::Printf(TEXT("Mute %s"), What), FString::Printf(TEXT("Unmute %s"), What), MoveTemp(IsMuted), MoveTemp(Run), true, false,
            &HouseMenu::FStyles::Get().SmallStyle));
    };
    const FUniqueNetIdRepl NetId = Member.GetUniqueId();
    if (NetId.IsValid())
    {
        const auto IsMuted = [this, NetId] { AHouseController* Local = Controller(); return Local && Local->IsPlayerMuted(*NetId); };
        AddMute(TEXT("voice"), IsMuted, [this, NetId, IsMuted]
        {
            if (AHouseController* Local = Controller())
            {
                if (IsMuted()) { Local->GameplayUnmutePlayer(NetId); }
                else { Local->GameplayMutePlayer(NetId); }
            }
        });
    }
    AddMute(TEXT("clips"), [this, Id] { const UHouseVoiceClips* Voice = Clips(); return Voice && Voice->IsMuted(Id); },
        [this, Id] { if (UHouseVoiceClips* Voice = Clips()) { Voice->SetMuted(Id, !Voice->IsMuted(Id)); } });
    const TWeakObjectPtr<UHouseGameInstance> Service = Player.GetGameInstance<UHouseGameInstance>();
    if (Service.IsValid() && Service->HasSteamProfile(NetId))
    {
        Add(Text(TEXT("Profile")), [Service, NetId] { if (Service.IsValid()) { Service->ShowSteamProfile(NetId); } });
    }
    const auto AddQuestion = [&](const HouseRoster::EAction Action, const TCHAR* Caption, TAttribute<bool> Enabled = true)
    {
        Add(Text(Caption), [this, Question = HouseRoster::FQuestion{Action, Id, GetShownName(Member, false)}] { OnAsk.ExecuteIfBound(Question); }, MoveTemp(Enabled));
    };
    if (Player.HasAuthority())
    {
        AddQuestion(HouseRoster::EAction::Kick, TEXT("Kick"));
        AddQuestion(HouseRoster::EAction::Ban, TEXT("Ban"));
    }
    else if (HouseModeration::CanCallVote(*Game, Me, &Member))
    {
        AddQuestion(HouseRoster::EAction::Vote, TEXT("Vote kick"),
            TAttribute<bool>::CreateLambda([Weak = TWeakObjectPtr<const AHouseGameState>(Game)] { return Weak.IsValid() && !Weak->KickVote.IsOpen(); }));
    }
    return Actions;
}
