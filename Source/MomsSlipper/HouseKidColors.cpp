#include "HouseKidColors.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    struct FKidColor
    {
        const TCHAR* Name;
        FLinearColor Color;
    };

    // Ordered so that the first few kids to join are the easiest to tell apart.
    const FKidColor Palette[HouseKidColors::Count] = {
        {TEXT("Sky Blue"), FLinearColor(0.08f, 0.42f, 1.00f)},
        {TEXT("Coral Red"), FLinearColor(0.88f, 0.02f, 0.05f)},
        {TEXT("Sunny Yellow"), FLinearColor(1.00f, 0.62f, 0.02f)},
        {TEXT("Mint Green"), FLinearColor(0.16f, 0.86f, 0.34f)},
        {TEXT("Lavender Purple"), FLinearColor(0.38f, 0.17f, 0.95f)},
        {TEXT("Tangerine Orange"), FLinearColor(1.00f, 0.27f, 0.00f)},
        {TEXT("Bubblegum Pink"), FLinearColor(1.00f, 0.20f, 0.52f)},
        {TEXT("Teal"), FLinearColor(0.00f, 0.36f, 0.36f)},
    };
    /** The baby mesh's knitted outfit, skin and hair share one slot; the diaper has its own two. */
    const FName OutfitSlot(TEXT("Material_0"));
    const FName DiaperSlot(TEXT("Diaper_Cotton"));
    const FName WaistbandSlot(TEXT("Diaper_Waistband"));
    /** The diaper's imported material. */
    const FName DiaperColor(TEXT("BaseColorFactor"));
}

const TCHAR* HouseKidColors::GetName(const int32 Index)
{
    return Index == None || Index < 0 ? TEXT("Sage Green") : Palette[Index % Count].Name;
}

FLinearColor HouseKidColors::Get(const int32 Index)
{
    return Index == None || Index < 0 ? FLinearColor(0.27f, 0.38f, 0.29f) : Palette[Index % Count].Color;
}

void HouseKidColors::DyeOutfit(USkeletalMeshComponent& Body, UMaterialInterface* Outfit, const int32 Index)
{
    const int32 Slot = Body.GetMaterialIndex(OutfitSlot);
    if (!Outfit || Slot == INDEX_NONE)
    {
        return;
    }
    UMaterialInstanceDynamic* Dye = Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Slot));
    if (!Dye || Dye->Parent != Outfit)
    {
        Dye = UMaterialInstanceDynamic::Create(Outfit, &Body);
        Body.SetMaterial(Slot, Dye);
    }
    Dye->SetVectorParameterValue(TEXT("Color"), Get(Index));
    if (UMaterialInstanceDynamic* Band = Body.CreateAndSetMaterialInstanceDynamic(Body.GetMaterialIndex(WaistbandSlot)))
    {
        Band->SetVectorParameterValue(DiaperColor, Get(Index));
    }
    if (UMaterialInstanceDynamic* Cotton = Body.CreateAndSetMaterialInstanceDynamic(Body.GetMaterialIndex(DiaperSlot)))
    {
        Cotton->SetVectorParameterValue(DiaperColor, FMath::Lerp(FLinearColor(0.85f, 0.80f, 0.72f), Get(Index), 0.30f));
    }
}
