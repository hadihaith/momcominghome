#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "HouseEditorTools.generated.h"

class UAnimBlueprint;
class UAnimMontage;
class UAnimSequence;
class UBlueprint;
class USoundCue;
class USoundWave;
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

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AddMantleWindow(UAnimMontage* Montage);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool AddMantleSlot(UAnimBlueprint* Blueprint);

    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool ConfigureDodgeRoll(UAnimSequence* Sequence, UAnimBlueprint* Blueprint);

    /** Rebuilds a cue as Modulator(pitch, volume) -> Random(no repeat) -> one wave player per wave. */
    UFUNCTION(BlueprintCallable, Category = "Editor|Mom's Coming Home")
    static bool BuildRandomSoundCue(USoundCue* Cue, const TArray<USoundWave*>& Waves, float PitchMin, float PitchMax,
        float VolumeMin, float VolumeMax, float FalloffDistance);
};
