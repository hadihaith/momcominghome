#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Framework/Application/SlateApplication.h"
#include "HouseAimAssist.h"
#include "HouseBindings.h"
#include "HouseControlSettings.h"
#include "HouseHUD.h"
#include "HouseInputDevice.h"
#include "HouseKeycapWidget.h"
#include "HouseKeysPage.h"
#include "HouseMenuKit.h"
#include "HousePauseMenu.h"
#include "HousePlayTest.h"
#include "HouseSettingsPanel.h"
#include "HouseSpot.h"
#include "Misc/ConfigCacheIni.h"

namespace HouseInputTest
{
    using namespace HousePlayTest;

    FString Saved(const TCHAR* Action)
    {
        FString Value;
        GConfig->GetString(TEXT("/Script/MomsSlipper.KeyBindings"), Action, Value, GGameUserSettingsIni);
        return Value;
    }

    /** New keys in the middle of a round, from the pause menu, and then the same kid on a controller. */
    class FDriveRebinding final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        virtual bool Advance() override
        {
            FHouseBindings& Keys = FHouseBindings::Get();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    Id = LocalId(Clients[0]);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 1.f;
                    Mode->HuntSeconds = 170.f;
                    State->GetChaos()->SetEventsEnabled(false);
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the hunt begins");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(ClientOf(Id), Id) && Age() > 1.0)
                {
                    PlaceKid(Id, FVector(900, -750, 0));
                    Place(*Mom, FVector(-1400, 1400, 0));
                    Player(Id)->SetControlRotation(FRotator::ZeroRotator);
                    RebindInTheMenu(Keys);
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the old key does nothing any more");
                if (!bPressed && Age() > 0.2)
                {
                    Hold(EKeys::W);
                    bPressed = true;
                }
                if (Age() > 0.7)
                {
                    bPressed = false;
                    Test->TestTrue(TEXT("W held no longer walks"), Player(Id)->IsInputKeyDown(EKeys::W) && Push() < 0.01);
                    Release(*Player(Id), EKeys::W);
                    Hold(EKeys::Z);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("Z runs straight ahead in the same round");
                if (const FVector Way = Kid(ClientOf(Id), Id)->GetVelocity(); Way.Size2D() > 200.0)
                {
                    Test->TestTrue(TEXT("Z runs forward"), Way.GetSafeNormal2D().X > 0.95);
                    Release(*Player(Id), EKeys::Z);
                    for (const AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(Server))
                    {
                        if (Spot->SpotName == TEXT("Storage ottoman")) { PlaceKid(Id, FVector(Spot->GetExitLocation().X, Spot->GetExitLocation().Y, 0)); }
                    }
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("E is nobody's key now");
                if (!bPressed && Age() > 0.6)
                {
                    Test->TestNotNull(TEXT("The kid stands by a hiding spot"), Kid(ClientOf(Id), Id)->FindNearbySpot());
                    Press(*Player(Id), EKeys::E);
                    bPressed = true;
                }
                if (Age() > 1.2)
                {
                    Test->TestFalse(TEXT("E no longer hides"), Kid(Server, Id)->IsHiding());
                    Release(*Player(Id), EKeys::E);
                    Press(*Player(Id), EKeys::F);
                    bPressed = false;
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("F hides the kid on the server too");
                if (Kid(Server, Id)->IsHiding() && Kid(ClientOf(Id), Id)->IsHiding())
                {
                    Release(*Player(Id), EKeys::F);
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("the controller's X climbs out again");
                if (!bPressed && Age() > 1.0)
                {
                    Press(*Player(Id), EKeys::Gamepad_FaceButton_Left);
                    bPressed = true;
                }
                if (bPressed && !Kid(Server, Id)->HideSpot && !Kid(ClientOf(Id), Id)->HideSpot)
                {
                    Release(*Player(Id), EKeys::Gamepad_FaceButton_Left);
                    PlaceKid(Id, FVector(900, -750, 0));
                    Player(Id)->SetControlRotation(FRotator::ZeroRotator);
                    bPressed = false;
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("a stick inside its deadzone does nothing");
                Stick(EKeys::Gamepad_LeftY, 0.09f);
                Test->TestTrue(TEXT("Stick noise does not walk"), Age() < 0.4 || Push() < 0.01);
                Step += Age() > 0.6 ? 1 : 0;
                break;
            case 8:
                Waiting = TEXT("the left stick runs forward");
                Stick(EKeys::Gamepad_LeftY, 1.f);
                if (const FVector Way = Kid(ClientOf(Id), Id)->GetVelocity(); Way.Size2D() > 200.0)
                {
                    Test->TestTrue(TEXT("The stick runs forward"), Way.GetSafeNormal2D().X > 0.95);
                    Stick(EKeys::Gamepad_LeftY, 0.f);
                    ++Step;
                }
                break;
            case 9:
                Waiting = TEXT("the right stick turns the view");
                Stick(EKeys::Gamepad_RightX, 1.f);
                if (FRotator::NormalizeAxis(Player(Id)->GetControlRotation().Yaw) > 30.0)
                {
                    Stick(EKeys::Gamepad_RightX, 0.f);
                    ++Step;
                }
                break;
            case 10:
                Waiting = TEXT("holding B crouches after the roll, and letting go stands up");
                if (!bPressed && Age() > 0.5)
                {
                    Hold(EKeys::Gamepad_FaceButton_Right);
                    bPressed = true;
                }
                if (bPressed && Age() > 2.5)
                {
                    Test->TestTrue(TEXT("B held crouches"), Kid(ClientOf(Id), Id)->bIsCrouched);
                    Release(*Player(Id), EKeys::Gamepad_FaceButton_Right);
                    bPressed = false;
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("the kid stands up");
                if (!Kid(ClientOf(Id), Id)->bIsCrouched)
                {
                    Keys.ResetToDefaults();
                    Press(*Player(Id), EKeys::Gamepad_Special_Right);
                    ++Step;
                }
                break;
            case 12:
                Waiting = TEXT("Menu on the controller opens the pause menu");
                return Hud()->IsPauseOpen();
            default:
                break;
            }
            return false;
        }

        /** The way a player does it: Settings, Controls, a click on the key, and then the new one. */
        void RebindInTheMenu(FHouseBindings& Keys)
        {
            Hud()->OpenPause();
            const TSharedPtr<SHousePauseMenuWidget> Menu = Hud()->GetPauseWidget();
            Menu->SetView(SHousePauseMenuWidget::EView::Settings);
            const TSharedPtr<SHouseSettingsPanel>& Settings = Menu->GetSettings();
            Settings->SetTab(SHouseSettingsPanel::ETab::Controls);
            const TSharedPtr<SHouseKeysPage>& Page = Settings->GetKeysPage();
            const auto Send = [&Menu](const FKey& Key)
            {
                Menu->OnPreviewKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
            };
            Page->Capture(EHouseAction::MoveForward, 0);
            Test->TestNotNull(TEXT("The row asks for a key"), FindLabel(Page, TEXT("PRESS ANY KEY...")).Get());
            Send(EKeys::Escape);
            Test->TestTrue(TEXT("Escape cancels the capture and leaves the menu open"), !Page->IsCapturing() && Hud()->IsPauseOpen() &&
                Menu->GetView() == SHousePauseMenuWidget::EView::Settings && Keys.IsDefault());
            Page->Capture(EHouseAction::MoveForward, 1);
            Send(EKeys::BackSpace);
            Test->TestFalse(TEXT("Backspace empties the second slot"), Keys.GetKey(EHouseAction::MoveForward, 1).IsValid() || Page->IsCapturing());
            Page->Capture(EHouseAction::MoveForward, 0);
            Send(EKeys::Z);
            Page->Capture(EHouseAction::Interact, 0);
            Send(EKeys::F);
            Test->TestTrue(TEXT("The menu put the new keys in the table"), Keys.GetKey(EHouseAction::MoveForward) == EKeys::Z && Keys.GetKey(EHouseAction::Interact) == EKeys::F);
            Page->Capture(EHouseAction::Roll, 0);
            Send(EKeys::Gamepad_FaceButton_Bottom);
            Test->TestTrue(TEXT("A controller button is not taken for a key"), Page->IsCapturing());
            Send(EKeys::X);
            Test->TestTrue(TEXT("A key in use flashes on both rows"), Page->GetFlash(EHouseAction::Roll) > 0.f && Page->GetFlash(EHouseAction::Fart) > 0.f);
            // Somebody calls a vote while the page waits for a key.
            AHouseGameState& Game = *Player(Id)->GetWorld()->GetGameState<AHouseGameState>();
            Game.KickVote.Number = 1;
            Game.KickVote.Outcome = EHouseVoteOutcome::Open;
            Game.KickVote.EndsAt = Game.GetServerWorldTimeSeconds() + 30.0;
            Page->Capture(EHouseAction::Roll, 0);
            Test->TestTrue(TEXT("There is a vote to answer"), Player(Id)->CanAnswerVote());
            Send(EKeys::F1);
            Test->TestTrue(TEXT("F1 goes to the page that asked for a key, not to the vote"), Player(Id)->CanAnswerVote());
            Game.KickVote = FHouseKickVote();
            if (Page->IsCapturing()) { Send(EKeys::Escape); }
            Send(EKeys::Escape);
            Send(EKeys::Escape);
            Test->TestFalse(TEXT("With nothing to cancel, Escape leaves as ever"), Hud()->IsPauseOpen());
        }

        void Hold(const FKey& Key) const { Player(Id)->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); }
        void Stick(const FKey& Axis, const float Value) const { Player(Id)->InputKey(FInputKeyEventArgs::CreateSimulated(Axis, IE_Axis, Value, 1)); }
        AHouseHUD* Hud() const { return Player(Id)->GetHUD<AHouseHUD>(); }
        double Age() const { return FPlatformTime::Seconds() - StepStarted; }
        double Push() const
        {
            const UCharacterMovementComponent* Legs = Kid(ClientOf(Id), Id)->GetCharacterMovement();
            return Legs->GetCurrentAcceleration().Size() / FMath::Max(1.f, Legs->GetMaxAcceleration());
        }

        int32 Id = INDEX_NONE;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseInputTest, "MomsSlipper.Input.RemapAndGlyphSync",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseInputTest::RunTest(const FString& Parameters)
{
    using namespace HouseInputTest;
    using enum EHouseAction;
    {
        const FOwnKeys OwnKeys;
        FHouseBindings& Keys = FHouseBindings::Get();
        FHouseInputDevice& Device = FHouseInputDevice::Get();
        Device.NoteButton(EHouseInputDevice::KeyboardMouse, 0.0);

        const TSharedRef<SKeycapBadge> Forward = SNew(SKeycapBadge).Action(MoveForward);
        const TSharedRef<SKeycapBadge> Use = SNew(SKeycapBadge).Action(Interact);
        const TSharedRef<SKeycapBadge> Slipper = SNew(SKeycapBadge).Action(Throw);
        const auto Reads = [](const TSharedRef<SKeycapBadge>& Badge) { Badge->SlatePrepass(1.f); return Badge->GetLabel().ToString(); };
        TestTrue(TEXT("The badges start on W, E and LMB"), Reads(Forward) == TEXT("W") && Reads(Use) == TEXT("E") && Reads(Slipper) == TEXT("LMB"));

        // AZERTY, saved and read back.
        int32 Changes = 0;
        const FDelegateHandle Listening = Keys.OnChanged.AddLambda([&Changes] { ++Changes; });
        TestTrue(TEXT("Z and F are free to take"), Keys.Rebind(MoveForward, 0, EKeys::Z) == EHouseRebind::Done && Keys.Rebind(Interact, 0, EKeys::F) == EHouseRebind::Done);
        TestEqual(TEXT("Each change is announced once"), Changes, 2);
        Keys.OnChanged.Remove(Listening);
        TestTrue(TEXT("The badges follow at once"), Reads(Forward) == TEXT("Z") && Reads(Use) == TEXT("F"));
        TestEqual(TEXT("Forward is written to GameUserSettings"), Saved(TEXT("MoveForward")), FString(TEXT("Z,Up")));
        TestEqual(TEXT("Interact is written to GameUserSettings"), Saved(TEXT("Interact")), FString(TEXT("F,")));
        Keys.Load();
        TestTrue(TEXT("Both are still there after a restart"), Keys.GetKey(MoveForward) == EKeys::Z && Keys.GetKey(MoveForward, 1) == EKeys::Up && Keys.GetKey(Interact) == EKeys::F);
        TestTrue(TEXT("The sneeze that used F moved to a key of its own"), Keys.GetKey(Sneeze1).IsValid() && Keys.GetKey(Sneeze1) != EKeys::F &&
            Keys.GetKey(Sneeze2) == EKeys::G && Keys.GetKey(Sneeze3) == EKeys::H);

        // Two actions of one player never share a key.
        TArray<EHouseAction> Touched;
        TestEqual(TEXT("Jump takes the roll's key"), Keys.Rebind(Jump, 0, EKeys::C, &Touched), EHouseRebind::Swapped);
        TestTrue(TEXT("and gives its own for it"), Keys.GetKey(Jump) == EKeys::C && Keys.GetKey(Roll) == EKeys::SpaceBar && Touched.Contains(Jump) && Touched.Contains(Roll));
        TestTrue(TEXT("A kid and Mom may share a key"), Keys.Rebind(Aim, 0, EKeys::X) == EHouseRebind::Done && Keys.GetKey(Fart) == EKeys::X);
        Touched.Reset();
        TestEqual(TEXT("A second slot cannot take somebody's only key"), Keys.Rebind(Fart, 1, EKeys::R, &Touched), EHouseRebind::Refused);
        TestTrue(TEXT("Both are pointed out and nothing changed"), Touched.Contains(Fart) && Touched.Contains(Faint) && !Keys.GetKey(Fart, 1).IsValid() && Keys.GetKey(Faint) == EKeys::R);
        TestTrue(TEXT("Escape, Backspace and controller buttons cannot be bound"), Keys.Rebind(Jump, 0, EKeys::Escape) == EHouseRebind::Refused &&
            Keys.Rebind(Jump, 0, EKeys::BackSpace) == EHouseRebind::Refused && Keys.Rebind(Jump, 0, EKeys::Gamepad_FaceButton_Top) == EHouseRebind::Refused);
        for (const EHouseAction A : {MoveForward, Jump, Interact, Talk, Crouch, Roll, Cry, Fart, Faint, Yeet, Lego, Throw, Aim, TossToy, WatchTeam})
        {
            // Whatever anybody grabs, no player ends up with two things on one key.
            Keys.Rebind(A, 0, EKeys::V);
            Keys.Rebind(A, 0, EKeys::LeftMouseButton);
            for (int32 One = 0; One < FHouseBindings::RemappableCount; ++One)
            {
                for (int32 Two = 0; Two < One; ++Two)
                {
                    const EHouseActionGroup Mine = FHouseBindings::GetInfo(static_cast<EHouseAction>(One)).Group;
                    const EHouseActionGroup Other = FHouseBindings::GetInfo(static_cast<EHouseAction>(Two)).Group;
                    if ((Mine == Other || Other == EHouseActionGroup::Shared) && Keys.GetKey(static_cast<EHouseAction>(One)) == Keys.GetKey(static_cast<EHouseAction>(Two)))
                    {
                        AddError(FString::Printf(TEXT("%s and %s share a key"), FHouseBindings::GetInfo(static_cast<EHouseAction>(One)).Name, FHouseBindings::GetInfo(static_cast<EHouseAction>(Two)).Name));
                    }
                }
            }
        }

        Keys.ResetToDefaults();
        TestTrue(TEXT("Reset puts everything back"), Keys.IsDefault() && Keys.GetKey(Sneeze1) == EKeys::F && Reads(Forward) == TEXT("W") && Reads(Use) == TEXT("E"));
        TestEqual(TEXT("in the file as well"), Saved(TEXT("MoveForward")), FString(TEXT("W,Up")));

        // Watching moves on with the player's own steps, and with the mouse as long as that is free.
        TestTrue(TEXT("The next friend is one step to the right"), Keys.GetKey(WatchNext) == EKeys::D && Keys.GetKey(WatchNext, 1) == EKeys::LeftMouseButton &&
            Keys.GetKey(WatchPrevious) == EKeys::A && Keys.GetKey(WatchPrevious, 1) == EKeys::RightMouseButton);
        Keys.Rebind(MoveRight, 0, EKeys::L);
        Keys.Rebind(Talk, 0, EKeys::RightMouseButton);
        TestTrue(TEXT("The step goes where the player puts it, and a microphone on the mouse stays a microphone"),
            Keys.GetKey(WatchNext) == EKeys::L && !Keys.GetKey(WatchPrevious, 1).IsValid());
        Keys.ResetToDefaults();
        // A file from before the playpen had keys, by somebody who uses Q for something else.
        Keys.Rebind(Interact, 0, EKeys::Q);
        GConfig->RemoveKey(TEXT("/Script/MomsSlipper.KeyBindings"), TEXT("WatchTeam"), GGameUserSettingsIni);
        Keys.Load();
        TestTrue(TEXT("Keys from an older version stay, and the new action finds a spare one"),
            Keys.GetKey(Interact) == EKeys::Q && Keys.GetKey(WatchTeam).IsValid() && Keys.GetKey(WatchTeam) != EKeys::Q && Keys.GetKey(TossToy) == EKeys::LeftMouseButton);
        Keys.ResetToDefaults();

        // Every way of dealing with a device, on a clock of our own.
        Device.NoteButton(EHouseInputDevice::KeyboardMouse, 100.0);
        Device.NoteStick(1.f, 100.1);
        TestFalse(TEXT("A stick does not cut in on somebody typing"), Device.IsGamepad());
        for (double Now = 101.0; Now < 103.0; Now += 0.016) { Device.NoteStick(0.18f, Now); }
        TestFalse(TEXT("Stick drift never switches the prompts"), Device.IsGamepad());
        TestEqual(TEXT("so they still show keys"), Reads(Use), FString(TEXT("E")));
        Device.NoteStick(0.8f, 104.0);
        TestTrue(TEXT("A real push does"), Device.IsGamepad());
        TestTrue(TEXT("The badges turn into buttons"), Reads(Use) == TEXT("X") && Reads(Slipper) == TEXT("RT") && Reads(Forward) == TEXT("LS"));
        TestEqual(TEXT("Prompts in words do too"), HouseKeys::Name(Jump), FString(TEXT("A")));
        int32 Flickers = 0;
        for (double Now = 105.0; Now < 107.0; Now += 0.016)
        {
            Device.NoteMouseMove(0.5f, Now);
            Device.NoteStick(0.15f, Now);
            Flickers += !Device.IsGamepad();
        }
        TestEqual(TEXT("A knocked desk never flickers"), Flickers, 0);
        Device.NoteMouseMove(30.f, 108.0);
        TestTrue(TEXT("Moving the mouse goes back to keys"), !Device.IsGamepad() && Reads(Use) == TEXT("E"));
        Device.NoteButton(EHouseInputDevice::Gamepad, 108.01);
        TestTrue(TEXT("A button switches at once"), Device.IsGamepad());
        Device.NoteButton(EHouseInputDevice::KeyboardMouse, 108.02);
        TestFalse(TEXT("and so does a key"), Device.IsGamepad());

        // The thumb's little help.
        const FVector2D Look(2.0, 1.0);
        TestTrue(TEXT("The view slows down over a kid, and not beside them"), HouseAimAssist::Slow(Look, FVector2D::ZeroVector).Size() < 0.7 * Look.Size() &&
            HouseAimAssist::Slow(Look, FVector2D(7.0, 0.0)) == Look);
        TestTrue(TEXT("It leans towards the kid, never past them, and never by itself"), HouseAimAssist::Lean(Look, FVector2D(-2.0, 0.0), 0.016f) < 0.f &&
            HouseAimAssist::Lean(Look, FVector2D(0.01, 0.0), 0.016f) <= 0.011f && HouseAimAssist::Lean(FVector2D::ZeroVector, FVector2D(2.0, 0.0), 0.016f) == 0.f);

        // A slider and a stepped value answer to left and right at once, on every device.
        float Value = 0.5f;
        int32 Steps = 0;
        const TSharedRef<HouseMenu::SStepSlider> Slider = SNew(HouseMenu::SStepSlider).StepSize(0.1f).Value_Lambda([&Value] { return Value; })
            .OnValueChanged_Lambda([&Value](const float Next) { Value = Next; });
        const TSharedRef<HouseMenu::SStepRow> Row = SNew(HouseMenu::SStepRow).OnStep([&Steps](const int32 Step) { Steps += Step; })[SNew(STextBlock)];
        const auto Send = [](SWidget& To, const FKey& Key) { return To.OnKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)).IsEventHandled(); };
        Slider->SlatePrepass(1.f);
        TestTrue(TEXT("The D-pad steps a slider up"), Send(*Slider, EKeys::Gamepad_DPad_Right) && FMath::IsNearlyEqual(Value, 0.6f, 0.001f));
        Slider->SlatePrepass(1.f);
        TestTrue(TEXT("and the stick steps it down"), Send(*Slider, EKeys::Gamepad_LeftStick_Left) && FMath::IsNearlyEqual(Value, 0.5f, 0.001f));
        TestTrue(TEXT("Values step both ways, and A steps on"), Send(*Row, EKeys::Right) && Send(*Row, EKeys::Right) && Send(*Row, EKeys::Gamepad_DPad_Left) &&
            Send(*Row, EKeys::Gamepad_FaceButton_Bottom) && Steps == 2);

        FHouseControlSettings::Get().StickSensitivityX = 2.f;
        TestTrue(TEXT("Stick sensitivity leaves the mouse alone"), FHouseControlSettings::Get().ApplyToStick(FVector2D(1.0, 0.0)).X == 2.0 &&
            FHouseControlSettings::Get().ApplyToLook(FVector2D(1.0, 0.0)).X == FHouseControlSettings::Get().LookSensitivity);
    }
    Play(MakeShared<FDriveRebinding>(this));
    return !HasAnyErrors();
}

#endif
