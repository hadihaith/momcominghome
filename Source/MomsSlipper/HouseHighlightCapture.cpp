#include "HouseHighlightCapture.h"
#include "Async/Async.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HouseChaosEvents.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSteam.h"
#include "HouseToast.h"
#include "HouseTutorial.h"
#include "HouseWorldRegistry.h"
#include "ImageUtils.h"
#include "MaterialShared.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHIGPUReadback.h"
#include "RenderingThread.h"
#include "SceneView.h"
#include "Slate/WidgetRenderer.h"
#include "TextureResource.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace HousePolaroidInternal
{
    const AHouseCharacter* FindCharacter(const UWorld& World, const int32 PlayerId)
    {
        const auto Search = [PlayerId](const auto& People) -> const AHouseCharacter*
        {
            for (const AHouseCharacter* Each : People)
            {
                if (const APlayerState* Player = Each->GetPlayerState(); Player && Player->GetPlayerId() == PlayerId) { return Each; }
            }
            return nullptr;
        };
        const AHouseCharacter* Kid = PlayerId == INDEX_NONE ? nullptr : Search(UHouseWorldRegistry::Get<AHouseHider>(&World));
        return Kid || PlayerId == INDEX_NONE ? Kid : Search(UHouseWorldRegistry::Get<AHouseSeeker>(&World));
    }

    int32 GetId(const AHouseCharacter* Character)
    {
        const APlayerState* Player = Character ? Character->GetPlayerState() : nullptr;
        return Player ? Player->GetPlayerId() : INDEX_NONE;
    }

    /** Stands in for the bounced light, which takes many frames to gather: without it whoever has a lamp behind them is black. */
    constexpr FLinearColor Fill{1.8f, 1.5f, 1.2f};
    /** With the lights out the camera flashes: this many times more fill on top. */
    constexpr float FlashFill = 5.f;

    /** How brightly this player's own eyes have the house right now. */
    float GetExposure(const UWorld& World)
    {
        ULocalPlayer* Local = World.GetFirstLocalPlayerFromController();
        FViewport* Screen = Local && Local->ViewportClient ? Local->ViewportClient->Viewport : nullptr;
        if (!Screen)
        {
            return 1.f;
        }
        FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(Screen, World.Scene, Local->ViewportClient->EngineShowFlags));
        FVector Location;
        FRotator Rotation;
        const FSceneView* Eyes = Local->CalcSceneView(&Family, Location, Rotation, Screen);
        const float Exposure = Eyes ? Eyes->GetLastEyeAdaptationExposure() : 0.f;
        return Exposure > 0.f ? Exposure : 1.f;
    }

    /** A picture on its way back from the graphics card, which nobody waits for. */
    struct FFetch
    {
        FRHIGPUTextureReadback Readback{TEXT("HousePolaroid")};
        TArray<FColor> Pixels;
        FIntPoint Size = FIntPoint::ZeroValue;
        std::atomic<bool> bDone = false;
    };

    void Collect(const TSharedRef<FFetch, ESPMode::ThreadSafe>& Fetch)
    {
        ENQUEUE_RENDER_COMMAND(HousePolaroidCollect)([Fetch](FRHICommandListImmediate&)
        {
            if (Fetch->bDone || !Fetch->Readback.IsReady())
            {
                return;
            }
            int32 Pitch = 0;
            if (const FColor* Row = static_cast<const FColor*>(Fetch->Readback.Lock(Pitch)))
            {
                Fetch->Pixels.Reserve(Fetch->Size.X * Fetch->Size.Y);
                for (int32 Y = 0; Y < Fetch->Size.Y; ++Y, Row += Pitch) { Fetch->Pixels.Append(Row, Fetch->Size.X); }
            }
            Fetch->Readback.Unlock();
            Fetch->bDone = true;
        });
    }
}

AHousePolaroidCamera::AHousePolaroidCamera()
{
    PrimaryActorTick.bCanEverTick = false;
    Lens = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Lens"));
    SetRootComponent(Lens);
    Lens->PrimaryComponentTick.bCanEverTick = false;
    Lens->bCaptureEveryFrame = false;
    Lens->bCaptureOnMovement = false;
    Lens->bExcludeFromSceneTextureExtents = true;
    Lens->CaptureSource = SCS_FinalColorLDR;
    Lens->FOVAngle = HouseHighlightTuning::FieldOfView;

    // One photo has no frames before it: nothing to blur, and no bounced light gathered over time.
    FPostProcessSettings& Look = Lens->PostProcessSettings;
    Look.bOverride_MotionBlurAmount = true;
    Look.MotionBlurAmount = 0.f;
    Look.bOverride_DynamicGlobalIlluminationMethod = true;
    Look.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Look.bOverride_ReflectionMethod = true;
    Look.ReflectionMethod = EReflectionMethod::None;
    Look.bOverride_VignetteIntensity = true;
    Look.VignetteIntensity = 0.f;
    // The engine exposes such a view at 1 whatever its settings say. The tint is the dial that works.
    Look.bOverride_SceneColorTint = true;
}

void AHousePolaroidCamera::Snap(const FTransform& From, UTextureRenderTarget2D& Photo)
{
    Lens->SetWorldTransform(From);
    if (!FApp::CanEverRender())
    {
        return;
    }
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
    const float Flash = Chaos ? Chaos->GetDarkness() : 0.f;
    Lens->SkylightScale = HousePolaroidInternal::Fill * (1.f + HousePolaroidInternal::FlashFill * Flash);
    Lens->PostProcessSettings.SceneColorTint = FLinearColor::White * HousePolaroidInternal::GetExposure(*GetWorld());
    Lens->TextureTarget = &Photo;
    Lens->CaptureScene();
    Lens->TextureTarget = nullptr;
}

void AHousePolaroidCamera::SeeEverything()
{
    Lens->FOVAngle = 115.f;
    Lens->ShowFlags.SetDistanceCulledPrimitives(true);
}

UHouseHighlightCaptureSubsystem::UHouseHighlightCaptureSubsystem()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Print(TEXT("/Game/House/Materials/M_Polaroid"));
    PrintMaterial = Print.Object;
    Polaroids.SetNum(HouseHighlightTuning::Slots);
}

UHouseHighlightCaptureSubsystem* UHouseHighlightCaptureSubsystem::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UHouseHighlightCaptureSubsystem>() : nullptr;
}

void UHouseHighlightCaptureSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (World.GetNetMode() == NM_ListenServer || World.GetNetMode() == NM_Client)
    {
        Prepare();
    }
}

void UHouseHighlightCaptureSubsystem::Deinitialize()
{
    Reset();
    Super::Deinitialize();
}

void UHouseHighlightCaptureSubsystem::Prepare()
{
    if (!Camera)
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags |= RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Camera = GetWorld()->SpawnActor<AHousePolaroidCamera>(Params);
    }
    for (FHousePolaroid& Each : Polaroids)
    {
        if (Each.Photo) { continue; }
        Each.Photo = NewObject<UTextureRenderTarget2D>(this);
        Each.Photo->RenderTargetFormat = RTF_RGBA8_SRGB;
        Each.Photo->ClearColor = FLinearColor::Black;
        // On the fridge it is shown much smaller than it was taken.
        Each.Photo->bAutoGenerateMips = true;
        Each.Photo->InitAutoFormat(HouseHighlightTuning::PhotoWidth, HouseHighlightTuning::PhotoHeight);
        Each.Photo->UpdateResourceImmediate(true);
        if (PrintMaterial)
        {
            Each.Print = UMaterialInstanceDynamic::Create(PrintMaterial, this);
            Each.Print->SetTextureParameterValue(TEXT("Photo"), Each.Photo);
        }
    }
}

void UHouseHighlightCaptureSubsystem::WarmUp()
{
    if (!FApp::CanEverRender())
    {
        return;
    }
    const bool bWasPrepared = Camera != nullptr;
    Prepare();
    LastPhotoAt = GetWorld()->GetTimeSeconds();
    Camera->SeeEverything();
    // Straight down from above, with the yard and the basement in the picture.
    Camera->Snap(FTransform(FRotator(-90.0, 0.0, 0.0), FVector(800.0, 600.0, 5200.0)), *Polaroids[0].Photo);
    Reset();
    if (bWasPrepared) { Prepare(); }
}

void UHouseHighlightCaptureSubsystem::StartNewRound()
{
    Reel.Reset();
    if (const UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(Shutter); }
    for (FHousePolaroid& Each : Polaroids)
    {
        Each.bTaken = false;
        Each.Saved = EHousePolaroidSave::None;
        Each.Moment = FHouseHighlightMoment();
        Each.Star = FHousePlayerSummary();
    }
}

void UHouseHighlightCaptureSubsystem::Reset()
{
    StartNewRound();
    for (FHousePolaroid& Each : Polaroids)
    {
        Each.Photo = nullptr;
        Each.Print = nullptr;
    }
    if (Camera)
    {
        Camera->Destroy();
        Camera = nullptr;
    }
}

void UHouseHighlightCaptureSubsystem::Report(const UWorld* World, const EHouseHighlight Kind, const AHouseCharacter* Subject, const AHouseCharacter* Partner,
    const FVector& Spot, const FVector& Facing)
{
    UHouseHighlightCaptureSubsystem* Self = World && World->GetNetMode() != NM_Client ? Get(World) : nullptr;
    AHouseGameState* State = Self ? World->GetGameState<AHouseGameState>() : nullptr;
    if (!State || (State->Round.Phase != EHousePhase::Hunt && State->Round.Phase != EHousePhase::Chaos) || UHouseTutorialDirector::Get(World))
    {
        return;
    }
    FHouseHighlightMoment Moment;
    Moment.Kind = Kind;
    Moment.Round = static_cast<uint8>(State->Round.RoundNumber);
    Moment.Yaw = FRotator::CompressAxisToByte(Facing.Rotation().Yaw);
    Moment.SubjectId = HousePolaroidInternal::GetId(Subject);
    Moment.PartnerId = HousePolaroidInternal::GetId(Partner);
    Moment.Spot = Spot;
    Moment.At = State->GetServerWorldTimeSeconds();
    if (Self->Reel.Offer(Moment))
    {
        State->NetMulticast_CaptureHighlightMoment(Moment);
    }
}

bool UHouseHighlightCaptureSubsystem::IsThisRound(const FHouseHighlightMoment& Moment) const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return State && Moment.Round == static_cast<uint8>(State->Round.RoundNumber);
}

void UHouseHighlightCaptureSubsystem::Receive(const FHouseHighlightMoment& Moment)
{
    UWorld* World = GetWorld();
    if (World->GetNetMode() == NM_DedicatedServer || !Polaroids.IsValidIndex(Moment.Slot) || Moment.Kind >= EHouseHighlight::Count || !IsThisRound(Moment))
    {
        return;
    }
    if (World->GetNetMode() == NM_Client && Polaroids.ContainsByPredicate([&Moment](const FHousePolaroid& Each) { return Each.bTaken && Each.Moment.Round != Moment.Round; }))
    {
        StartNewRound();
    }
    Prepare();
    // The network may bring two moments closer together than they were.
    const double Wait = LastPhotoAt + HouseHighlightTuning::Cooldown - World->GetTimeSeconds();
    World->GetTimerManager().SetTimer(Shutter, FTimerDelegate::CreateUObject(this, &ThisClass::TakePhoto, Moment),
        FMath::Max(HouseHighlights::GetInfo(Moment.Kind).Delay, static_cast<float>(Wait)), false);
}

void UHouseHighlightCaptureSubsystem::TakePhoto(const FHouseHighlightMoment Moment)
{
    using namespace HousePolaroidInternal;
    if (!IsThisRound(Moment) || !Camera)
    {
        return;
    }
    const UWorld& World = *GetWorld();
    FHousePolaroidFraming Framing = HouseHighlights::Frame(FindCharacter(World, Moment.SubjectId), FindCharacter(World, Moment.PartnerId), Moment.Spot, Moment.GetFacing());
    Framing.bTiltLeft = (Moment.Slot + Moment.Round) % 2 == 1;

    FHousePolaroid& Polaroid = Polaroids[Moment.Slot];
    LastPhotoAt = World.GetTimeSeconds();
    Camera->Snap(HouseHighlights::ComputePolaroidCameraTransform(World, Framing), *Polaroid.Photo);

    const int32 StarId = HouseHighlights::GetInfo(Moment.Kind).bPartnerStars ? Moment.PartnerId : Moment.SubjectId;
    const TObjectPtr<APlayerState>* Star = World.GetGameState()->PlayerArray.FindByPredicate([StarId](const APlayerState* Each) { return Each && Each->GetPlayerId() == StarId; });
    const AHousePlayerState* Known = Star ? Cast<AHousePlayerState>(Star->Get()) : nullptr;
    Polaroid.Star = Known ? Known->Summarize() : FHousePlayerSummary();
    Polaroid.Moment = Moment;
    Polaroid.Saved = EHousePolaroidSave::None;
    Polaroid.bTaken = true;
}

TArray<int32> UHouseHighlightCaptureSubsystem::GetTaken() const
{
    TArray<int32> Taken;
    for (int32 Slot = 0; Slot < Polaroids.Num(); ++Slot)
    {
        if (Polaroids[Slot].bTaken && IsThisRound(Polaroids[Slot].Moment)) { Taken.Add(Slot); }
    }
    Taken.Sort([this](const int32 A, const int32 B) { return Polaroids[A].Moment.At < Polaroids[B].Moment.At; });
    return Taken;
}

FString UHouseHighlightCaptureSubsystem::GetFolder() { return FPaths::ProjectSavedDir() / TEXT("Screenshots/Polaroids"); }

TArray<uint8> UHouseHighlightCaptureSubsystem::MakeRgb(const TConstArrayView<FColor> Pixels, const FIntPoint Size)
{
    TArray<uint8> Rgb;
    if (Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
    {
        return Rgb;
    }
    Rgb.Reserve(Pixels.Num() * 3);
    for (const FColor& Pixel : Pixels) { Rgb.Append({Pixel.R, Pixel.G, Pixel.B}); }
    return Rgb;
}

bool UHouseHighlightCaptureSubsystem::WritePng(const FString& File, const TConstArrayView<FColor> Pixels, const FIntPoint Size)
{
    if (Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
    {
        return false;
    }
    TArray<FColor> Opaque(Pixels);
    for (FColor& Pixel : Opaque) { Pixel.A = 255; }
    TArray64<uint8> Packed;
    return FImageUtils::CompressImage(Packed, TEXT("png"), FImageView(Opaque.GetData(), Size.X, Size.Y)) && FFileHelper::SaveArrayToFile(Packed, *File);
}

bool UHouseHighlightCaptureSubsystem::Save(const int32 Slot, const TSharedRef<SWidget>& Card, const FVector2D CardSize, const float Scale)
{
    using namespace HousePolaroidInternal;
    if (!Polaroids.IsValidIndex(Slot) || !Polaroids[Slot].bTaken || (Polaroids[Slot].Saved != EHousePolaroidSave::None && Polaroids[Slot].Saved != EHousePolaroidSave::Failed))
    {
        return false;
    }
    const double TakenAt = Polaroids[Slot].Moment.At;
    if (!FApp::CanEverRender())
    {
        FinishSave(Slot, TakenAt, EHousePolaroidSave::Failed, FString());
        return true;
    }
    Polaroids[Slot].Saved = EHousePolaroidSave::Saving;

#if WITH_EDITOR
    // Slate leaves out whatever has no shaders yet, and the editor only compiles them once something is drawn with them.
    if (FMaterialResource* Shaders = PrintMaterial ? PrintMaterial->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr)
    {
        Shaders->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        Shaders->FinishCompilation();
    }
#endif
    const FIntPoint Size(FMath::RoundToInt32(CardSize.X * Scale), FMath::RoundToInt32(CardSize.Y * Scale));
    UTextureRenderTarget2D* Sheet = NewObject<UTextureRenderTarget2D>(this);
    // Slate writes finished sRGB values, which the target must not encode a second time.
    Sheet->TargetGamma = 1.f;
    Sheet->InitCustomFormat(Size.X, Size.Y, PF_B8G8R8A8, true);
    Sheet->UpdateResourceImmediate(true);
    FWidgetRenderer* Renderer = new FWidgetRenderer(true);
    Renderer->DrawWidget(Sheet, Card, Scale, FVector2D(Size), 0.f);
    BeginCleanup(Renderer);

    const TSharedRef<FFetch, ESPMode::ThreadSafe> Fetch = MakeShared<FFetch, ESPMode::ThreadSafe>();
    Fetch->Size = Size;
    ENQUEUE_RENDER_COMMAND(HousePolaroidFetch)([Fetch, Resource = Sheet->GameThread_GetRenderTargetResource()](FRHICommandListImmediate& RHICmdList)
    {
        FRHITexture* Texture = Resource->GetRenderTargetTexture();
        RHICmdList.Transition(FRHITransitionInfo(Texture, ERHIAccess::Unknown, ERHIAccess::CopySrc));
        Fetch->Readback.EnqueueCopy(RHICmdList, Texture, FIntVector::ZeroValue, 0, FIntVector::ZeroValue);
        RHICmdList.Transition(FRHITransitionInfo(Texture, ERHIAccess::CopySrc, ERHIAccess::SRVMask));
    });
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Slot, TakenAt, Fetch](float)
    {
        if (!Fetch->bDone)
        {
            Collect(Fetch);
            return true;
        }
        Keep(Slot, TakenAt, MoveTemp(Fetch->Pixels), Fetch->Size);
        return false;
    }));
    return true;
}

void UHouseHighlightCaptureSubsystem::Keep(const int32 Slot, const double TakenAt, TArray<FColor> Pixels, const FIntPoint Size)
{
    // Trying things out in the editor is nothing for the player's own Steam library.
    if (!GetWorld()->IsPlayInEditor() && HouseSteam::AddScreenshot(MakeRgb(Pixels, Size), Size))
    {
        FinishSave(Slot, TakenAt, EHousePolaroidSave::Steam, FString());
        return;
    }
    const FString File = GetFolder() / FString::Printf(TEXT("Polaroid_%s_%d.png"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S")), Slot + 1);
    Async(EAsyncExecution::ThreadPool, [Self = TWeakObjectPtr<UHouseHighlightCaptureSubsystem>(this), Slot, TakenAt, Pixels = MoveTemp(Pixels), Size, File]
    {
        const EHousePolaroidSave Result = WritePng(File, Pixels, Size) ? EHousePolaroidSave::File : EHousePolaroidSave::Failed;
        AsyncTask(ENamedThreads::GameThread, [Self, Slot, TakenAt, Result, File]
        {
            if (Self.IsValid()) { Self->FinishSave(Slot, TakenAt, Result, File); }
        });
    });
}

void UHouseHighlightCaptureSubsystem::FinishSave(const int32 Slot, const double TakenAt, const EHousePolaroidSave Result, const FString& File)
{
    // Another photo may hang there by now.
    if (Polaroids[Slot].bTaken && Polaroids[Slot].Moment.At == TakenAt) { Polaroids[Slot].Saved = Result; }
    UE_LOG(LogTemp, Display, TEXT("Polaroid %d: %s"), Slot + 1, Result == EHousePolaroidSave::Steam ? TEXT("in Steam's screenshots") : File.IsEmpty() ? TEXT("could not be saved") : *File);
    UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(GetWorld());
    if (!Toasts || Result == EHousePolaroidSave::Steam)
    {
        // Steam shows a note of its own.
        return;
    }
    if (Result == EHousePolaroidSave::File)
    {
        // Without the rest of the path, which has the player's name in it.
        Toasts->Show({TEXT("POLAROID SAVED"), FPaths::GetCleanFilename(File), TEXT("Saved/Screenshots/Polaroids"), EHouseIcon::House, HouseHud::Gold});
    }
    else
    {
        Toasts->ShowNotice(TEXT("That Polaroid could not be saved"));
    }
}
