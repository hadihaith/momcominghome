#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "HouseEditorTools.generated.h"

class UAnimBlueprint;
class UAnimMontage;
class UAnimSequence;
class UBlueprint;
class USoundCue;
class USoundWave;
class UMaterial;
class UWorld;
class USkeletalMesh;
class UStaticMesh;

UCLASS()
class UHouseEditorTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool CompileHouseBlueprint(UBlueprint* Blueprint);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool BuildStaticFurnitureCollision(UStaticMesh* Mesh);

    /**
     * Makes an imported mesh ready to ship: one simple collision shape ("box", "sphere" or "hull"; "none" leaves it without)
     * and, when it has more than DenseTriangles, two reduced detail levels. Works in a commandlet, where
     * StaticMeshEditorSubsystem does not exist.
     */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool StandardizeStaticMesh(UStaticMesh* Mesh, const FString& Collision, int32 DenseTriangles = 1500);

    /**
     * Lets a script clear and rebuild a material that C++ refers to. The engine keeps everything such a material owns alive for
     * good, and refuses to delete a node in that state.
     */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static void ReleaseMaterialNodes(UMaterial* Material);

    /** Simple collision shapes a mesh has, for validation. */
    UFUNCTION(BlueprintPure, Category = "Editor|Mom's Coming Home")
    static int32 CountSimpleCollision(const UStaticMesh* Mesh);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool WireRetargetedPose(UAnimBlueprint* Blueprint, UObject* Retargeter);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool SaveRoleBlueprintCopy(UBlueprint* Blueprint, const FString& Filename);

    /**
     * Builds the navmeshes of a loaded level from scratch, for kids and for Mom, with the kids' shortcuts: over the furniture,
     * down the laundry chute and off the trampoline. Needs a full editor, because it traces. The caller saves the level.
     */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool BuildHouseNavigation(UWorld* World, const FVector& Min, const FVector& Max);

    /**
     * How the props of a loaded level stand: for each group of actors that moves as one, given back to back in Actors with their
     * sizes in Sizes, the air under it in cm (negative when it is sunk in, 400 with nothing below) and what it stands on.
     * Measured on the triangles that are drawn. See HouseMapAudit.h.
     */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool MeasureStands(UWorld* World, const TArray<AActor*>& Actors, const TArray<int32>& Sizes, TArray<double>& Gaps, TArray<double>& Bottoms,
        TArray<AActor*>& On, TArray<bool>& Touching);

    /** Every gap in the floors a body could fall through, one line each. Needs a full editor, because it traces. */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static TArray<FString> FindFloorHoles(UWorld* World, double Spacing);

    /** The space the lamps of each room light, in the order of their bits in AHouseGameState::GetRoomLightMask. */
    UFUNCTION(BlueprintPure, Category = "Editor|Mom's Coming Home")
    static TArray<FBox> GetRoomSpaces();

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AuthorMantleRoot(UAnimSequence* Sequence);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AuthorCarryPose(UAnimSequence* Output, const UAnimSequence* Lift, const UAnimSequence* Idle);

    /**
     * Rewrites Output as one of the comedic emotes, posed on top of the mannequin's idle.
     * Kinds are listed in HouseEditorTools.cpp (EmoteKinds) and Scripts/create_emotes.py.
     */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AuthorEmote(UAnimSequence* Output, const UAnimSequence* Idle, const FString& Kind);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AddMantleWindow(UAnimMontage* Montage);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AddMantleSlot(UAnimBlueprint* Blueprint);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool ConfigureDodgeRoll(UAnimSequence* Sequence, UAnimBlueprint* Blueprint);

    /** Sets when each detail level takes over, and the most detailed one the game may use. */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool SetLodRange(USkeletalMesh* Mesh, const TArray<float>& ScreenSizes, int32 MinimumLod);

    /** Rebuilds a cue as Modulator(pitch, volume) -> Random(no repeat) -> one wave player per wave. */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool BuildRandomSoundCue(USoundCue* Cue, const TArray<USoundWave*>& Waves, float PitchMin, float PitchMax,
        float VolumeMin, float VolumeMax, float FalloffDistance);
};
