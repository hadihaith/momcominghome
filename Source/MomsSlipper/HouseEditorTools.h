#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "HouseEditorTools.generated.h"

class UAnimBlueprint;
class UAnimMontage;
class UAnimSequence;
class UBlueprint;
class USoundCue;
class USoundWave;
class USkeletalMesh;
class UStaticMesh;

UCLASS()
class UHouseEditorTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool WirePlayDead(UBlueprint* Blueprint);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool CompileHouseBlueprint(UBlueprint* Blueprint);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool BuildStaticFurnitureCollision(UStaticMesh* Mesh);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool WireRetargetedPose(UAnimBlueprint* Blueprint, UObject* Retargeter);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool SaveRoleBlueprintCopy(UBlueprint* Blueprint, const FString& Filename);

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
