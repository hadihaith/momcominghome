#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "HouseHUD.h"
#include "HouseHighlightCapture.h"
#include "HouseMatchRules.h"
#include "HousePlayTest.h"
#include "HousePolaroidWidget.h"
#include "HouseRoundEndWidget.h"
#include "HouseSlipper.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

namespace HouseHighlightTest
{
    using namespace HousePlayTest;
    using namespace HouseHighlightTuning;

    UHouseHighlightCaptureSubsystem& Fridge(const UWorld* World) { return *UHouseHighlightCaptureSubsystem::Get(World); }
    const AHouseHUD* HudOf(const UWorld* World) { return CastChecked<AHouseController>(World->GetFirstPlayerController())->GetHUD<AHouseHUD>(); }

    FHouseHighlightMoment Make(const EHouseHighlight Kind, const double At)
    {
        FHouseHighlightMoment Moment;
        Moment.Kind = Kind;
        Moment.At = At;
        return Moment;
    }

    /**
     * A listen server and two guests, 80 ms away each way. Mom snipes a kid across the house, gets a fart in the face for it
     * and loses them again to a jailbreak; every machine photographs all three by itself and hangs them up after the round.
     */
    class FDriveHighlights final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    protected:
        virtual bool Advance() override
        {
            Watch();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    AddLag({TEXT("Net PktLag=80")});
                    Test->TestTrue(TEXT("Camera and film are ready before the first round"), Everywhere([](UWorld* World)
                    {
                        const UTextureRenderTarget2D* Film = Fridge(World).GetPolaroid(Slots - 1).Photo;
                        return Fridge(World).GetCamera() && Film && Film->SizeX == PhotoWidth && Film->SizeY == PhotoHeight && Film->GetFormat() == PF_B8G8R8A8 && Film->IsSRGB();
                    }));
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    Mode->ChaosSeconds = 2.f;
                    Mode->HuntSeconds = 150.f;
                    Host->LobbyAssignMom(LocalId(Server));
                    Next();
                }
                break;
            case 1:
                Waiting = TEXT("the hunt is on");
                if (!bPressed && CastChecked<AHousePlayerState>(Host->PlayerState)->HouseRole == EHouseRole::Seeker)
                {
                    bPressed = true;
                    Host->LobbyStartRound();
                }
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Mom->Slipper && Everywhere([this](UWorld* World) { return Kid(World, First) && Kid(World, Second); }))
                {
                    CheckFraming();
                    CheckTightCorners();
                    Next();
                }
                break;
            case 2:
                Waiting = TEXT("Mom snipes a kid from across the house");
                if (CountPhotos() == 1)
                {
                    CheckPhoto(EHouseHighlight::LongShot, LocalId(Server));
                    Next();
                }
                else if (Kid(Server, First)->Detention == EHouseDetention::Free && !Mom->Slipper->bInFlight) { Snipe(); }
                break;
            case 3:
                Waiting = TEXT("the kid pays her back on her shoulder");
                if (!Mom->CarriedKid)
                {
                    const AHouseHider* Target = Kid(Server, First);
                    Place(*Mom, FVector(Target->GetActorLocation().X - 90.0, Target->GetActorLocation().Y, 0));
                    Mom->HandleCarryInteraction();
                }
                else if (!bPressed && GetStepSeconds() > Cooldown + 0.5)
                {
                    bPressed = true;
                    Kid(Server, First)->TriggerFartAuthority();
                }
                if (CountPhotos() == 2)
                {
                    CheckPhoto(EHouseHighlight::FaceFart, First);
                    Next();
                }
                break;
            case 4:
                Waiting = TEXT("the other kid bursts the playpen open");
                if (!bPressed && (bJailed || DropInPlaypen()))
                {
                    bJailed = true;
                    Free();
                }
                if (CountPhotos() == 3)
                {
                    CheckPhoto(EHouseHighlight::Jailbreak, Second);
                    Next();
                }
                break;
            case 5:
                Waiting = TEXT("nothing lesser takes a photo off the fridge, and something better takes the weakest");
                if (GetStepSeconds() < Cooldown + 0.5) { break; }
                if (!bPressed)
                {
                    bPressed = true;
                    const FVector Here = Mom->GetActorLocation();
                    UHouseHighlightCaptureSubsystem::Report(Clients[0], EHouseHighlight::BankShot, Kid(Clients[0], First), nullptr, Here, FVector::ForwardVector);
                    Test->TestTrue(TEXT("A guest cannot make moments up"), !Fridge(Clients[0]).GetReel().GetKept()[0].IsSet());
                    UHouseHighlightCaptureSubsystem::Report(Server, EHouseHighlight::LegoStep, Mom, nullptr, Here, FVector::ForwardVector);
                    Test->TestFalse(TEXT("A Lego brick is worth less than what hangs there"), Holds(Server, EHouseHighlight::LegoStep));
                    UHouseHighlightCaptureSubsystem::Report(Server, EHouseHighlight::BuzzerJailbreak, Kid(Server, Second), nullptr, Here, FVector::ForwardVector);
                }
                if (Everywhere([](UWorld* World) { return HasPhoto(World, EHouseHighlight::BuzzerJailbreak); }))
                {
                    Test->TestTrue(TEXT("The best three are left"), CountPhotos() == Slots && Everywhere([](UWorld* World)
                    {
                        return HasPhoto(World, EHouseHighlight::LongShot) && HasPhoto(World, EHouseHighlight::Jailbreak) && !HasPhoto(World, EHouseHighlight::FaceFart);
                    }));
                    Test->TestEqual(TEXT("Four moments, four clicks of the shutter on every machine"), Clicks, 4 * 3);
                    Mode->EndRound(EHouseEnding::TimeUp);
                    Next();
                }
                break;
            case 6:
                Waiting = TEXT("the photos hang on every screen");
                if (Everywhere([](UWorld* World) { return HudOf(World)->AreResultsReady(); }))
                {
                    // Without a graphics card no screen is ever drawn, and so none keeps itself up to date.
                    Test->TestTrue(TEXT("All three of them"), Everywhere([](UWorld* World) { Wall(World).Refresh(); return Wall(World).Num() == Slots; }));
                    for (UWorld* World : {Server, Clients[0], Clients[1]}) { CheckWall(World); }
                    FilesBefore = GetFiles();
                    Test->TestTrue(TEXT("The first photo can be reached and kept"), KeepFirst());
                    Next();
                }
                break;
            case 7:
                Waiting = TEXT("the photo is kept");
                if (const EHousePolaroidSave Saved = FirstPhoto().Saved; Saved != EHousePolaroidSave::Saving)
                {
                    // Without a graphics card there is nothing to draw it with.
                    Test->TestEqual(TEXT("In a file, and never in Steam from the editor"), Saved, FApp::CanEverRender() ? EHousePolaroidSave::File : EHousePolaroidSave::Failed);
                    if (FApp::CanEverRender())
                    {
                        Test->TestTrue(TEXT("Once is enough"), KeepFirst());
                        Test->TestEqual(TEXT("so there is no second file"), FirstPhoto().Saved, EHousePolaroidSave::File);
                        CheckFile();
                    }
                    Mode->ChaosSeconds = 60.f;
                    Host->ReturnPartyToLobby();
                    Next();
                }
                break;
            default:
                Waiting = TEXT("the next round starts with an empty fridge");
                if (!bPressed && Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Lobby; }))
                {
                    bPressed = true;
                    Host->LobbyStartRound();
                }
                if (bPressed && Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Chaos; }))
                {
                    Test->TestTrue(TEXT("No photo of the last round is left"), Everywhere([](UWorld* World) { return Fridge(World).GetTaken().IsEmpty(); }) &&
                        !Fridge(Server).GetReel().GetKept()[0].IsSet());
                    Fridge(Clients[1]).Reset();
                    Test->TestTrue(TEXT("Back at the title there is neither camera nor film"), !Fridge(Clients[1]).GetCamera() && !Fridge(Clients[1]).GetPolaroid(0).Photo);
                    return true;
                }
                break;
            }
            return false;
        }

    private:
        static SHousePolaroidWall& Wall(const UWorld* World) { return HudOf(World)->GetRoundEndWidget()->GetPolaroids(); }

        static bool Holds(const UWorld* World, const EHouseHighlight Kind)
        {
            return Fridge(World).GetReel().GetKept().ContainsByPredicate([Kind](const TOptional<FHouseHighlightMoment>& Each) { return Each && Each->Kind == Kind; });
        }

        static bool HasPhoto(const UWorld* World, const EHouseHighlight Kind)
        {
            return Fridge(World).GetTaken().ContainsByPredicate([World, Kind](const int32 Slot) { return Fridge(World).GetPolaroid(Slot).Moment.Kind == Kind; });
        }

        void Next()
        {
            bPressed = false;
            StepBegan = FPlatformTime::Seconds();
            ++Step;
        }
        double GetStepSeconds() const { return FPlatformTime::Seconds() - StepBegan; }

        /** On every frame of the whole test: the camera sleeps, and never clicks twice within the cooldown. */
        void Watch()
        {
            TArray<UWorld*> Worlds(Clients);
            Worlds.Add(Server);
            for (const UWorld* World : Worlds)
            {
                const UHouseHighlightCaptureSubsystem& Self = Fridge(World);
                if (const AHousePolaroidCamera* Camera = Self.GetCamera())
                {
                    const USceneCaptureComponent2D& Lens = Camera->GetLens();
                    if (Lens.bCaptureEveryFrame || Lens.bCaptureOnMovement || Lens.TextureTarget || Lens.IsComponentTickEnabled() || Camera->IsActorTickEnabled())
                    {
                        Test->AddError(TEXT("The camera must sleep between two photos"));
                    }
                }
                for (int32 Slot = 0; Slot < Slots; ++Slot)
                {
                    const FHousePolaroid& Polaroid = Self.GetPolaroid(Slot);
                    double& Known = Seen.FindOrAdd({World, Slot});
                    if (!Polaroid.bTaken || Known == Polaroid.Moment.At) { continue; }
                    Known = Polaroid.Moment.At;
                    ++Clicks;
                    const double Now = World->GetTimeSeconds();
                    if (const double* Last = LastClick.Find(World)) { Test->TestTrue(FString::Printf(TEXT("%.2f s between two photos"), Now - *Last), Now - *Last > Cooldown - 0.05); }
                    LastClick.Add(World, Now);
                }
            }
        }

        /** How many photos of this round every machine has. Fewer if they do not agree. */
        int32 CountPhotos() const
        {
            int32 Fewest = Slots;
            Everywhere([&Fewest](UWorld* World) { Fewest = FMath::Min(Fewest, Fridge(World).GetTaken().Num()); return true; });
            return Fewest;
        }

        void CheckPhoto(const EHouseHighlight Kind, const int32 StarId) const
        {
            Test->TestTrue(FString::Printf(TEXT("\"%s\" stars the right one everywhere"), HouseHighlights::GetInfo(Kind).Caption), Everywhere([Kind, StarId](UWorld* World)
            {
                const FHousePolaroid& Newest = Fridge(World).GetPolaroid(Fridge(World).GetTaken().Last());
                return Newest.Moment.Kind == Kind && Newest.Star.PlayerId == StarId && !Newest.Star.PlayerName.IsEmpty();
            }));
        }

        /** The second kid plays the tune back at the gate. */
        void Free()
        {
            const FLullabyLockRepState& Lock = AHouseCage::FindAny(ClientOf(Second))->GetLockData();
            if (AHouseCage::FindAny(Server)->GetActiveRescuer() != Kid(Server, Second))
            {
                if (FPlatformTime::Seconds() - LastPress > 0.8)
                {
                    LastPress = FPlatformTime::Seconds();
                    PlaceKid(Second, AHouseCage::FindAny(Server)->GetActorTransform().TransformPosition({295, 65, 0}));
                    Player(Second)->RequestStartRescue();
                }
            }
            else if (Lock.State == EPlaypenLockState::AwaitingInput)
            {
                bPressed = true;
                for (const uint8 Note : TArray<uint8>(Lock.Sequence)) { Player(Second)->SubmitRescueInput(Note); }
            }
        }

        /** Charged, and from as far as a clear line through the house allows. */
        void Snipe()
        {
            if (!bPressed)
            {
                bPressed = true;
                AHouseHider* Target = Kid(Server, First);
                PlaceKid(Second, FVector(0, 600, 0));
                const FCollisionShape Shape = FCollisionShape::MakeSphere(45.f);
                const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTestLane), false, Mom);
                for (double Y = -850.0; Y <= 850.0; Y += 50.0)
                {
                    const FVector From(500.0, Y, 95.0), To(-500.0, Y, 95.0);
                    FHitResult Hit;
                    if (!Server->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Visibility, Shape, Query))
                    {
                        Place(*Mom, FVector(500.0, Y, 0));
                        PlaceKid(First, FVector(-500.0, Y, 0));
                        break;
                    }
                }
                Test->TestTrue(TEXT("There is room for a long shot"), FVector::Dist(Mom->GetActorLocation(), Target->GetActorLocation()) > LongShot + 50.0);
                Mom->BeginAimCharge();
                StepBegan = FPlatformTime::Seconds();
            }
            const AHouseHider* Target = Kid(Server, First);
            Host->SetControlRotation((Target->GetActorLocation() + FVector(0, 0, 25) - Host->PlayerCameraManager->GetCameraLocation()).Rotation());
            if (GetStepSeconds() > 1.2 && Mom->IsSlipperReady(State->GetServerWorldTimeSeconds()))
            {
                Mom->RequestThrow();
                bPressed = false;
            }
        }

        /** Whatever happens anywhere in the house: the camera stands in the open, looks at it and is close. */
        void CheckFraming() const
        {
            TArray<FVector> Places;
            for (TActorIterator<AHouseSpot> Spot(Server); Spot; ++Spot) { Places.Add(Spot->GetExitLocation()); }
            for (double X = -1100.0; X <= 1100.0; X += 200.0)
            {
                for (double Y = -900.0; Y <= 900.0; Y += 200.0) { Places.Add(FVector(X, Y, 70.0)); }
            }
            FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTestPolaroid), false);
            for (const AHouseHider* Each : UHouseWorldRegistry::Get<AHouseHider>(Server)) { Query.AddIgnoredActor(Each); }
            Query.AddIgnoredActor(Mom);
            int32 Tried = 0, Turned = 0, Roomy = 0, Blind = 0, Inside = 0;
            double Seconds = 0.0;
            for (const FVector& Place : Places)
            {
                if (Server->OverlapBlockingTestByChannel(Place, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(30.f), Query)) { continue; }
                for (int32 Quarter = 0; Quarter < 4; ++Quarter)
                {
                    FHousePolaroidFraming Framing;
                    Framing.Focus = Framing.Star = Place;
                    Framing.Facing = FRotator(0.0, 90.0 * Quarter + 45.0, 0.0).Vector();
                    Framing.bTiltLeft = Quarter % 2 == 1;
                    const double Began = FPlatformTime::Seconds();
                    const FTransform Camera = HouseHighlights::ComputePolaroidCameraTransform(*Server, Framing);
                    Seconds += FPlatformTime::Seconds() - Began;
                    ++Tried;
                    const FVector Eye = Camera.GetLocation();
                    const FRotator Look = Camera.Rotator();
                    const double Distance = FVector::Dist(Eye, Place);
                    Roomy += Distance >= NearestCamera - 1.0;
                    Turned += FVector::DotProduct((Eye - Place).GetSafeNormal2D(), Framing.Facing) < 0.99;
                    Blind += Server->LineTraceTestByChannel(Eye, Place, ECC_Camera, Query);
                    Inside += Server->OverlapBlockingTestByChannel(Eye, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(CameraRadius - 4.f), Query);
                    if (Distance > FarthestCamera || !FMath::IsNearlyEqual(FMath::Abs(Look.Roll), TiltDegrees, 0.1) || FVector::DotProduct(Look.Vector(), (Place - Eye).GetSafeNormal()) < 0.999)
                    {
                        Test->AddError(FString::Printf(TEXT("At %s the camera is %.0f cm away and tilted %.1f degrees"), *Place.ToCompactString(), Distance, Look.Roll));
                    }
                }
            }
            UE_LOG(LogTemp, Display, TEXT("Polaroids: %d places tried, %d with a wall in the way, %d with full room, %d blind, %d in a wall, %.0f us each"), Tried, Turned, Roomy, Blind, Inside, 1e6 * Seconds / FMath::Max(1, Tried));
            Test->TestTrue(TEXT("There are enough places to try, and enough walls"), Tried > 200 && Turned > 20);
            Test->TestEqual(TEXT("The camera is never in a wall"), Inside, 0);
            Test->TestEqual(TEXT("and nothing solid is ever in front of it"), Blind, 0);
            Test->TestTrue(TEXT("Nearly everywhere there is room for all of it"), Roomy > 0.95 * Tried);
        }

        /** High above the house: a closed door right in front, and a cupboard with no way out. */
        void CheckTightCorners() const
        {
            const FVector Middle(0, 0, 6000);
            const auto AddWall = [this, &Middle](const FVector& Side)
            {
                AActor* Wall = Server->SpawnActor<AActor>();
                UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
                Wall->SetRootComponent(Box);
                Box->SetBoxExtent(FVector(4.0, 200.0, 200.0));
                Box->SetCollisionProfileName(TEXT("BlockAll"));
                Box->SetWorldLocationAndRotation(Middle + Side * 90.0, Side.Rotation());
                Box->RegisterComponent();
                return Wall;
            };
            FHousePolaroidFraming Framing;
            Framing.Focus = Framing.Star = Middle;
            const FVector Open = HouseHighlights::ComputePolaroidCameraTransform(*Server, Framing).GetLocation();
            Test->TestTrue(TEXT("In the open it stands where it was asked to"), FVector::Dist(Open, Middle) >= NearestCamera && FMath::Abs(Open.Y - Middle.Y) < 1.0 && Open.X > Middle.X);
            TArray<AActor*> Walls = {AddWall(FVector::ForwardVector)};
            const FVector Beside = HouseHighlights::ComputePolaroidCameraTransform(*Server, Framing).GetLocation();
            Test->TestTrue(TEXT("It walks round a closed door"), FVector::Dist(Beside, Middle) >= NearestCamera && Beside.X < Middle.X + 90.0);
            for (const FVector& Side : {-FVector::ForwardVector, FVector::RightVector, -FVector::RightVector, FVector::UpVector, -FVector::UpVector}) { Walls.Add(AddWall(Side)); }
            const FVector Shut = HouseHighlights::ComputePolaroidCameraTransform(*Server, Framing).GetLocation();
            Test->TestTrue(FString::Printf(TEXT("In a cupboard it stays inside (%.0f cm away)"), FVector::Dist(Shut, Middle)),
                FBox(Middle - FVector(86.0), Middle + FVector(86.0)).IsInside(Shut) && FVector::Dist(Shut, Middle) > 60.0);
            for (AActor* Wall : Walls) { Wall->Destroy(); }
        }

        void CheckWall(UWorld* World) const
        {
            const TSharedPtr<SHouseRoundEndWidget> Result = HudOf(World)->GetRoundEndWidget();
            for (const int32 Slot : Fridge(World).GetTaken())
            {
                const FHousePolaroid& Polaroid = Fridge(World).GetPolaroid(Slot);
                Test->TestTrue(TEXT("Its caption is under every photo"), FindLabel(Result, HouseHighlights::GetInfo(Polaroid.Moment.Kind).Caption).IsValid());
                Test->TestTrue(TEXT("and whoever it stars"), FindLabel(Result, FHouseSocialSettings::Get().DisplayPlayerName(Polaroid.Star.PlayerName, Polaroid.Star.ColorIndex, Polaroid.Star.PlayerId == LocalId(World))).IsValid());
            }
            bool& bStreaming = FHouseSocialSettings::Get().bStreamerMode;
            TGuardValue<bool> Streaming(bStreaming, true);
            Wall(World).Refresh();
            for (const APlayerState* Player : State->PlayerArray)
            {
                if (Player->GetPlayerId() != LocalId(World)) { Test->TestFalse(TEXT("Streamer Mode keeps the names of others off the photos"), FindLabel(Wall(World).AsShared(), Player->GetPlayerName()).IsValid()); }
            }
        }

        static TArray<FString> GetFiles()
        {
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(UHouseHighlightCaptureSubsystem::GetFolder() / TEXT("*.png")), true, false);
            return Files;
        }

        /** The one new file is a whole card with a photo on it. It goes again: the folder is the player's. */
        void CheckFile() const
        {
            TArray<FString> Files = GetFiles();
            Files.RemoveAll([this](const FString& File) { return FilesBefore.Contains(File); });
            if (!Test->TestEqual(TEXT("One new file"), Files.Num(), 1)) { return; }
            const FString File = UHouseHighlightCaptureSubsystem::GetFolder() / Files[0];
            FImage Image;
            if (Test->TestTrue(TEXT("It can be read"), FImageUtils::LoadImage(*File, Image)))
            {
                Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
                Test->TestTrue(TEXT("The photo in it has all its pixels"), Image.SizeX > HouseHighlightTuning::PhotoWidth && Image.SizeY > HouseHighlightTuning::PhotoHeight);
                const TArrayView64<const FColor> Pixels = Image.AsBGRA8();
                TSet<FColor> Colors;
                double Light = 0.0;
                int32 Count = 0;
                for (int32 Y = Image.SizeY / 10; Y < Image.SizeY / 2; Y += 4)
                {
                    for (int32 X = Image.SizeX / 10; X < Image.SizeX * 9 / 10; X += 4, ++Count)
                    {
                        const FColor& Pixel = Pixels[int64(Y) * Image.SizeX + X];
                        Colors.Add(Pixel);
                        Light += 0.3 * Pixel.R + 0.59 * Pixel.G + 0.11 * Pixel.B;
                    }
                }
                Light /= FMath::Max(Count, 1);
                Test->TestTrue(FString::Printf(TEXT("and is no blank paper: %d colours"), Colors.Num()), Colors.Num() > 500);
                Test->TestTrue(FString::Printf(TEXT("It is neither dark nor washed out: %.0f of 255"), Light), Light > 70.0 && Light < 170.0);
                UE_LOG(LogTemp, Display, TEXT("The photo in the file has a brightness of %.0f of 255"), Light);
            }
            IFileManager::Get().Delete(*File);
        }

        const FHousePolaroid& FirstPhoto() const { return Fridge(Server).GetPolaroid(Fridge(Server).GetTaken()[0]); }
        bool KeepFirst() const
        {
            const TSharedPtr<SWidget> Card = Wall(Server).GetFirst();
            if (!Card) { return false; }
            StaticCastSharedPtr<SButton>(Card)->SimulateClick();
            return true;
        }

        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        TArray<FString> FilesBefore;
        int32 Clicks = 0;
        bool bJailed = false;
        double LastPress = 0.0;
        double StepBegan = FPlatformTime::Seconds();
        TMap<TPair<const UWorld*, int32>, double> Seen;
        TMap<const UWorld*, double> LastClick;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseHighlightTest, "MomsSlipper.Highlights.PolaroidScoringAndCapture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseHighlightTest::RunTest(const FString& Parameters)
{
    using namespace HouseHighlightTest;
    TestTrue(TEXT("A moment is smaller than 64 bytes"), sizeof(FHouseHighlightMoment) < 64);
    const TPair<EHouseHighlight, int32> Scores[] = {{EHouseHighlight::BankShot, 95}, {EHouseHighlight::LongShot, 95}, {EHouseHighlight::BuzzerJailbreak, 90},
        {EHouseHighlight::BedBust, 88}, {EHouseHighlight::SpotBust, 85}, {EHouseHighlight::FaceFart, 80}, {EHouseHighlight::LegoStep, 75}, {EHouseHighlight::Bamboozle, 75}, {EHouseHighlight::ToyPelting, 70}};
    for (const auto& [Kind, Score] : Scores) { TestEqual(HouseHighlights::GetInfo(Kind).Caption, static_cast<int32>(HouseHighlights::GetInfo(Kind).Score), Score); }

    FHouseHighlightReel Reel;
    const auto Offer = [&Reel](const EHouseHighlight Kind, const double At, const int32 Slot)
    {
        FHouseHighlightMoment Moment = Make(Kind, At);
        return Reel.Offer(Moment) ? Moment.Slot == Slot : Slot == INDEX_NONE;
    };
    TestTrue(TEXT("The first moment of a round always counts"), Offer(EHouseHighlight::LegoStep, 0.0, 0));
    TestTrue(TEXT("Not even the best one counts within the cooldown"), Offer(EHouseHighlight::BankShot, 2.49, INDEX_NONE));
    TestTrue(TEXT("Three find a place"), Offer(EHouseHighlight::FaceFart, 2.5, 1) && Offer(EHouseHighlight::Bamboozle, 5.0, 2));
    TestTrue(TEXT("What is only as good changes nothing"), Offer(EHouseHighlight::LegoStep, 8.0, INDEX_NONE));
    TestTrue(TEXT("and starts no cooldown"), Offer(EHouseHighlight::SpotBust, 8.1, 0));
    TestTrue(TEXT("The weakest always goes first"), Offer(EHouseHighlight::BuzzerJailbreak, 11.0, 2) && Offer(EHouseHighlight::BankShot, 14.0, 1) && Offer(EHouseHighlight::LongShot, 17.0, 0));
    TestTrue(TEXT("Among the best three there is no room for less"), Offer(EHouseHighlight::SpotBust, 20.0, INDEX_NONE) && Offer(EHouseHighlight::BuzzerJailbreak, 23.0, INDEX_NONE));
    Reel.Reset();
    TestTrue(TEXT("A new round starts from nothing"), !Reel.GetKept()[0].IsSet() && Offer(EHouseHighlight::Bamboozle, 23.1, 0));

    FHouseHighlightMoment Turned;
    Turned.Yaw = FRotator::CompressAxisToByte(-135.0);
    TestTrue(TEXT("The way to look survives in a byte"), FVector::DotProduct(Turned.GetFacing(), FRotator(0.0, -135.0, 0.0).Vector()) > 0.999);

    const FIntPoint Size(PhotoWidth, PhotoHeight);
    TArray<FColor> Pixels;
    Pixels.SetNumUninitialized(Size.X * Size.Y);
    for (int32 Index = 0; Index < Pixels.Num(); ++Index) { Pixels[Index] = FColor(Index % 251, Index / Size.X % 239, 77, 0); }
    const TArray<uint8> Rgb = UHouseHighlightCaptureSubsystem::MakeRgb(Pixels, Size);
    TestEqual(TEXT("Steam gets three bytes for every pixel"), Rgb.Num(), 640 * 480 * 3);
    TestTrue(TEXT("in the right order"), Rgb.Num() > 3000 && Rgb[3000] == Pixels[1000].R && Rgb[3001] == Pixels[1000].G && Rgb[3002] == Pixels[1000].B);
    TestTrue(TEXT("and nothing at all if pixels are missing"), UHouseHighlightCaptureSubsystem::MakeRgb(Pixels, Size + FIntPoint(1, 0)).IsEmpty() && UHouseHighlightCaptureSubsystem::MakeRgb({}, FIntPoint::ZeroValue).IsEmpty());
    const FString File = FPaths::AutomationTransientDir() / TEXT("Polaroid.png");
    TestTrue(TEXT("A photo becomes a file"), UHouseHighlightCaptureSubsystem::WritePng(File, Pixels, Size));
    FImage Back;
    TestTrue(TEXT("that can be opened again"), FImageUtils::LoadImage(*File, Back) && Back.SizeX == Size.X && Back.SizeY == Size.Y);
    Back.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
    TestTrue(TEXT("with every pixel in it, none of them see-through"), Back.AsBGRA8().Num() == Pixels.Num() && Back.AsBGRA8()[70000] == FColor(Pixels[70000].R, Pixels[70000].G, Pixels[70000].B));
    IFileManager::Get().Delete(*File);

    Play(MakeShared<FDriveHighlights>(this));
    return true;
}

#endif
