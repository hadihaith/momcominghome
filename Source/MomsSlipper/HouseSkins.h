#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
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
}
