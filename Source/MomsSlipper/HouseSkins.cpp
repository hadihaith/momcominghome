#include "HouseSkins.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
    void ClearCosmetics(TArray<TObjectPtr<UStaticMeshComponent>>& Cosmetics)
    {
        for (UStaticMeshComponent* Comp : Cosmetics)
        {
            if (IsValid(Comp))
            {
                Comp->DestroyComponent();
            }
        }
        Cosmetics.Empty();
    }

    void TintMannequinSlot(
        USkeletalMeshComponent* Mesh,
        int32 SlotIndex,
        const FLinearColor& PaintTint,
        float Metallic,
        float Roughness,
        const FLinearColor* LogoTint = nullptr)
    {
        if (!Mesh || SlotIndex >= Mesh->GetNumMaterials())
        {
            return;
        }
        UMaterialInstanceDynamic* Dyn = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(SlotIndex));
        if (!Dyn)
        {
            if (UMaterialInterface* BaseMat = Mesh->GetMaterial(SlotIndex))
            {
                Dyn = Mesh->CreateDynamicMaterialInstance(SlotIndex, BaseMat);
            }
        }
        if (!Dyn)
        {
            return;
        }
        Dyn->SetVectorParameterValue(TEXT("Paint Tint"), PaintTint);
        Dyn->SetScalarParameterValue(TEXT("MetalPaintMetallic"), Metallic);
        Dyn->SetScalarParameterValue(TEXT("MetalPaintRoughness"), Roughness);
        if (LogoTint)
        {
            Dyn->SetVectorParameterValue(TEXT("LogoTint"), *LogoTint);
        }
    }

    void AddPart(
        USkeletalMeshComponent* Mesh,
        const FName SocketName,
        UStaticMesh* Shape,
        UMaterialInterface* SolidMat,
        const FLinearColor& Color,
        float Roughness,
        const FVector& Loc,
        const FRotator& Rot,
        const FVector& Scale,
        TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics)
    {
        AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
        if (!Owner || !Shape)
        {
            return;
        }
        UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
        if (!Part)
        {
            return;
        }
        Part->SetStaticMesh(Shape);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(true);
        if (SolidMat)
        {
            if (UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(SolidMat, Part))
            {
                Dyn->SetVectorParameterValue(TEXT("Color"), Color);
                Dyn->SetScalarParameterValue(TEXT("Roughness"), Roughness);
                Part->SetMaterial(0, Dyn);
            }
        }
        Part->SetupAttachment(Mesh, SocketName);
        Part->SetRelativeLocation(Loc);
        Part->SetRelativeRotation(Rot);
        Part->SetRelativeScale3D(Scale);
        Part->RegisterComponent();
        Part->SetVisibility(Mesh->IsVisible());
        OutCosmetics.Add(Part);
    }

    UStaticMesh* LoadBasicShape(const TCHAR* Path)
    {
        return LoadObject<UStaticMesh>(nullptr, Path);
    }
}

void HouseSkins::ApplyMomSkin(
    USkeletalMeshComponent* Mesh,
    UMaterialInterface* SolidMaterial,
    TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics)
{
    ClearCosmetics(OutCosmetics);
    if (!Mesh)
    {
        return;
    }

    // Berry Crimson & Warm Cream outfit
    TintMannequinSlot(Mesh, 0, FLinearColor(0.76f, 0.09f, 0.24f), 0.04f, 0.68f);
    TintMannequinSlot(Mesh, 1, FLinearColor(0.96f, 0.87f, 0.76f), 0.0f, 0.75f);

    UStaticMesh* Sphere = LoadBasicShape(TEXT("/Engine/BasicShapes/Sphere"));
    UStaticMesh* Cube = LoadBasicShape(TEXT("/Engine/BasicShapes/Cube"));
    UStaticMesh* Cylinder = LoadBasicShape(TEXT("/Engine/BasicShapes/Cylinder"));

    const FLinearColor HairColor(0.11f, 0.06f, 0.04f);
    const FLinearColor CurlerColor(0.95f, 0.22f, 0.58f);
    const FLinearColor BrowColor(0.06f, 0.03f, 0.02f);
    const FLinearColor GoldColor(0.92f, 0.74f, 0.24f);
    const FLinearColor LensColor(0.72f, 0.90f, 0.98f);
    const FLinearColor ApronColor(0.97f, 0.95f, 0.90f);
    const FLinearColor PocketColor(0.92f, 0.34f, 0.48f);

    const FName HeadSocket(TEXT("head"));
    const FName SpineSocket(TEXT("spine_03"));

    // Hair cap + top bun
    AddPart(Mesh, HeadSocket, Sphere, SolidMaterial, HairColor, 0.78f,
        FVector(13.5f, -1.5f, 0.f), FRotator::ZeroRotator, FVector(0.21f, 0.23f, 0.22f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Sphere, SolidMaterial, HairColor, 0.78f,
        FVector(23.5f, -5.5f, 0.f), FRotator::ZeroRotator, FVector(0.14f, 0.14f, 0.14f), OutCosmetics);

    // Hot pink hair curlers
    AddPart(Mesh, HeadSocket, Cylinder, SolidMaterial, CurlerColor, 0.45f,
        FVector(14.5f, 1.5f, -10.5f), FRotator(0.f, 0.f, 90.f), FVector(0.055f, 0.055f, 0.08f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Cylinder, SolidMaterial, CurlerColor, 0.45f,
        FVector(14.5f, 1.5f, 10.5f), FRotator(0.f, 0.f, 90.f), FVector(0.055f, 0.055f, 0.08f), OutCosmetics);

    // Angry eyebrows (V-slanted in the X-Z face plane)
    AddPart(Mesh, HeadSocket, Cube, SolidMaterial, BrowColor, 0.85f,
        FVector(12.2f, 10.6f, -3.6f), FRotator(20.f, 0.f, 0.f), FVector(0.016f, 0.018f, 0.052f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Cube, SolidMaterial, BrowColor, 0.85f,
        FVector(12.2f, 10.6f, 3.6f), FRotator(-20.f, 0.f, 0.f), FVector(0.016f, 0.018f, 0.052f), OutCosmetics);

    // Gold reading glasses + pale blue lenses + bridge
    AddPart(Mesh, HeadSocket, Cylinder, SolidMaterial, GoldColor, 0.25f,
        FVector(9.4f, 10.9f, -3.6f), FRotator(0.f, 0.f, 90.f), FVector(0.058f, 0.058f, 0.014f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Cylinder, SolidMaterial, GoldColor, 0.25f,
        FVector(9.4f, 10.9f, 3.6f), FRotator(0.f, 0.f, 90.f), FVector(0.058f, 0.058f, 0.014f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Cylinder, SolidMaterial, LensColor, 0.15f,
        FVector(9.4f, 11.1f, -3.6f), FRotator(0.f, 0.f, 90.f), FVector(0.045f, 0.045f, 0.016f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Cylinder, SolidMaterial, LensColor, 0.15f,
        FVector(9.4f, 11.1f, 3.6f), FRotator(0.f, 0.f, 90.f), FVector(0.045f, 0.045f, 0.016f), OutCosmetics);
    AddPart(Mesh, HeadSocket, Cube, SolidMaterial, GoldColor, 0.25f,
        FVector(9.6f, 11.2f, 0.f), FRotator::ZeroRotator, FVector(0.012f, 0.012f, 0.032f), OutCosmetics);

    // Kitchen apron + pocket
    AddPart(Mesh, SpineSocket, Cube, SolidMaterial, ApronColor, 0.82f,
        FVector(-4.0f, 13.0f, 0.f), FRotator::ZeroRotator, FVector(0.44f, 0.035f, 0.28f), OutCosmetics);
    AddPart(Mesh, SpineSocket, Cube, SolidMaterial, PocketColor, 0.72f,
        FVector(-11.0f, 14.8f, 0.f), FRotator::ZeroRotator, FVector(0.13f, 0.025f, 0.15f), OutCosmetics);
}

void HouseSkins::ApplyKidSkin(
    USkeletalMeshComponent* Mesh,
    int32 SkinIndex,
    UMaterialInterface* SolidMaterial,
    TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics)
{
    ClearCosmetics(OutCosmetics);
    if (!Mesh || !Mesh->GetSkeletalMeshAsset())
    {
        return;
    }

    const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    const TArray<FTransform>& BonePoses = Skeleton.GetRefBonePose();
    TArray<FTransform> RestPose;
    RestPose.Reserve(BonePoses.Num());
    for (int32 Index = 0; Index < BonePoses.Num(); ++Index)
    {
        const int32 Parent = Skeleton.GetParentIndex(Index);
        RestPose.Add(Parent == INDEX_NONE ? BonePoses[Index] : BonePoses[Index] * RestPose[Parent]);
    }

    UStaticMesh* Sphere = LoadBasicShape(TEXT("/Engine/BasicShapes/Sphere"));
    auto Position = [&Skeleton, &RestPose](FName Bone)
    {
        const int32 Index = Skeleton.FindBoneIndex(Bone);
        return RestPose.IsValidIndex(Index) ? RestPose[Index].GetLocation() : FVector::ZeroVector;
    };
    auto Sculpt = [&](FName Bone, const FLinearColor& Color, const FVector& Center, const FVector& Size,
        const FRotator& ShapeRotation = FRotator::ZeroRotator, float Roughness = 0.75f)
    {
        const int32 Index = Skeleton.FindBoneIndex(Bone);
        if (RestPose.IsValidIndex(Index))
        {
            const FTransform& Rest = RestPose[Index];
            AddPart(Mesh, Bone, Sphere, SolidMaterial, Color, Roughness, Rest.InverseTransformPosition(Center),
                (Rest.GetRotation().Inverse() * ShapeRotation.Quaternion()).Rotator(), Size / 100.0, OutCosmetics);
        }
    };
    auto Limb = [&](FName Start, FName End, const FLinearColor& Color, double Width)
    {
        const FVector A = Position(Start);
        const FVector Axis = Position(End) - A;
        if (!Axis.IsNearlyZero())
        {
            Sculpt(Start, Color, A + Axis * 0.49, {Width, Width, Axis.Size() + Width * 0.62},
                FRotationMatrix::MakeFromZ(Axis).Rotator());
        }
    };

    static const FLinearColor SkinTones[] = {
        {0.74f, 0.40f, 0.28f}, {0.38f, 0.18f, 0.10f}, {0.64f, 0.31f, 0.17f},
        {0.86f, 0.51f, 0.38f}, {0.53f, 0.25f, 0.15f}, {0.26f, 0.113f, 0.058f}
    };
    static const FLinearColor TopColors[] = {
        {0.10f, 0.45f, 0.70f}, {0.18f, 0.66f, 0.40f}, {0.50f, 0.29f, 0.69f},
        {0.89f, 0.57f, 0.16f}, {0.76f, 0.25f, 0.38f}, {0.10f, 0.59f, 0.59f}
    };
    const int32 Variant = static_cast<uint32>(SkinIndex) % UE_ARRAY_COUNT(SkinTones);
    const FLinearColor Skin = SkinTones[Variant];
    const FLinearColor Shirt = TopColors[Variant];
    const FLinearColor Cloth(0.84f, 0.87f, 0.82f);
    const FLinearColor Trim(0.53f, 0.75f, 0.78f);
    const FLinearColor Cheek = FMath::Lerp(Skin, FLinearColor(0.80f, 0.22f, 0.24f), 0.42f);
    const FLinearColor Hair = Skin * 0.23f;
    const FName Head(TEXT("head"));
    const FName PelvisBone(TEXT("pelvis"));
    const FName Torso(TEXT("spine_03"));
    const FVector Face = Position(Head) + FVector(0, 3, 11);
    const FVector Waist = Position(PelvisBone) + FVector(0, 0, -2);
    const FVector Chest = Position(Torso) + FVector(0, 3, -4);

    Sculpt(Head, Skin, Face, {45, 42, 48});
    Sculpt(Head, Skin, Face + FVector(0, 20, -4), {8, 8, 7});
    Sculpt(Head, Shirt, Face + FVector(0, 19.5, -12), {13, 6, 8});
    Sculpt(Head, Cloth, Face + FVector(0, 23, -12), {5, 4, 5});
    Sculpt(Head, Hair, Face + FVector(2, 0, 23), {13, 11, 9}, FRotator(0, 26, -25));
    Sculpt(Head, Hair, Face + FVector(6, 3, 25), {9, 8, 10}, FRotator(0, 18, -30));
    for (int32 Side : {-1, 1})
    {
        Sculpt(Head, Skin, Face + FVector(Side * 21.5, -0.5, -4), {9, 10, 13});
        Sculpt(Head, Cheek, Face + FVector(Side * 14, 15, -7), {10, 4.6, 6});
        Sculpt(Head, Cloth, Face + FVector(Side * 8.5, 19, 4), {9, 6.3, 10}, FRotator::ZeroRotator, 0.34f);
        Sculpt(Head, FLinearColor(0.027f, 0.018f, 0.017f), Face + FVector(Side * 8.5, 22, 4),
            {5.9, 2.8, 7.7}, FRotator::ZeroRotator, 0.26f);
        Sculpt(Head, FLinearColor::White, Face + FVector(Side * 8.5 - 1, 23.3, 6), {1.8, 1.4, 1.8});
    }

    Sculpt(Torso, Shirt, Chest, {43, 34, 45});
    Sculpt(Torso, Cloth, Chest + FVector(0, 15, 9), {20, 6, 20});
    Sculpt(Torso, Shirt, Chest + FVector(0, 18, 8), {7, 2.5, 6});
    Sculpt(PelvisBone, Cloth, Waist, {45, 37, 27});
    Sculpt(PelvisBone, Trim, Waist + FVector(0, 0, 8), {46, 38, 8});
    for (int32 Side : {-1, 1})
    {
        Sculpt(PelvisBone, Trim, Waist + FVector(Side * 13, 14, 1), {11, 7, 8});
        const TCHAR* Suffix = Side < 0 ? TEXT("_l") : TEXT("_r");
        auto Joint = [Suffix](const TCHAR* Name) { return FName(*(FString(Name) + Suffix)); };
        const FName Shoulder = Joint(TEXT("upperarm"));
        const FName Elbow = Joint(TEXT("lowerarm"));
        const FName Hand = Joint(TEXT("hand"));
        const FName Thigh = Joint(TEXT("thigh"));
        const FName Knee = Joint(TEXT("calf"));
        const FName Foot = Joint(TEXT("foot"));
        Limb(Shoulder, Elbow, Skin, 19);
        Sculpt(Shoulder, Shirt, Position(Shoulder) + (Position(Elbow) - Position(Shoulder)) * 0.22, {22, 22, 22});
        Limb(Elbow, Hand, Skin, 15);
        Sculpt(Hand, Skin, Position(Hand) + (Position(Hand) - Position(Elbow)).GetSafeNormal() * 3, {13, 14, 13});
        Limb(Thigh, Knee, Skin, 25);
        Limb(Knee, Foot, Skin, 20);
        Sculpt(Foot, Trim, Position(Foot) + FVector(0, 5, -2), {17, 23, 14});
    }

    Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Mesh->SetVisibility(false);
    for (UStaticMeshComponent* Part : OutCosmetics)
    {
        Part->SetVisibility(true);
    }
}

namespace
{
    const FName BabyHead(TEXT("Head"));

    /** The head bone of a baby at rest, in the body's space, and how high the head on it is. False for any other body. */
    bool MeasureBabyHead(const USkeletalMeshComponent* Body, FTransform& OutRest, double& OutSize)
    {
        const USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
        if (!Asset)
        {
            return false;
        }
        const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
        const int32 Head = Skeleton.FindBoneIndex(BabyHead);
        const int32 Crown = Skeleton.FindBoneIndex(TEXT("head_end"));
        if (Head == INDEX_NONE || Crown == INDEX_NONE)
        {
            return false;
        }
        const auto RestOf = [&Skeleton](int32 Bone)
        {
            FTransform Rest = FTransform::Identity;
            for (; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
            {
                Rest *= Skeleton.GetRefBonePose()[Bone];
            }
            return Rest;
        };
        OutRest = RestOf(Head);
        OutSize = FVector::Distance(OutRest.GetLocation(), RestOf(Crown).GetLocation());
        return true;
    }
}

void HouseSkins::TieHeadscarf(
    USkeletalMeshComponent* Body,
    UMaterialInterface* SolidMaterial,
    TArray<TObjectPtr<UStaticMeshComponent>>& OutCosmetics)
{
    ClearCosmetics(OutCosmetics);
    FTransform Rest;
    double Size = 0.0;
    if (!MeasureBabyHead(Body, Rest, Size))
    {
        return;
    }
    const FVector Neck = Rest.GetLocation();
    UStaticMesh* Sphere = LoadBasicShape(TEXT("/Engine/BasicShapes/Sphere"));
    // Measured in head heights from the neck: right, forward, up. The baby faces +Y.
    const auto Sew = [&](const FLinearColor& Color, const FVector& At, const FVector& Extent, const FRotator& Turn = FRotator::ZeroRotator)
    {
        AddPart(Body, BabyHead, Sphere, SolidMaterial, Color, 0.8f, Rest.InverseTransformPosition(Neck + At * Size),
            (Rest.GetRotation().Inverse() * Turn.Quaternion()).Rotator(), Extent * Size / (100.0 * Rest.GetScale3D().GetAbsMax()), OutCosmetics);
    };
    const FLinearColor Rose(0.76f, 0.09f, 0.24f), Cream(0.97f, 0.92f, 0.84f);
    Sew(Rose, {0, -0.10, 0.62}, {1.12, 1.12, 1.02});
    Sew(Cream, {0, 0.20, 0.86}, {1.06, 0.66, 0.16}, FRotator(0, 0, -24));
    for (const double Side : {-1.0, 1.0})
    {
        Sew(Rose, {Side * 0.45, 0.10, 0.36}, {0.20, 0.50, 0.74}, FRotator(Side * 14, 0, 0));
        Sew(Rose, {Side * 0.16, 0.42, -0.06}, {0.30, 0.10, 0.17}, FRotator(Side * 26, 0, 0));
        Sew(Cream, {Side * 0.30, -0.30, 1.00}, {0.16, 0.16, 0.10});
        Sew(Cream, {Side * 0.42, -0.36, 0.60}, {0.14, 0.16, 0.16});
    }
    Sew(Rose, {0, 0.44, -0.04}, {0.13, 0.12, 0.13});
    Sew(Cream, {0, -0.60, 0.72}, {0.18, 0.10, 0.18});
}

USceneComponent* HouseSkins::MakeFace(USkeletalMeshComponent& Body)
{
    USceneComponent* Face = NewObject<USceneComponent>(Body.GetOwner());
    Face->SetupAttachment(&Body, BabyHead);
    FTransform Rest;
    double Size = 0.0;
    if (MeasureBabyHead(&Body, Rest, Size))
    {
        Face->SetRelativeRotation(Rest.GetRotation().Inverse());
        Face->SetRelativeScale3D(FVector(Size / (100.0 * Rest.GetScale3D().GetAbsMax())));
    }
    Face->RegisterComponent();
    return Face;
}
