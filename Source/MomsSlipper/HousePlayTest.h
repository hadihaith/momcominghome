#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseBindings.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseController.h"
#include "HouseControlSettings.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseInputDevice.h"
#include "HouseMomGuard.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

/** Shared by the tests that play with a listen server and remote clients in one process. */
namespace HousePlayTest
{
    inline TSharedPtr<STextBlock> FindLabelIn(const TSharedPtr<SWidget>& Root, const FString& Caption)
    {
        if (!Root || !Root->GetVisibility().IsVisible())
        {
            return nullptr;
        }
        if (Root->GetType() == TEXT("STextBlock"))
        {
            const TSharedPtr<STextBlock> Label = StaticCastSharedPtr<STextBlock>(Root);
            return Label->GetText().ToString() == Caption ? Label : nullptr;
        }
        FChildren* Children = Root->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
        {
            if (const TSharedPtr<STextBlock> Found = FindLabelIn(Children->GetChildAt(Index), Caption)) { return Found; }
        }
        return nullptr;
    }

    /** The text on screen under Root that reads exactly Caption. */
    inline TSharedPtr<STextBlock> FindLabel(const TSharedPtr<SWidget>& Root, const FString& Caption)
    {
        // What a click has just shown or hidden counts at once.
        if (Root) { Root->SlatePrepass(1.f); }
        return FindLabelIn(Root, Caption);
    }

    /** Presses the button that reads Caption, as Enter on it would. False when there is none to press. */
    inline bool ClickLabelled(const TSharedPtr<SWidget>& Root, const FString& Caption)
    {
        TSharedPtr<SWidget> Node = FindLabel(Root, Caption);
        while (Node && !Node->SupportsKeyboardFocus()) { Node = Node->GetParentWidget(); }
        if (!Node || !Node->IsEnabled())
        {
            return false;
        }
        StaticCastSharedPtr<SButton>(Node)->SimulateClick();
        return true;
    }

    /** Starts from the default keys, and puts the player's own back in the end. */
    class FOwnKeys
    {
    public:
        FOwnKeys() : Keys(FHouseBindings::Get()), StickX(FHouseControlSettings::Get().StickSensitivityX) { FHouseBindings::Get().ResetToDefaults(); }
        ~FOwnKeys()
        {
            Keys.Save();
            FHouseBindings::Get().Load();
            FHouseBindings::Get().OnChanged.Broadcast();
            FHouseControlSettings::Get().StickSensitivityX = StickX;
            FHouseControlSettings::Get().Save();
            FHouseInputDevice::Get().NoteButton(EHouseInputDevice::KeyboardMouse, FPlatformTime::Seconds());
        }

    private:
        const FHouseBindings Keys;
        const float StickX;
    };

    class FRestorePlaySettings final : public IAutomationLatentCommand
    {
    public:
        FRestorePlaySettings()
        {
            const ULevelEditorPlaySettings* Settings = GetDefault<ULevelEditorPlaySettings>();
            Settings->GetPlayNetMode(NetMode);
            Settings->GetPlayNumberOfClients(Players);
            Settings->GetRunUnderOneProcess(bOneProcess);
        }

        virtual bool Update() override
        {
            OwnKeys.Reset();
            UHouseMomGuard::bAllowed = true;
            Apply(NetMode, Players, bOneProcess);
            return true;
        }

        static void Apply(const EPlayNetMode Net, const int32 Count, const bool bSingle)
        {
            ULevelEditorPlaySettings* Settings = GetMutableDefault<ULevelEditorPlaySettings>();
            Settings->SetPlayNetMode(Net);
            Settings->SetPlayNumberOfClients(Count);
            Settings->SetRunUnderOneProcess(bSingle);
        }

        /** The tests press the default keys, whatever this PC's own are, and may leave Mom standing for a minute. */
        bool Prepare()
        {
            UHouseMomGuard::bAllowed = false;
            OwnKeys.Emplace();
            return true;
        }

    private:
        TOptional<FOwnKeys> OwnKeys;
        EPlayNetMode NetMode = PIE_Standalone;
        int32 Players = 1;
        bool bOneProcess = true;
    };

    /** Plays Driver, with a host and two remote clients unless told otherwise, then puts the editor's play settings back. */
    inline void Play(const TSharedRef<IAutomationLatentCommand>& Driver, const EPlayNetMode Net = PIE_ListenServer, const int32 Players = 3)
    {
        const TSharedRef<FRestorePlaySettings> Restore = MakeShared<FRestorePlaySettings>();
        FRestorePlaySettings::Apply(Net, Players, true);
        FAutomationTestFramework& Framework = FAutomationTestFramework::Get();
        Framework.EnqueueLatentCommand(MakeShared<FEditorLoadMap>(TEXT("/Game/House/L_House")));
        Framework.EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([Restore] { return Restore->Prepare(); }));
        Framework.EnqueueLatentCommand(MakeShared<FStartPIECommand>(false));
        Framework.EnqueueLatentCommand(Driver);
        Framework.EnqueueLatentCommand(MakeShared<FEndPlayMapCommand>());
        Framework.EnqueueLatentCommand(Restore);
    }

    inline TArray<UWorld*> FindWorlds(const ENetMode Mode)
    {
        TArray<UWorld*> Found;
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Context.WorldType == EWorldType::PIE && Context.World() && Context.World()->GetNetMode() == Mode)
            {
                Found.Add(Context.World());
            }
        }
        return Found;
    }

    inline AHouseHider* FindKid(const UWorld* World, const int32 PlayerId)
    {
        for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(World))
        {
            if (const APlayerState* State = Kid->GetPlayerState(); State && State->GetPlayerId() == PlayerId) { return Kid; }
        }
        return nullptr;
    }

    inline double FloorZ(const ACharacter& Body) { return Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0; }

    inline void Place(ACharacter& Body, const FVector& Feet)
    {
        Body.GetCharacterMovement()->StopMovementImmediately();
        Body.SetActorLocation(Feet + FVector(0, 0, FloorZ(Body)), false, nullptr, ETeleportType::TeleportPhysics);
    }

    /** In front of the mantle surface with that label, facing it, on the server and on the kid's own machine. */
    inline bool PlaceNearMantle(AHouseHider* Client, AHouseHider* Server, const FString& Label, FVector& ExpectedFloor)
    {
        UWorld* World = Server->GetWorld();
        const FVector Up = FVector::UpVector;
        const UCapsuleComponent* Capsule = Server->GetCapsuleComponent();
        const float Height = Capsule->GetScaledCapsuleHalfHeight();
        const float Radius = Capsule->GetScaledCapsuleRadius();
        const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, Height);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTestMantle), false, Server);
        const FVector Sides[] = {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector};
        for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
        {
            if (Actor->GetActorLabel() != Label || !Actor->ActorHasTag(TEXT("MantleSurface"))) { continue; }
            FVector Origin, Extent;
            Actor->GetActorBounds(true, Origin, Extent);
            for (const FVector& Side : Sides)
            {
                const FVector Facing = -Side;
                const FVector Approach = Origin + Side * (FVector::DotProduct(Side.GetAbs(), Extent) + 67.f);
                FHitResult Ground, Wall, Top;
                if (!World->LineTraceSingleByChannel(Ground, Approach + Up * 100, Approach - Up * 300, ECC_Visibility, Query) ||
                    Ground.ImpactNormal.Z < .8)
                {
                    continue;
                }
                const FVector Feet = Ground.ImpactPoint + Up * 2.5;
                if (World->OverlapBlockingTestByProfile(Feet + Up * Height, FQuat::Identity, TEXT("Pawn"), Shape, Query) ||
                    !World->LineTraceSingleByChannel(Wall, Feet + Up * 35, Feet + Up * 35 + Facing * 135, ECC_Visibility, Query) ||
                    Wall.GetActor() != *Actor || FMath::Abs(Wall.ImpactNormal.Z) > .28)
                {
                    continue;
                }
                const FVector Edge = Wall.ImpactPoint + Facing * (Radius + 24);
                if (!World->LineTraceSingleByChannel(Top, FVector(Edge.X, Edge.Y, Feet.Z + 170),
                    FVector(Edge.X, Edge.Y, Feet.Z + 38), ECC_Visibility, Query) ||
                    Top.GetComponent() != Wall.GetComponent() || Top.ImpactNormal.Z < .8)
                {
                    continue;
                }
                const FVector Floor = Top.ImpactPoint + Up * 3;
                if (World->OverlapBlockingTestByProfile(Floor + Up * Height, FQuat::Identity, TEXT("Pawn"), Shape, Query))
                {
                    continue;
                }
                const FRotator Rotation = Facing.Rotation();
                for (AHouseHider* Hider : {Client, Server})
                {
                    Place(*Hider, Feet - Up * 3);
                    Hider->SetActorRotation(Rotation);
                    Hider->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                    if (AController* Controller = Hider->GetController()) { Controller->SetControlRotation(Rotation); }
                }
                ExpectedFloor = Floor;
                return true;
            }
        }
        return false;
    }

    /** Advances through numbered steps on every frame. A step that never passes fails the test and says what it waited for. */
    class FRoundDriver : public IAutomationLatentCommand
    {
    public:
        explicit FRoundDriver(FAutomationTestBase* InTest) : Test(InTest) {}

        virtual bool Update() override
        {
            const TArray<UWorld*> Servers = FindWorlds(NM_ListenServer);
            Clients = FindWorlds(NM_Client);
            Server = Servers.IsEmpty() ? nullptr : Servers[0];
            State = Server ? Server->GetGameState<AHouseGameState>() : nullptr;
            Mode = Server ? Server->GetAuthGameMode<AHouseGameMode>() : nullptr;
            Host = Server ? Cast<AHouseController>(Server->GetFirstPlayerController()) : nullptr;
            Mom = Host ? Cast<AHouseSeeker>(Host->GetPawn()) : nullptr;
            if (FPlatformTime::Seconds() - StepStarted > 25.0)
            {
                Test->AddError(FString::Printf(TEXT("Timed out at step %d: %s"), Step, *Waiting));
                return true;
            }
            if (!State || !Mode || !Host) { return false; }
            const int32 Before = Step;
            const bool bDone = Advance();
            if (Step != Before)
            {
                UE_LOG(LogTemp, Display, TEXT("House play test passed step %d: %s"), Before, *Waiting);
                StepStarted = FPlatformTime::Seconds();
            }
            return bDone;
        }

    protected:
        /** True when the test is over. */
        virtual bool Advance() = 0;

        /** Held until the next press: a tap within a single frame would never reach the input action. */
        static void Press(APlayerController& Who, const FKey& Key = EKeys::E)
        {
            Release(Who, Key);
            Who.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
        }

        static void Release(APlayerController& Who, const FKey& Key = EKeys::E)
        {
            Who.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
        }

        /** On both ends, so a round trip takes twice the lag. */
        static void AddLag(const std::initializer_list<const TCHAR*> Settings = {TEXT("Net PktLag=60")})
        {
            for (const ENetMode Kind : {NM_ListenServer, NM_Client})
            {
                for (UWorld* World : FindWorlds(Kind))
                {
                    for (const TCHAR* Setting : Settings) { GEngine->Exec(World, Setting); }
                }
            }
        }

        static int32 LocalId(const UWorld* World)
        {
            const APlayerController* Local = World->GetFirstPlayerController();
            const APlayerState* PlayerState = Local ? Local->GetPlayerState<APlayerState>() : nullptr;
            return PlayerState && PlayerState->GetPlayerId() > 0 ? PlayerState->GetPlayerId() : INDEX_NONE;
        }

        UWorld* ClientOf(const int32 Id) const
        {
            UWorld* const* Found = Clients.FindByPredicate([Id](const UWorld* World) { return LocalId(World) == Id; });
            return Found ? *Found : nullptr;
        }

        AHouseController* Player(const int32 Id) const { return CastChecked<AHouseController>(ClientOf(Id)->GetFirstPlayerController()); }
        static AHouseHider* Kid(const UWorld* World, const int32 Id) { return World ? FindKid(World, Id) : nullptr; }

        bool Everywhere(const TFunctionRef<bool(UWorld*)> Check) const
        {
            for (UWorld* World : Clients)
            {
                if (!World->GetGameState<AHouseGameState>() || !Check(World)) { return false; }
            }
            return Check(Server);
        }

        /** On the server and on the kid's own machine, which would otherwise argue about it. */
        void PlaceKid(const int32 Id, const FVector& Feet) const
        {
            for (UWorld* World : {Server, ClientOf(Id)}) { Place(*Kid(World, Id), Feet); }
        }

        bool BonkAndCarry(const int32 Id)
        {
            AHouseHider* Target = Kid(Server, Id);
            PlaceKid(Id, FVector(900, -750, 0));
            Place(*Mom, FVector(760, -750, 0));
            const bool bBonked = Mode->Catch(Target);
            Mom->HandleCarryInteraction();
            return Test->TestTrue(TEXT("Mom bonks the kid and picks them up"), bBonked && Mom->CarriedKid == Target);
        }

        bool DropInPlaypen()
        {
            const AHouseCage* Cage = AHouseCage::FindAny(Server);
            if (Mom->CarriedKid)
            {
                const FVector Gate = Cage->GetActorTransform().TransformPosition({265, 0, 0});
                Place(*Mom, Gate);
                Mom->HandleCarryInteraction();
                return false;
            }
            if (Cage->HasPrisoner())
            {
                Place(*Mom, Cage->GetActorTransform().TransformPosition({500, 180, 0}));
                return true;
            }
            return false;
        }

        FAutomationTestBase* Test;
        TArray<UWorld*> Clients;
        UWorld* Server = nullptr;
        AHouseGameState* State = nullptr;
        AHouseGameMode* Mode = nullptr;
        AHouseController* Host = nullptr;
        AHouseSeeker* Mom = nullptr;
        FString Waiting = TEXT("the server starts");
        int32 Step = 0;
        bool bPressed = false;
        double StepStarted = FPlatformTime::Seconds();
    };
}

#endif
