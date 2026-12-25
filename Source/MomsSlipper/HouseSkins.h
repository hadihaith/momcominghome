#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

namespace HouseSkins
{
    void ApplyMomSkin(
        USkeletalMeshComponent* Mesh,
        UMaterialInterface* SolidMaterial,
        TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics);

    void ApplyKidSkin(
        USkeletalMeshComponent* Mesh,
        int32 SkinIndex,
        UMaterialInterface* SolidMaterial,
        TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics);

    /** Mom's spotted headscarf, knotted under the chin of a kid who has gone over to her side. Wants the baby's own body. */
    void TieHeadscarf(
        USkeletalMeshComponent* Body,
        UMaterialInterface* SolidMaterial,
        TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics);

    /** Something to stick things on a baby's face with: it moves with the head, starts at the neck, looks along +Y and is 100 high. */
    USceneComponent* MakeFace(USkeletalMeshComponent& Body);
}
