#include "HouseEditorTools.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimationBlueprintLibrary.h"
#include "TwoBoneIK.h"
#include "AnimGraphNode_Inertialization.h"
#include "AnimGraphNode_RetargetPoseFromMesh.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimStateNode.h"
#include "AnimStateTransitionNode.h"
#include "AnimNotifyState_MotionWarping.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "HouseChaosEvents.h"
#include "HouseMapAudit.h"
#include "HouseStageShow.h"
#include "HouseTypes.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "PhysicsEngine/BodySetup.h"
#include "RootMotionModifier_SkewWarp.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNodeModulator.h"
#include "Sound/SoundNodeRandom.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Sound/SoundWave.h"
#include "UObject/SavePackage.h"
#endif

bool UHouseEditorTools::MeasureStands(UWorld* World, const TArray<AActor*>& Actors, const TArray<int32>& Sizes, TArray<double>& Gaps, TArray<double>& Bottoms,
    TArray<AActor*>& On, TArray<bool>& Touching)
{
#if WITH_EDITOR
    if (!World)
    {
        return false;
    }
    const FHouseSurfaces Surfaces(*World);
    int32 First = 0;
    for (const int32 Size : Sizes)
    {
        if (!Actors.IsValidIndex(First + Size - 1))
        {
            return false;
        }
        const TArray<const AActor*> Group(Actors.GetData() + First, Size);
        First += Size;
        const TOptional<FHouseSurfaces::FStand> Stand = Surfaces.Measure(Group);
        Gaps.Add(Stand ? Stand->Gap : 0.0);
        Bottoms.Add(Stand ? Stand->Bottom : 0.0);
        On.Add(Stand ? const_cast<AActor*>(Stand->On) : nullptr);
        Touching.Add(Stand && Surfaces.IsTouching(Group, 1.0));
    }
    return true;
#else
    return false;
#endif
}

TArray<FBox> UHouseEditorTools::GetRoomSpaces()
{
#if WITH_EDITOR
    return HouseRooms::GetSpaces();
#else
    return {};
#endif
}

TArray<FString> UHouseEditorTools::FindFloorHoles(UWorld* World, const double Spacing)
{
    TArray<FString> Lines;
#if WITH_EDITOR
    if (!World)
    {
        return Lines;
    }
    int32 Drops = 0;
    for (const FHouseFloorHole& Hole : HouseMapAudit::FindHoles(*World, Spacing, Drops))
    {
        Lines.Add(FString::Printf(TEXT("storey %.0f x %.0f..%.0f y %.0f..%.0f drop %.0f cells %d"), Hole.Storey, Hole.Area.Min.X, Hole.Area.Max.X,
            Hole.Area.Min.Y, Hole.Area.Max.Y, Hole.Drop, Hole.Cells));
    }
    Lines.Add(FString::Printf(TEXT("%d drops"), Drops));
#endif
    return Lines;
}

bool UHouseEditorTools::BuildStaticFurnitureCollision(UStaticMesh* Mesh)
{
#if WITH_EDITOR
    UBodySetup* Body = Mesh ? Mesh->GetBodySetup() : nullptr;
    if (Body)
    {
        Mesh->Modify();
        Body->Modify();
        Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
        Body->InvalidatePhysicsData();
        Body->CreatePhysicsMeshes();
        Mesh->CreateNavCollision(true);
        return !Body->TriMeshGeometries.IsEmpty();
    }
#endif
    return false;
}

bool UHouseEditorTools::StandardizeStaticMesh(UStaticMesh* Mesh, const FString& Collision, const int32 DenseTriangles)
{
#if WITH_EDITOR
    if (!Mesh || Mesh->GetNumSourceModels() == 0)
    {
        return false;
    }
    Mesh->Modify();
    Mesh->CreateBodySetup();
    UBodySetup* Body = Mesh->GetBodySetup();
    Body->Modify();
    Body->RemoveSimpleCollision();
    Body->CollisionTraceFlag = CTF_UseDefault;
    const FBox Bounds = Mesh->GetBoundingBox();
    const FVector Size = Bounds.GetSize().ComponentMax(FVector(1.0));
    if (Collision == TEXT("box"))
    {
        FKBoxElem Box(Size.X, Size.Y, Size.Z);
        Box.Center = Bounds.GetCenter();
        Body->AggGeom.BoxElems.Add(Box);
    }
    else if (Collision == TEXT("sphere"))
    {
        FKSphereElem Ball(0.5f * Size.GetMin());
        Ball.Center = Bounds.GetCenter();
        Body->AggGeom.SphereElems.Add(Ball);
    }
    else if (Collision == TEXT("hull"))
    {
        FKConvexElem Hull;
        for (int32 Corner = 0; Corner < 26; ++Corner)
        {
            // The furthest vertex along 26 directions: tight enough for furniture, and never more than 26 points.
            const int32 Code = Corner < 13 ? Corner : Corner + 1;
            const FVector Way = FVector(Code % 3 - 1, Code / 3 % 3 - 1, Code / 9 - 1).GetSafeNormal();
            const FPositionVertexBuffer& Points = Mesh->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
            FVector Best = FVector::ZeroVector;
            double Reach = -UE_BIG_NUMBER;
            for (uint32 Index = 0; Index < Points.GetNumVertices(); ++Index)
            {
                const FVector Point(Points.VertexPosition(Index));
                if (const double Along = Point | Way; Along > Reach)
                {
                    Reach = Along;
                    Best = Point;
                }
            }
            Hull.VertexData.AddUnique(Best);
        }
        Hull.UpdateElemBox();
        Body->AggGeom.ConvexElems.Add(Hull);
    }
    if (Mesh->GetNumTriangles(0) > DenseTriangles && Mesh->GetNumSourceModels() < 3)
    {
        Mesh->SetNumSourceModels(3);
        for (int32 Level = 1; Level < 3; ++Level)
        {
            FStaticMeshSourceModel& Model = Mesh->GetSourceModel(Level);
            Model.BuildSettings = Mesh->GetSourceModel(0).BuildSettings;
            Model.ReductionSettings.PercentTriangles = Level == 1 ? 0.5f : 0.22f;
        }
        Mesh->SetAutoComputeLODScreenSize(true);
    }
    Body->InvalidatePhysicsData();
    Mesh->Build(true);
    Body->CreatePhysicsMeshes();
    Mesh->MarkPackageDirty();
    return Collision == TEXT("none") || CountSimpleCollision(Mesh) > 0;
#else
    return false;
#endif
}

void UHouseEditorTools::ReleaseMaterialNodes(UMaterial* Material)
{
#if WITH_EDITOR
    if (Material)
    {
        for (UMaterialExpression* Node : Material->GetExpressions()) { if (Node) { Node->RemoveFromRoot(); } }
    }
#endif
}

int32 UHouseEditorTools::CountSimpleCollision(const UStaticMesh* Mesh)
{
#if WITH_EDITOR
    return Mesh && Mesh->GetBodySetup() ? Mesh->GetBodySetup()->AggGeom.GetElementCount() : 0;
#else
    return 0;
#endif
}

bool UHouseEditorTools::SaveRoleBlueprintCopy(UBlueprint* Blueprint, const FString& Filename)
{
#if WITH_EDITOR
    if (Blueprint && !Filename.IsEmpty())
    {
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Blueprint->GetOutermost(), Blueprint, *Filename, Args);
    }
#endif
    return false;
}

bool UHouseEditorTools::WireRetargetedPose(UAnimBlueprint* Blueprint, UObject* Retargeter)
{
#if WITH_EDITOR
    UIKRetargeter* RetargeterAsset = Cast<UIKRetargeter>(Retargeter);
    if (!Blueprint || !RetargeterAsset)
    {
        return false;
    }

    for (UEdGraph* Graph : Blueprint->FunctionGraphs)
    {
        TArray<UAnimGraphNode_Root*> Roots;
        Graph->GetNodesOfClass(Roots);
        if (Roots.Num() != 1)
        {
            continue;
        }

        TArray<UAnimGraphNode_RetargetPoseFromMesh*> ExistingNodes;
        Graph->GetNodesOfClass(ExistingNodes);
        UEdGraphPin* Result = Roots[0]->FindPin(TEXT("Result"));
        if (!Result || ExistingNodes.Num() > 1 || (ExistingNodes.IsEmpty() && !Result->LinkedTo.IsEmpty()))
        {
            return false;
        }

        const FStructProperty* NodeProperty = FindFProperty<FStructProperty>(
            UAnimGraphNode_RetargetPoseFromMesh::StaticClass(), TEXT("Node"));
        check(NodeProperty && NodeProperty->Struct == FAnimNode_RetargetPoseFromMesh::StaticStruct());
        Blueprint->Modify();
        Graph->Modify();
        if (ExistingNodes.IsEmpty())
        {
            FGraphNodeCreator<UAnimGraphNode_RetargetPoseFromMesh> Creator(*Graph);
            UAnimGraphNode_RetargetPoseFromMesh* Node = Creator.CreateNode();
            NodeProperty->ContainerPtrToValuePtr<FAnimNode_RetargetPoseFromMesh>(Node)->IKRetargeterAsset = RetargeterAsset;
            Node->NodePosX = Roots[0]->NodePosX - 360;
            Node->NodePosY = Roots[0]->NodePosY;
            Creator.Finalize();
            for (UEdGraphPin* Pin : Node->Pins)
            {
                if (Pin->Direction == EGPD_Output && Graph->GetSchema()->TryCreateConnection(Pin, Result))
                {
                    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
                    return CompileHouseBlueprint(Blueprint);
                }
            }
            return false;
        }

        UAnimGraphNode_RetargetPoseFromMesh* Node = ExistingNodes[0];
        Node->Modify();
        NodeProperty->ContainerPtrToValuePtr<FAnimNode_RetargetPoseFromMesh>(Node)->IKRetargeterAsset = RetargeterAsset;
        return CompileHouseBlueprint(Blueprint);
    }
#endif
    return false;
}

bool UHouseEditorTools::CompileHouseBlueprint(UBlueprint* Blueprint)
{
#if WITH_EDITOR
    if (Blueprint)
    {
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        return Blueprint->Status == BS_UpToDate || Blueprint->Status == BS_UpToDateWithWarnings;
    }
#endif
    return false;
}

bool UHouseEditorTools::AuthorCarryPose(UAnimSequence* Output, const UAnimSequence* Lift, const UAnimSequence* Idle)
{
#if WITH_EDITOR
    if (!Output || !Lift || !Idle || Output == Lift || Output == Idle || !Output->GetSkeleton())
    {
        return false;
    }
    const IAnimationDataModel* LiftModel = Lift->GetDataModel();
    const IAnimationDataModel* IdleModel = Idle->GetDataModel();
    const int32 KeyCount = Output->GetDataModel()->GetNumberOfKeys();
    if (KeyCount < 2 || LiftModel->GetNumberOfKeys() < 2 || IdleModel->GetNumberOfKeys() < 2)
    {
        return false;
    }

    const FReferenceSkeleton& Skeleton = Output->GetSkeleton()->GetReferenceSkeleton();
    const int32 LiftFrame = FMath::RoundToInt((LiftModel->GetNumberOfKeys() - 1) * 0.88);
    IAnimationDataController& Controller = Output->GetController();
    Controller.OpenBracket(NSLOCTEXT("MomsSlipper", "AuthorCarryPose", "Author carry pose"), false);
    Controller.RemoveAllBoneTracks(false);
    int32 AuthoredTracks = 0;
    for (int32 Index = 0; Index < Skeleton.GetRawBoneNum(); ++Index)
    {
        const FName Bone = Skeleton.GetBoneName(Index);
        const FString Name = Bone.ToString();
        if (!(Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("upperarm_")) ||
              Name.StartsWith(TEXT("lowerarm_")) || Name.StartsWith(TEXT("hand_")) ||
              Name.StartsWith(TEXT("spine_04")) || Name.StartsWith(TEXT("spine_05"))) ||
            !LiftModel->IsValidBoneTrackName(Bone) || !IdleModel->IsValidBoneTrackName(Bone))
        {
            continue;
        }
        const FTransform& Reference = Skeleton.GetRawRefBonePose()[Index];
        const FQuat Hold = LiftModel->GetBoneTrackTransform(Bone, FFrameNumber(LiftFrame)).GetRotation();
        const FQuat Neutral = IdleModel->GetBoneTrackTransform(Bone, FFrameNumber(0)).GetRotation();
        const FQuat Pose = (Hold * Neutral.Inverse() * Reference.GetRotation()).GetNormalized();
        TArray<FVector> Positions;
        TArray<FQuat> Rotations;
        TArray<FVector> Scales;
        Positions.Init(Reference.GetTranslation(), KeyCount);
        Rotations.Init(Pose, KeyCount);
        Scales.Init(Reference.GetScale3D(), KeyCount);
        Controller.AddBoneCurve(Bone, false);
        AuthoredTracks += Controller.SetBoneTrackKeys(Bone, Positions, Rotations, Scales, false);
    }
    Controller.CloseBracket(false);
    Output->bEnableRootMotion = false;
    UAnimationBlueprintLibrary::SetAdditiveBasePoseType(Output, ABPT_RefPose);
    UAnimationBlueprintLibrary::SetAdditiveAnimationType(Output, AAT_LocalSpaceBase);
    Output->MarkPackageDirty();
    return AuthoredTracks >= 8;
#else
    return false;
#endif
}

#if WITH_EDITOR
namespace
{
    /** A mannequin pose edited in component space: +Y is forward, +X is the character's left, +Z is up. */
    class FEmotePose
    {
    public:
        FEmotePose(const FReferenceSkeleton& InSkeleton, const UAnimSequence& InIdle)
            : Skeleton(InSkeleton), Idle(*InIdle.GetDataModel())
        {
            Local = Skeleton.GetRawRefBonePose();
            Comp.SetNum(Local.Num());
        }

        void Reset(const double Seconds, const bool bReferencePose)
        {
            Local = Skeleton.GetRawRefBonePose();
            if (!bReferencePose)
            {
                const int32 Frame = FMath::FloorToInt(Idle.GetFrameRate().AsDecimal() * Seconds) % FMath::Max(1, Idle.GetNumberOfFrames());
                for (int32 Index = 0; Index < Local.Num(); ++Index)
                {
                    const FName Bone = Skeleton.GetBoneName(Index);
                    if (Idle.IsValidBoneTrackName(Bone))
                    {
                        Local[Index] = Idle.GetBoneTrackTransform(Bone, FFrameNumber(Frame));
                    }
                }
            }
            Refresh();
            FootL = Comp[Find(TEXT("foot_l"))];
            FootR = Comp[Find(TEXT("foot_r"))];
        }

        int32 Find(const TCHAR* Bone) const
        {
            const int32 Index = Skeleton.FindRawBoneIndex(Bone);
            check(Index != INDEX_NONE);
            return Index;
        }
        FVector At(const TCHAR* Bone) const { return Comp[Find(Bone)].GetTranslation(); }
        double IdleSeconds() const { return Idle.GetNumberOfFrames() / Idle.GetFrameRate().AsDecimal(); }

        /** Turns a bone, and everything below it, about its own pivot. */
        void Turn(const TCHAR* Bone, const FVector& Axis, const double Degrees)
        {
            TurnBy(Bone, FQuat(Axis.GetSafeNormal(), FMath::DegreesToRadians(Degrees)));
        }

        /** Points a bone at a direction, measured towards its child. */
        void Aim(const TCHAR* Bone, const TCHAR* Child, const FVector& Direction)
        {
            TurnBy(Bone, FQuat::FindBetweenVectors(At(Child) - At(Bone), Direction.GetSafeNormal()));
        }

        void Arm(const TCHAR Side, const FVector& Upper, const FVector& Lower, const FVector& Hand)
        {
            const FString S = FString::Printf(TEXT("_%c"), Side);
            Aim(*(TEXT("upperarm") + S), *(TEXT("lowerarm") + S), Upper);
            Aim(*(TEXT("lowerarm") + S), *(TEXT("hand") + S), Lower);
            Aim(*(TEXT("hand") + S), *(TEXT("middle_01") + S), Hand);
        }

        void Fist(const TCHAR Side, const bool bPoint)
        {
            const FString S = FString::Printf(TEXT("_%c"), Side);
            const FVector Along = (At(*(TEXT("middle_01") + S)) - At(*(TEXT("hand") + S))).GetSafeNormal();
            // Relaxed fingers already bend a little towards the palm, which gives its direction.
            const FVector Bend = At(*(TEXT("middle_03") + S)) - At(*(TEXT("middle_01") + S));
            const FVector Palm = (Bend - Along * FVector::DotProduct(Bend, Along)).GetSafeNormal();
            const FVector Axis = FVector::CrossProduct(Along, Palm);
            for (const TCHAR* Finger : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
            {
                const bool bStraight = bPoint && FCString::Strcmp(Finger, TEXT("index")) == 0;
                for (int32 Joint = 1; Joint <= 3; ++Joint)
                {
                    const FString Bone = FString::Printf(TEXT("%s_0%d%s"), Finger, Joint, *S);
                    if (!bStraight)
                    {
                        Turn(*Bone, Axis, Joint == 1 ? 62.0 : 72.0);
                    }
                    else if (Joint < 3)
                    {
                        Aim(*Bone, *FString::Printf(TEXT("%s_0%d%s"), Finger, Joint + 1, *S), Along);
                    }
                }
            }
        }

        void Pelvis(const FVector& Offset, const FQuat& Rotation)
        {
            const int32 Index = Find(TEXT("pelvis"));
            FTransform Moved = Comp[Index];
            Moved.SetTranslation(Moved.GetTranslation() + Offset);
            Moved.SetRotation((Rotation * Moved.GetRotation()).GetNormalized());
            SetComp(Index, Moved);
        }

        /** Keeps the feet where the idle had them, plus an offset, after the hips moved. */
        void PlantFeet(const FVector& OffsetL = FVector::ZeroVector, const FVector& OffsetR = FVector::ZeroVector)
        {
            Leg(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), FootL, OffsetL);
            Leg(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), FootR, OffsetR);
        }

        /** The animation blueprint's foot IK follows the ik bones, so they have to go where the limbs went. */
        void SyncIkBones()
        {
            SetComp(Find(TEXT("ik_foot_l")), Comp[Find(TEXT("foot_l"))]);
            SetComp(Find(TEXT("ik_foot_r")), Comp[Find(TEXT("foot_r"))]);
            SetComp(Find(TEXT("ik_hand_gun")), Comp[Find(TEXT("hand_r"))]);
            SetComp(Find(TEXT("ik_hand_l")), Comp[Find(TEXT("hand_l"))]);
            SetComp(Find(TEXT("ik_hand_r")), Comp[Find(TEXT("hand_r"))]);
        }

        TArray<FTransform> Local;

    private:
        void TurnBy(const TCHAR* Bone, const FQuat& Rotation)
        {
            const int32 Index = Find(Bone);
            FTransform Turned = Comp[Index];
            Turned.SetRotation((Rotation * Turned.GetRotation()).GetNormalized());
            SetComp(Index, Turned);
        }

        void Leg(const TCHAR* Thigh, const TCHAR* Calf, const TCHAR* Foot, FTransform Target, const FVector& Offset)
        {
            FTransform Root = Comp[Find(Thigh)];
            FTransform Joint = Comp[Find(Calf)];
            FTransform End = Comp[Find(Foot)];
            Target.AddToTranslation(Offset);
            const FVector Knee = (Root.GetTranslation() + Target.GetTranslation()) * 0.5 + FVector(0.0, 60.0, 0.0);
            AnimationCore::SolveTwoBoneIK(Root, Joint, End, Knee, Target.GetTranslation(), false, 1.0, 1.0);
            SetComp(Find(Thigh), Root);
            SetComp(Find(Calf), Joint);
            End.SetRotation(Target.GetRotation());
            SetComp(Find(Foot), End);
        }

        void SetComp(const int32 Index, const FTransform& Value)
        {
            const int32 Parent = Skeleton.GetRawParentIndex(Index);
            Local[Index] = Parent == INDEX_NONE ? Value : Value.GetRelativeTransform(Comp[Parent]);
            Refresh();
        }

        void Refresh()
        {
            for (int32 Index = 0; Index < Local.Num(); ++Index)
            {
                const int32 Parent = Skeleton.GetRawParentIndex(Index);
                Comp[Index] = Parent == INDEX_NONE ? Local[Index] : Local[Index] * Comp[Parent];
            }
        }

        const FReferenceSkeleton& Skeleton;
        const IAnimationDataModel& Idle;
        TArray<FTransform> Comp;
        FTransform FootL;
        FTransform FootR;
    };

    const FVector EmoteLeft(1.0, 0.0, 0.0);
    const FVector EmoteForward(0.0, 1.0, 0.0);
    const FVector EmoteUp(0.0, 0.0, 1.0);

    /** Positive leans back, spread over the spine. */
    void LeanSpine(FEmotePose& Pose, const double Back, const double Side, const double Twist)
    {
        for (const TCHAR* Bone : {TEXT("spine_01"), TEXT("spine_03"), TEXT("spine_05")})
        {
            Pose.Turn(Bone, EmoteLeft, Back / 3.0);
            Pose.Turn(Bone, EmoteForward, Side / 3.0);
            Pose.Turn(Bone, EmoteUp, Twist / 3.0);
        }
    }

    double Wave(const double Hz, const double Seconds, const double Phase = 0.0)
    {
        return FMath::Sin(UE_DOUBLE_TWO_PI * (Hz * Seconds + Phase));
    }

    void PosePointAndLaugh(FEmotePose& Pose, const double T)
    {
        const double Ha = Wave(4.0, T);
        const double Sway = Wave(0.625, T);
        Pose.Reset(T, false);
        Pose.Pelvis(FVector(1.5 * Sway, -5.0, -7.0 + 1.6 * Ha), FQuat::Identity);
        LeanSpine(Pose, 9.0 + 5.0 * Ha + 4.0 * Sway, 4.0 * Sway, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, 9.0 + 7.0 * Ha);
        Pose.Turn(TEXT("head"), EmoteForward, 9.0 * Sway);
        Pose.Arm(TEXT('r'), FVector(-0.35, 1.0, -0.05 + 0.05 * Ha), FVector(-0.06, 1.0, 0.08 + 0.10 * Ha), FVector(0.0, 1.0, 0.05));
        Pose.Fist(TEXT('r'), true);
        Pose.Arm(TEXT('l'), FVector(0.55, 0.15, -0.85), FVector(-0.80, 0.60, -0.10 + 0.05 * Ha), FVector(-1.0, 0.25, -0.05));
        Pose.PlantFeet();
    }

    void PoseFingerWag(FEmotePose& Pose, const double T)
    {
        const double Wag = Wave(2.0, T);
        const double Late = Wave(2.0, T, -0.08);
        const double No = Wave(1.0, T);
        Pose.Reset(T, false);
        Pose.Pelvis(FVector(4.0, 0.0, -3.0), FQuat(EmoteForward, FMath::DegreesToRadians(-5.0)));
        LeanSpine(Pose, -9.0, 5.0, 5.0 * No);
        Pose.Turn(TEXT("head"), EmoteUp, 12.0 * No);
        Pose.Turn(TEXT("head"), EmoteForward, 7.0);
        Pose.Arm(TEXT('l'), FVector(0.85, -0.45, -0.55), FVector(-0.80, 0.35, -0.55), FVector(-0.7, 0.55, -0.45));
        Pose.Arm(TEXT('r'), FVector(-0.50, 0.65, -0.45), FVector(-0.05 + 0.34 * Wag, 0.45, 1.0), FVector(0.05 + 0.55 * Late, 0.30, 1.0));
        Pose.Fist(TEXT('r'), true);
        Pose.PlantFeet();
    }

    void PoseVictoryDance(FEmotePose& Pose, const double T)
    {
        const double Beat = Wave(1.0, T);
        const double Bounce = FMath::Abs(Beat);
        Pose.Reset(T, false);
        const FQuat Hips = FQuat(EmoteUp, FMath::DegreesToRadians(13.0 * Wave(1.0, T, 0.12))) *
            FQuat(EmoteForward, FMath::DegreesToRadians(11.0 * Beat));
        Pose.Pelvis(FVector(10.0 * Beat, 0.0, -11.0 + 5.0 * Bounce), Hips);
        LeanSpine(Pose, -4.0 + 4.0 * Bounce, -19.0 * Beat, -18.0 * Wave(1.0, T, 0.12));
        Pose.Turn(TEXT("head"), EmoteForward, 13.0 * Beat);
        Pose.Arm(TEXT('r'), FVector(-0.80, 0.30, 0.20 + 0.50 * Beat), FVector(-0.10 - 0.20 * Beat, 0.40, 1.0), FVector(-0.05 - 0.30 * Beat, 0.25, 1.0));
        Pose.Arm(TEXT('l'), FVector(0.80, 0.30, 0.20 - 0.50 * Beat), FVector(0.10 - 0.20 * Beat, 0.40, 1.0), FVector(0.05 - 0.30 * Beat, 0.25, 1.0));
        Pose.Fist(TEXT('r'), false);
        Pose.Fist(TEXT('l'), false);
        Pose.PlantFeet(FVector(0.0, 0.0, 9.0 * FMath::Max(0.0, -Beat)), FVector(0.0, 0.0, 9.0 * FMath::Max(0.0, Beat)));
    }

    void PoseSpinTPose(FEmotePose& Pose, const double T, const double Length)
    {
        Pose.Reset(T, true);
        Pose.Arm(TEXT('r'), -EmoteLeft, -EmoteLeft, -EmoteLeft);
        Pose.Arm(TEXT('l'), EmoteLeft, EmoteLeft, EmoteLeft);
        // Whole turns, so it ends facing the way it started.
        Pose.Pelvis(FVector::ZeroVector, FQuat(EmoteUp, UE_DOUBLE_TWO_PI * 4.0 * T / Length));
    }

    /** Hopping on the left foot and clutching the right one, after treading on a Lego. */
    void PoseLegoHop(FEmotePose& Pose, const double T)
    {
        const double Hop = FMath::Abs(Wave(0.5 * HouseMischiefTuning::LegoHopsPerSecond, T));
        const double Shake = Wave(4.0, T);
        const double Rise = 15.0 * Hop;
        Pose.Reset(T, false);
        Pose.Pelvis(FVector(6.0, -6.0, -9.0 + Rise), FQuat(EmoteForward, FMath::DegreesToRadians(-7.0)));
        LeanSpine(Pose, -24.0 + 6.0 * Hop, 5.0 * Shake, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, 34.0);
        Pose.Turn(TEXT("head"), EmoteUp, 11.0 * Shake);
        Pose.PlantFeet(FVector(-7.0, 0.0, Rise), FVector(15.0, 36.0, 72.0 + Rise));
        const FVector Foot = Pose.At(TEXT("foot_r")) + FVector(0.0, 8.0, -4.0);
        for (const TCHAR* Side : {TEXT("_l"), TEXT("_r")})
        {
            const FString S(Side);
            const FVector Grip = Foot + EmoteLeft * (S == TEXT("_l") ? 8.0 : -8.0);
            const FVector Out = EmoteLeft * (S == TEXT("_l") ? 0.45 : -0.45);
            const FString Upper = TEXT("upperarm") + S, Lower = TEXT("lowerarm") + S, Hand = TEXT("hand") + S, Knuckle = TEXT("middle_01") + S;
            Pose.Aim(*Upper, *Lower, (Grip - Pose.At(*Upper)).GetSafeNormal() + Out);
            Pose.Aim(*Lower, *Hand, Grip - Pose.At(*Lower));
            Pose.Aim(*Hand, *Knuckle, Foot - Pose.At(*Hand));
        }
    }

    void PoseTantrum(FEmotePose& Pose, const double T)
    {
        Pose.Reset(T, false);
        // Drop flat on the back with a small bounce, then kick and pound.
        const double Fall = FMath::Min(1.0, T / 0.30);
        const double Down = Fall * Fall;
        const double Thud = T > 0.30 ? 7.0 * FMath::Exp(-(T - 0.30) * 9.0) * FMath::Abs(FMath::Sin((T - 0.30) * 14.0)) : 0.0;
        const double Hips = Pose.At(TEXT("pelvis")).Z;
        const FQuat Lie(EmoteLeft, FMath::DegreesToRadians(90.0 * Down));
        Pose.Pelvis(FVector(2.5 * Wave(1.5, T), 0.0, FMath::Lerp(Hips, 15.0 + Thud, Down) - Hips), Lie);
        if (Fall < 1.0)
        {
            return;
        }
        const auto Kick = [&Pose](const TCHAR* Thigh, const TCHAR* Calf, const TCHAR* Foot, const TCHAR* Ball, const double Side, const double Lift)
        {
            const double High = FMath::DegreesToRadians(FMath::Lerp(14.0, 62.0, Lift));
            const double Shin = FMath::DegreesToRadians(FMath::Lerp(-13.0, 22.0, Lift));
            Pose.Aim(Thigh, Calf, FVector(0.18 * Side, FMath::Cos(High), FMath::Sin(High)));
            Pose.Aim(Calf, Foot, FVector(0.10 * Side, FMath::Cos(Shin), FMath::Sin(Shin)));
            Pose.Aim(Foot, Ball, FVector(0.10 * Side, 0.35, 1.0));
        };
        const double L = 0.5 + 0.5 * Wave(2.5, T);
        const double R = 1.0 - L;
        Kick(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l"), 1.0, L);
        Kick(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r"), -1.0, R);
        Pose.Arm(TEXT('l'), FVector(0.95, -0.15, 0.05 + 0.40 * R), FVector(0.60, -0.45, 0.02 + 1.10 * R), FVector(0.55, -0.45, 0.02 + 1.10 * R));
        Pose.Arm(TEXT('r'), FVector(-0.95, -0.15, 0.05 + 0.40 * L), FVector(-0.60, -0.45, 0.02 + 1.10 * L), FVector(-0.55, -0.45, 0.02 + 1.10 * L));
        Pose.Fist(TEXT('l'), false);
        Pose.Fist(TEXT('r'), false);
        Pose.Turn(TEXT("head"), EmoteForward, 32.0 * Wave(1.5, T));
        Pose.Turn(TEXT("head"), EmoteLeft, -10.0);
    }

    /** The home screen's Mom: hand on hip, foot tapping, flicking the slipper up and glancing about (HouseStageShow). */
    void PoseMomWait(FEmotePose& Pose, const double T, const double Length)
    {
        const double Look = HouseStageShow::Weight(HouseStageShow::SofaLooks, T, HouseStageShow::GlanceEase) -
            HouseStageShow::Weight(HouseStageShow::PlaypenLooks, T, HouseStageShow::GlanceEase);
        const double Stare = FMath::Abs(Look);
        const double Tap = (1.0 - Stare) * FMath::Max(0.0, Wave(2.25, T));
        const double Sway = Wave(2.0 / Length, T);
        double Flick = 0.0;
        for (const HouseStageShow::FWindow& Toss : HouseStageShow::Tosses)
        {
            // A dip, a flick up as the slipper leaves, and a soft catch.
            const double Out = T - Toss.Start;
            const double Back = T - Toss.End;
            Flick += 1.0 * FMath::Exp(-FMath::Square((Out - 0.04) / 0.13)) - 0.35 * FMath::Exp(-FMath::Square((Out + 0.26) / 0.12)) -
                0.45 * FMath::Exp(-FMath::Square((Back - 0.10) / 0.13));
            Flick += 0.22 * FMath::SmoothStep(0.15, 0.35, Out) * (1.0 - FMath::SmoothStep(-0.1, 0.05, Back));
        }
        // Two whole turns of the idle's breathing, so the loop has no seam.
        Pose.Reset(T * 2.0 * Pose.IdleSeconds() / Length, false);
        Pose.Pelvis(FVector(5.0 + 2.0 * Sway, 0.0, -3.5 - 0.6 * Tap), FQuat(EmoteUp, FMath::DegreesToRadians(9.0 * Look)) *
            FQuat(EmoteForward, FMath::DegreesToRadians(-6.0 - 2.0 * Sway)));
        LeanSpine(Pose, -2.0 - 7.0 * Stare, 5.0 + 2.0 * Sway, 24.0 * Look);
        Pose.Turn(TEXT("neck_01"), EmoteUp, 12.0 * Look);
        Pose.Turn(TEXT("head"), EmoteUp, 30.0 * Look + 5.0 * Sway);
        Pose.Turn(TEXT("head"), EmoteForward, 5.0 + 3.0 * Sway);
        Pose.Turn(TEXT("head"), EmoteLeft, -5.0 * Stare + 10.0 * FMath::Max(0.0, Flick));
        Pose.Arm(TEXT('l'), FVector(0.85, -0.45, -0.55), FVector(-0.80, 0.35, -0.55), FVector(-0.7, 0.55, -0.45));
        Pose.Arm(TEXT('r'), FVector(-0.42, 0.40 + 0.25 * Flick, -0.85 + 0.45 * Flick), FVector(-0.22, 1.0, 0.28 + 0.75 * Flick),
            FVector(-0.05, 1.0, 0.15 + 0.6 * Flick));
        Pose.Fist(TEXT('r'), false);
        Pose.PlantFeet(FVector(3.0, 0.0, 0.0), FVector(-9.0, 7.0, 0.0));
        Pose.Turn(TEXT("foot_r"), EmoteLeft, 24.0 * Tap);
    }

    /** On the doormat, slapping the slipper into her other palm (HouseStageShow::GetSlap). */
    void PoseMomSlap(FEmotePose& Pose, const double T, const double Length)
    {
        const double Down = HouseStageShow::GetSlap(T);
        const double Sway = Wave(1.0 / Length, T);
        Pose.Reset(0.0, false);
        Pose.Pelvis(FVector(3.0 * Sway, 0.0, -2.0 - 1.5 * Down), FQuat(EmoteForward, FMath::DegreesToRadians(-3.0 * Sway)));
        LeanSpine(Pose, -6.0 - 3.0 * Down, 3.0 * Sway, 0.0);
        Pose.Turn(TEXT("head"), EmoteForward, 9.0 + 3.0 * Sway);
        Pose.Turn(TEXT("head"), EmoteLeft, -7.0 - 4.0 * Down);
        Pose.Arm(TEXT('l'), FVector(0.45, 0.20, -0.85), FVector(-0.45, 1.0, 0.12 - 0.16 * Down), FVector(-0.45, 1.0, 0.0));
        Pose.Arm(TEXT('r'), FVector(-0.62, 0.15 + 0.15 * Down, -0.75), FMath::Lerp(FVector(-0.25, 0.65, 0.95), FVector(0.22, 1.0, 0.22), Down),
            FMath::Lerp(FVector(-0.2, 0.5, 1.0), FVector(0.3, 1.0, 0.15), Down));
        Pose.Fist(TEXT('r'), false);
        Pose.PlantFeet(FVector(6.0, 0.0, 0.0), FVector(-9.0, 5.0, 0.0));
    }

    /** Two seconds of waving, then two of thumbs in the ears: nyah, nyah. */
    void PoseKidPeek(FEmotePose& Pose, const double T)
    {
        const double Nyah = FMath::SmoothStep(1.85, 2.1, T) * (1.0 - FMath::SmoothStep(3.8, 4.0, T));
        const double Bob = Wave(2.0, T);
        const double Wag = Wave(2.0, T, 0.1);
        const double Fingers = Wave(4.0, T);
        Pose.Reset(0.0, false);
        Pose.Pelvis(FVector(3.0 * Wag, 0.0, -4.0 + 3.0 * Bob), FQuat(EmoteForward, FMath::DegreesToRadians(5.0 * Wag)));
        LeanSpine(Pose, -4.0 * Nyah, -7.0 * Wag, 0.0);
        Pose.Turn(TEXT("head"), EmoteForward, 15.0 * Wag);
        Pose.Turn(TEXT("head"), EmoteLeft, 7.0);
        const auto Mix = [Nyah](const FVector& Waving, const FVector& Teasing) { return FMath::Lerp(Waving, Teasing, Nyah); };
        Pose.Arm(TEXT('r'), Mix(FVector(-0.65, 0.15, 0.85), FVector(-0.95, 0.15, 0.10)),
            Mix(FVector(-0.10 + 0.65 * Wag, 0.10, 1.0), FVector(0.55, 0.05, 0.95)), Mix(FVector(0.75 * Wag, 0.10, 1.0), FVector(-0.35 + 0.45 * Fingers, 0.0, 1.0)));
        Pose.Arm(TEXT('l'), Mix(FVector(0.45, 0.55, -0.65), FVector(0.95, 0.15, 0.10)),
            Mix(FVector(0.0, 1.0, 0.10), FVector(-0.55, 0.05, 0.95)), Mix(FVector(0.0, 1.0, -0.2), FVector(0.35 - 0.45 * Fingers, 0.0, 1.0)));
        Pose.PlantFeet();
    }

    /** Who, me? Hands behind the back, rocking on the heels and admiring the ceiling. */
    void PoseKidInnocent(FEmotePose& Pose, const double T)
    {
        const double Rock = Wave(0.5, T);
        Pose.Reset(0.0, false);
        Pose.Pelvis(FVector(2.0 * Rock, 1.5 * Wave(1.0, T), 0.0), FQuat(EmoteUp, FMath::DegreesToRadians(9.0 * Rock)));
        LeanSpine(Pose, 5.0, 0.0, 6.0 * Rock);
        Pose.Turn(TEXT("head"), EmoteLeft, 16.0);
        Pose.Turn(TEXT("head"), EmoteForward, 11.0 * Rock);
        Pose.Arm(TEXT('r'), FVector(-0.42, -0.50, -0.80), FVector(0.55, -0.45, -0.62), FVector(0.8, -0.1, -0.5));
        Pose.Arm(TEXT('l'), FVector(0.42, -0.50, -0.80), FVector(-0.55, -0.45, -0.62), FVector(-0.8, -0.1, -0.5));
        Pose.PlantFeet();
    }

    void PoseKidBounce(FEmotePose& Pose, const double T, const double Length)
    {
        const double Beat = T / Length;
        const double Air = FMath::Clamp((Beat - 0.22) / 0.66, 0.0, 1.0);
        const double Rise = 4.0 * Air * (1.0 - Air);
        const double Squash = 1.0 - FMath::Clamp(Rise * 3.0, 0.0, 1.0);
        const double Flap = Wave(2.0 / Length, T);
        Pose.Reset(0.0, false);
        Pose.Pelvis(FVector(0.0, 0.0, 30.0 * Rise - 13.0 * Squash), FQuat::Identity);
        LeanSpine(Pose, -12.0 * Squash + 7.0 * Rise, 0.0, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, 10.0 * Rise - 4.0 * Squash);
        Pose.Arm(TEXT('r'), FVector(-0.85, 0.20, -0.55 + 1.5 * Rise), FVector(-0.35, 0.35, 0.15 + 0.9 * Rise + 0.2 * Flap), FVector(-0.3, 0.3, 0.6));
        Pose.Arm(TEXT('l'), FVector(0.85, 0.20, -0.55 + 1.5 * Rise), FVector(0.35, 0.35, 0.15 + 0.9 * Rise - 0.2 * Flap), FVector(0.3, 0.3, 0.6));
        Pose.PlantFeet(FVector(5.0, -6.0 * Rise, 24.0 * Rise), FVector(-5.0, -6.0 * Rise, 24.0 * Rise));
    }

    /** Squat, strain, let go at HouseStageShow::TootAt, then fan the evidence away. */
    void PoseToot(FEmotePose& Pose, const double T)
    {
        constexpr double LetGo = HouseStageShow::TootAt;
        const double Down = FMath::SmoothStep(0.0, 0.28, T) * (1.0 - FMath::SmoothStep(0.62, 0.95, T));
        const double Strain = Down * (1.0 - FMath::SmoothStep(LetGo - 0.05, LetGo, T));
        const double Kick = T > LetGo ? FMath::Exp(-(T - LetGo) * 7.0) : 0.0;
        const double Fan = FMath::SmoothStep(0.72, 0.92, T) * (1.0 - FMath::SmoothStep(1.5, 1.7, T));
        Pose.Reset(T, false);
        Pose.Pelvis(FVector(1.6 * Strain * Wave(14.0, T) + 5.0 * Kick * Wave(5.0, T), -16.0 * Down, -17.0 * Down + 12.0 * Kick),
            FQuat(EmoteLeft, FMath::DegreesToRadians(-18.0 * Down)));
        LeanSpine(Pose, -24.0 * Down + 8.0 * Fan, 0.0, 14.0 * Down);
        Pose.Turn(TEXT("head"), EmoteLeft, 26.0 * Down);
        Pose.Turn(TEXT("head"), EmoteUp, 24.0 * Down - 12.0 * Fan);
        const FVector Hang(0.32, 0.15, -0.95);
        Pose.Arm(TEXT('l'), FMath::Lerp(Hang, FVector(0.55, 0.25, -0.75), Down), FMath::Lerp(Hang, FVector(-0.25, 0.75, -0.45), Down),
            FMath::Lerp(Hang, FVector(-0.2, 0.6, -0.8), Down));
        const FVector HangR(-0.32, 0.15, -0.95);
        const double Waft = Wave(3.5, T);
        Pose.Arm(TEXT('r'), FMath::Lerp(FMath::Lerp(HangR, FVector(-0.55, 0.25, -0.75), Down), FVector(-0.45, 0.70, -0.25), Fan),
            FMath::Lerp(FMath::Lerp(HangR, FVector(0.25, 0.75, -0.45), Down), FVector(0.30 + 0.35 * Waft, 0.55, 1.0), Fan),
            FMath::Lerp(FMath::Lerp(HangR, FVector(0.2, 0.6, -0.8), Down), FVector(0.15 + 0.8 * Waft, 0.35, 1.0), Fan));
        Pose.PlantFeet(FVector(3.0 * Down, 0.0, 0.0), FVector(-3.0 * Down, 0.0, 0.0));
    }

    /** Jumps out of their skin, then covers their head. */
    void PoseStartle(FEmotePose& Pose, const double T)
    {
        const double Air = FMath::Clamp((T - 0.08) / 0.42, 0.0, 1.0);
        const double Rise = 4.0 * Air * (1.0 - Air);
        const double Duck = FMath::SmoothStep(0.46, 0.60, T) * (1.0 - FMath::SmoothStep(1.0, 1.2, T));
        const double Shiver = Duck * Wave(12.0, T);
        Pose.Reset(T, false);
        Pose.Pelvis(FVector(1.2 * Shiver, 0.0, 44.0 * Rise - 34.0 * Duck), FQuat::Identity);
        LeanSpine(Pose, 12.0 * Rise - 34.0 * Duck, 0.0, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, 10.0 * Rise - 16.0 * Duck);
        for (const TCHAR Side : {TEXT('l'), TEXT('r')})
        {
            const double S = Side == TEXT('l') ? 1.0 : -1.0;
            const FVector Hang(0.32 * S, 0.15, -0.95);
            Pose.Arm(Side, FMath::Lerp(FMath::Lerp(Hang, FVector(0.8 * S, 0.1, 0.75), Rise), FVector(0.70 * S, 0.45, 0.55), Duck),
                FMath::Lerp(FMath::Lerp(Hang, FVector(0.55 * S, 0.1, 1.0), Rise), FVector(-0.75 * S, -0.15, 0.50), Duck),
                FMath::Lerp(FMath::Lerp(Hang, FVector(0.45 * S, 0.1, 1.0), Rise), FVector(-0.9 * S, -0.35, 0.0), Duck));
        }
        Pose.PlantFeet(FVector(18.0 * Rise, 0.0, 36.0 * Rise), FVector(-18.0 * Rise, 0.0, 36.0 * Rise));
    }

    /** Down on a seat this high above the feet, knees apart. Spread runs from 0 to about 0.5. */
    void SitDown(FEmotePose& Pose, const double Height, const double Spread, const FVector& Thigh, const FVector& Shin)
    {
        Pose.Pelvis(FVector(0.0, 0.0, Height - Pose.At(TEXT("pelvis")).Z), FQuat::Identity);
        for (const double S : {1.0, -1.0})
        {
            const FString Side = S > 0.0 ? TEXT("_l") : TEXT("_r");
            const FString Hip = TEXT("thigh") + Side, Knee = TEXT("calf") + Side, Foot = TEXT("foot") + Side, Ball = TEXT("ball") + Side;
            Pose.Aim(*Hip, *Knee, FVector((Thigh.X + Spread) * S, Thigh.Y, Thigh.Z));
            Pose.Aim(*Knee, *Foot, FVector(Shin.X * S, Shin.Y, Shin.Z));
            Pose.Aim(*Foot, *Ball, FVector(0.25 * S, 1.0, -0.25));
        }
    }

    /** Beaten: slumped on a stool, elbow on the knee, rubbing her forehead. */
    void PoseMomSlump(FEmotePose& Pose, const double T)
    {
        const double Sigh = Wave(0.25, T);
        const double Rub = Wave(1.0, T);
        Pose.Reset(0.0, false);
        SitDown(Pose, 50.0, 0.32, FVector(0.0, 1.0, -0.04), FVector(0.04, 0.10, -1.0));
        LeanSpine(Pose, -40.0 + 3.0 * Sigh, 5.0, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, -8.0 + 3.0 * Sigh);
        const FVector Knee = Pose.At(TEXT("calf_r")) + FVector(2.0, -4.0, 8.0);
        Pose.Aim(TEXT("upperarm_r"), TEXT("lowerarm_r"), Knee - Pose.At(TEXT("upperarm_r")));
        const FVector Brow = Pose.At(TEXT("head")) + FVector(-3.0 + 3.5 * Rub, 13.0, 9.0);
        Pose.Aim(TEXT("lowerarm_r"), TEXT("hand_r"), Brow - EmoteUp * 7.0 - EmoteLeft * 5.0 - Pose.At(TEXT("lowerarm_r")));
        Pose.Aim(TEXT("hand_r"), TEXT("middle_01_r"), Brow - Pose.At(TEXT("hand_r")));
        Pose.Arm(TEXT('l'), FVector(0.30, 0.45, -0.85), FVector(-0.30, 0.30 + 0.04 * Sigh, -0.90), FVector(-0.15, 0.15, -1.0));
    }

    /** On the floor hugging their knees, with a sniff that shakes the shoulders. */
    void PoseKidSulk(FEmotePose& Pose, const double T)
    {
        const double Into = FMath::Fmod(T, 1.5);
        const double Sniff = FMath::Exp(-FMath::Square((Into - 0.35) / 0.09)) + 0.7 * FMath::Exp(-FMath::Square((Into - 0.62) / 0.08));
        const double Rock = Wave(1.0 / 3.0, T);
        Pose.Reset(0.0, false);
        SitDown(Pose, 13.0 + 1.5 * Sniff, 0.16, FVector(0.0, 0.72, 0.70), FVector(-0.02, 0.38, -0.92));
        LeanSpine(Pose, -24.0 + 9.0 * Sniff, 5.0 * Rock, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, -10.0 + 13.0 * Sniff);
        Pose.Turn(TEXT("head"), EmoteUp, 12.0 * Rock);
        Pose.Arm(TEXT('l'), FVector(0.55, 0.80, -0.25 + 0.15 * Sniff), FVector(-0.75, 0.65, -0.20), FVector(-1.0, 0.1, -0.2));
        Pose.Arm(TEXT('r'), FVector(-0.55, 0.80, -0.25 + 0.15 * Sniff), FVector(0.75, 0.65, -0.05), FVector(1.0, 0.1, -0.1));
    }

    /** Both hands on the bars, shaking them. */
    void PoseKidRattle(FEmotePose& Pose, const double T)
    {
        const double Shake = Wave(5.0, T);
        const double Look = Wave(0.5, T);
        Pose.Reset(0.0, false);
        Pose.Pelvis(FVector(2.0 * Look, 4.0 * Shake, -6.0), FQuat::Identity);
        LeanSpine(Pose, 5.0 - 9.0 * Shake, 4.0 * Look, 0.0);
        Pose.Turn(TEXT("head"), EmoteLeft, 9.0 + 7.0 * Shake);
        Pose.Turn(TEXT("head"), EmoteForward, 12.0 * Look);
        for (const TCHAR Side : {TEXT('l'), TEXT('r')})
        {
            const double S = Side == TEXT('l') ? 1.0 : -1.0;
            Pose.Arm(Side, FVector(0.55 * S, 0.80, 0.05 - 0.12 * Shake), FVector(0.05 * S, 1.0, 0.55), FVector(0.0, 0.7, 0.9));
            Pose.Fist(Side, false);
        }
        Pose.PlantFeet(FVector(4.0, 0.0, 0.0), FVector(-4.0, 0.0, 0.0));
    }

    struct FEmoteKind
    {
        const TCHAR* Name;
        double Seconds;
        void (*Act)(FEmotePose& Pose, double T, double Length);
    };

    const FEmoteKind EmoteKinds[] = {
        {TEXT("PointAndLaugh"), 3.2, [](FEmotePose& Pose, double T, double) { PosePointAndLaugh(Pose, T); }},
        {TEXT("Tantrum"), 3.5, [](FEmotePose& Pose, double T, double) { PoseTantrum(Pose, T); }},
        {TEXT("FingerWag"), 3.0, [](FEmotePose& Pose, double T, double) { PoseFingerWag(Pose, T); }},
        {TEXT("VictoryDance"), 4.0, [](FEmotePose& Pose, double T, double) { PoseVictoryDance(Pose, T); }},
        {TEXT("SpinTPose"), 3.2, PoseSpinTPose},
        {TEXT("LegoHop"), HouseMischiefTuning::LegoHopSeconds, [](FEmotePose& Pose, double T, double) { PoseLegoHop(Pose, T); }},
        {TEXT("MomWait"), HouseStageShow::LoopSeconds, PoseMomWait},
        {TEXT("MomSlap"), 2.0 * HouseStageShow::SlapEvery, PoseMomSlap},
        {TEXT("KidPeek"), 4.0, [](FEmotePose& Pose, double T, double) { PoseKidPeek(Pose, T); }},
        {TEXT("KidInnocent"), 4.0, [](FEmotePose& Pose, double T, double) { PoseKidInnocent(Pose, T); }},
        {TEXT("KidBounce"), 0.7, PoseKidBounce},
        {TEXT("Toot"), 1.8, [](FEmotePose& Pose, double T, double) { PoseToot(Pose, T); }},
        {TEXT("MomSlump"), 4.0, [](FEmotePose& Pose, double T, double) { PoseMomSlump(Pose, T); }},
        {TEXT("KidSulk"), 3.0, [](FEmotePose& Pose, double T, double) { PoseKidSulk(Pose, T); }},
        {TEXT("KidRattle"), 2.0, [](FEmotePose& Pose, double T, double) { PoseKidRattle(Pose, T); }},
        {TEXT("Startle"), 1.3, [](FEmotePose& Pose, double T, double) { PoseStartle(Pose, T); }},
    };
}
#endif

bool UHouseEditorTools::AuthorEmote(UAnimSequence* Output, const UAnimSequence* Idle, const FString& Kind)
{
#if WITH_EDITOR
    if (!Output || !Idle || Output == Idle || !Output->GetSkeleton() || Output->GetSkeleton() != Idle->GetSkeleton())
    {
        return false;
    }
    const FEmoteKind* Act = nullptr;
    for (const FEmoteKind& Candidate : EmoteKinds)
    {
        if (Kind == Candidate.Name) { Act = &Candidate; }
    }
    if (!Act)
    {
        return false;
    }
    const double Length = Act->Seconds;
    constexpr int32 Rate = 30;
    const int32 Frames = FMath::RoundToInt(Length * Rate);
    const FReferenceSkeleton& Skeleton = Output->GetSkeleton()->GetReferenceSkeleton();
    const int32 Bones = Skeleton.GetRawBoneNum();
    TArray<TArray<FVector>> Positions;
    TArray<TArray<FQuat>> Rotations;
    TArray<TArray<FVector>> Scales;
    Positions.SetNum(Bones);
    Rotations.SetNum(Bones);
    Scales.SetNum(Bones);

    FEmotePose Pose(Skeleton, *Idle);
    for (int32 Frame = 0; Frame <= Frames; ++Frame)
    {
        const double T = static_cast<double>(Frame) / Rate;
        Act->Act(Pose, T, Length);
        Pose.SyncIkBones();
        for (int32 Bone = 0; Bone < Bones; ++Bone)
        {
            FQuat Rotation = Pose.Local[Bone].GetRotation().GetNormalized();
            if (Frame > 0)
            {
                Rotation.EnforceShortestArcWith(Rotations[Bone].Last());
            }
            Positions[Bone].Add(Pose.Local[Bone].GetTranslation());
            Rotations[Bone].Add(Rotation);
            Scales[Bone].Add(Pose.Local[Bone].GetScale3D());
        }
    }

    IAnimationDataController& Controller = Output->GetController();
    Controller.OpenBracket(NSLOCTEXT("MomsSlipper", "AuthorEmote", "Author emote"), false);
    Controller.RemoveAllBoneTracks(false);
    Controller.SetFrameRate(FFrameRate(Rate, 1), false);
    Controller.SetNumberOfFrames(FFrameNumber(Frames), false);
    int32 Authored = 0;
    for (int32 Bone = 0; Bone < Bones; ++Bone)
    {
        const FName Name = Skeleton.GetBoneName(Bone);
        Controller.AddBoneCurve(Name, false);
        Authored += Controller.SetBoneTrackKeys(Name, Positions[Bone], Rotations[Bone], Scales[Bone], false);
    }
    Controller.CloseBracket(false);
    Output->Notifies.Reset();
    Output->bEnableRootMotion = false;
    Output->MarkPackageDirty();
    return Authored == Bones;
#else
    return false;
#endif
}

bool UHouseEditorTools::AuthorMantleRoot(UAnimSequence* Sequence)
{
#if WITH_EDITOR
    if (!Sequence)
    {
        return false;
    }

    const IAnimationDataModel* Model = Sequence->GetDataModel();
    const FName Root(TEXT("root"));
    const int32 NumKeys = Model->GetNumberOfKeys();
    if (NumKeys < 2)
    {
        return false;
    }

    IAnimationDataController& Controller = Sequence->GetController();
    const bool bOriginalTrack = Model->IsValidBoneTrackName(Root);
    const FTransform Basis = bOriginalTrack ? Model->GetBoneTrackTransform(Root, FFrameNumber(0)) : FTransform::Identity;
    TArray<FVector> Positions;
    TArray<FQuat> Rotations;
    TArray<FVector> Scales;
    for (int32 Index = 0; Index < NumKeys; ++Index)
    {
        const double Alpha = static_cast<double>(Index) / (NumKeys - 1);
        const double Rise = FMath::SmoothStep(0.0, .60, Alpha);
        const double Forward = FMath::SmoothStep(.16, .94, Alpha);
        Positions.Add(Basis.GetTranslation() + FVector(0, Forward * 180, Rise * 190));
        Rotations.Add(Basis.GetRotation());
        Scales.Add(Basis.GetScale3D());
    }

    Controller.OpenBracket(NSLOCTEXT("MomsSlipper", "AuthorMantleRoot", "Author mantle root"), false);
    if (!bOriginalTrack)
    {
        Controller.AddBoneCurve(Root, false);
    }
    const bool bWroteKeys = Controller.SetBoneTrackKeys(Root, Positions, Rotations, Scales, false);
    Controller.CloseBracket(false);
    Sequence->bEnableRootMotion = true;
    Sequence->bForceRootLock = true;
    Sequence->MarkPackageDirty();
    return bWroteKeys;
#else
    return false;
#endif
}

bool UHouseEditorTools::AddMantleWindow(UAnimMontage* Montage)
{
#if WITH_EDITOR
    if (!Montage)
    {
        return false;
    }
    for (const FAnimNotifyEvent& Event : Montage->Notifies)
    {
        if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UAnimNotifyState_MotionWarping>())
        {
            return true;
        }
    }

    const FName Track(TEXT("Mantle warp"));
    UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage, Track);
    UAnimNotifyState_MotionWarping* Notify = Cast<UAnimNotifyState_MotionWarping>(
        UAnimationBlueprintLibrary::AddAnimationNotifyStateEvent(Montage, Track, 0.f,
            Montage->GetPlayLength() * .95f, UAnimNotifyState_MotionWarping::StaticClass()));
    if (!Notify)
    {
        return false;
    }

    URootMotionModifier_SkewWarp* Warp = NewObject<URootMotionModifier_SkewWarp>(Notify);
    Warp->WarpTargetName = TEXT("MantleLedge");
    Warp->bIgnoreZAxis = false;
    Notify->RootMotionModifier = Warp;
    Montage->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}

bool UHouseEditorTools::AddMantleSlot(UAnimBlueprint* Blueprint)
{
#if WITH_EDITOR
    if (!Blueprint)
    {
        return false;
    }
    for (UEdGraph* Graph : Blueprint->FunctionGraphs)
    {
        UAnimGraphNode_Root* Root = nullptr;
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            if (const UAnimGraphNode_Slot* ExistingSlot = Cast<UAnimGraphNode_Slot>(Node);
                ExistingSlot && ExistingSlot->Node.SlotName == TEXT("DefaultSlot"))
            {
                return true;
            }
            if (UAnimGraphNode_Root* AnimRoot = Cast<UAnimGraphNode_Root>(Node))
            {
                Root = AnimRoot;
            }
        }

        if (!Root)
        {
            continue;
        }
        UEdGraphPin* Result = Root->FindPin(TEXT("Result"), EGPD_Input);
        if (!Result || Result->LinkedTo.Num() != 1)
        {
            continue;
        }

        UEdGraphPin* Source = Result->LinkedTo[0];
        Graph->Modify();
        Root->Modify();
        Root->NodePosX += 270;
        FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
        UAnimGraphNode_Slot* Slot = SlotCreator.CreateNode();
        Slot->Node.SlotName = TEXT("DefaultSlot");
        Slot->NodePosX = Root->NodePosX - 250;
        Slot->NodePosY = Root->NodePosY;
        SlotCreator.Finalize();

        UEdGraphPin* SlotInput = Slot->FindPin(TEXT("Source"), EGPD_Input);
        UEdGraphPin* SlotOutput = Slot->FindPin(TEXT("Pose"), EGPD_Output);
        if (!SlotInput || !SlotOutput)
        {
            return false;
        }

        Result->BreakLinkTo(Source);
        const UEdGraphSchema* Schema = Graph->GetSchema();
        if (!Schema->TryCreateConnection(Source, SlotInput) || !Schema->TryCreateConnection(SlotOutput, Result))
        {
            return false;
        }

        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        return CompileHouseBlueprint(Blueprint);
    }
#endif
    return false;
}

bool UHouseEditorTools::ConfigureDodgeRoll(UAnimSequence* Sequence, UAnimBlueprint* Blueprint)
{
#if WITH_EDITOR
    if (!Sequence || !Blueprint || !Blueprint->TargetSkeleton || !AddMantleSlot(Blueprint))
    {
        return false;
    }

    const IAnimationDataModel* Model = Sequence->GetDataModel();
    const FName RootBone(TEXT("root"));
    if (!Model || Model->GetNumberOfKeys() < 2 || !Model->IsValidBoneTrackName(RootBone))
    {
        return false;
    }
    const FVector Travel = Model->GetBoneTrackTransform(RootBone, FFrameNumber(Model->GetNumberOfKeys() - 1)).GetLocation()
        - Model->GetBoneTrackTransform(RootBone, FFrameNumber(0)).GetLocation();
    if (Travel.IsNearlyZero() || (Sequence->GetSkeleton() != Blueprint->TargetSkeleton &&
        !Sequence->ReplaceSkeleton(Blueprint->TargetSkeleton)))
    {
        return false;
    }
    Sequence->Modify();
    Sequence->bEnableRootMotion = true;
    Sequence->RootMotionRootLock = ERootMotionRootLock::AnimFirstFrame;
    Sequence->MarkPackageDirty();

    TArray<UAnimGraphNode_Slot*> Slots;
    FBlueprintEditorUtils::GetAllNodesOfClass(Blueprint, Slots);
    for (UAnimGraphNode_Slot* Slot : Slots)
    {
        if (Slot->Node.SlotName != TEXT("DefaultSlot"))
        {
            continue;
        }
        UEdGraphPin* SlotOutput = Slot->FindPin(TEXT("Pose"), EGPD_Output);
        if (!SlotOutput || SlotOutput->LinkedTo.Num() != 1)
        {
            return false;
        }

        Blueprint->Modify();
        Slot->Modify();
        Slot->Node.bAlwaysUpdateSourcePose = true;
        UEdGraphPin* Target = SlotOutput->LinkedTo[0];
        if (!Target->GetOwningNode()->IsA<UAnimGraphNode_Inertialization>())
        {
            UEdGraph* Graph = Slot->GetGraph();
            Graph->Modify();
            Target->GetOwningNode()->Modify();
            Target->GetOwningNode()->NodePosX += 250;
            FGraphNodeCreator<UAnimGraphNode_Inertialization> Creator(*Graph);
            UAnimGraphNode_Inertialization* Inertialization = Creator.CreateNode();
            Inertialization->NodePosX = Slot->NodePosX + 250;
            Inertialization->NodePosY = Slot->NodePosY;
            Creator.Finalize();
            UEdGraphPin* Input = Inertialization->FindPin(TEXT("Source"), EGPD_Input);
            UEdGraphPin* Output = Inertialization->FindPin(TEXT("Pose"), EGPD_Output);
            if (!Input || !Output)
            {
                return false;
            }

            SlotOutput->BreakLinkTo(Target);
            const UEdGraphSchema* Schema = Graph->GetSchema();
            if (!Schema->TryCreateConnection(SlotOutput, Input) || !Schema->TryCreateConnection(Output, Target))
            {
                return false;
            }
        }

        TArray<UAnimStateTransitionNode*> Transitions;
        FBlueprintEditorUtils::GetAllNodesOfClass(Blueprint, Transitions);
        for (UAnimStateTransitionNode* Transition : Transitions)
        {
            UAnimStateNode* Land = Cast<UAnimStateNode>(Transition->GetNextState());
            const UAnimStateNodeBase* Source = Transition->GetPreviousState();
            if (Land && Land->GetStateName() == TEXT("Land"))
            {
                Land->Modify();
                Land->bAlwaysResetOnEntry = true;
                Transition->Modify();
                Transition->CrossfadeDuration = 0.08f;
                Transition->LogicType = ETransitionLogicType::TLT_Inertialization;
            }
            else if (Source && Source->GetStateName() == TEXT("Land") && Transition->bAutomaticRuleBasedOnSequencePlayerInState)
            {
                Transition->Modify();
                Transition->CrossfadeDuration = 0.08f;
                Transition->AutomaticRuleTriggerTime = 0.08f;
            }
        }
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        return CompileHouseBlueprint(Blueprint);
    }
#endif
    return false;
}

bool UHouseEditorTools::BuildRandomSoundCue(USoundCue* Cue, const TArray<USoundWave*>& Waves, float PitchMin, float PitchMax,
    float VolumeMin, float VolumeMax, float FalloffDistance)
{
#if WITH_EDITOR
    TArray<USoundWave*> Valid;
    for (USoundWave* Wave : Waves)
    {
        if (Wave)
        {
            Valid.Add(Wave);
        }
    }
    if (!Cue || Valid.IsEmpty())
    {
        return false;
    }

    // Expects a freshly created cue: the import script deletes and recreates cues before calling this.
    Cue->Modify();
    Cue->FirstNode = nullptr;

    USoundNodeModulator* Modulator = Cue->ConstructSoundNode<USoundNodeModulator>();
    Modulator->PitchMin = PitchMin;
    Modulator->PitchMax = PitchMax;
    Modulator->VolumeMin = VolumeMin;
    Modulator->VolumeMax = VolumeMax;

    // The editor creates graph pins as nodes and child slots are added, so slots must only be grown
    // through InsertChildNode. A new random node already has two empty slots.
    USoundNodeRandom* Random = Cue->ConstructSoundNode<USoundNodeRandom>();
    Random->bRandomizeWithoutReplacement = true;
    for (int32 Index = 0; Index < Valid.Num() && Index < Random->GetMaxChildNodes(); ++Index)
    {
        USoundNodeWavePlayer* Player = Cue->ConstructSoundNode<USoundNodeWavePlayer>();
        Player->SetSoundWave(Valid[Index]);
        if (Index >= Random->ChildNodes.Num())
        {
            Random->InsertChildNode(Index);
        }
        Random->ChildNodes[Index] = Player;
    }
    while (Random->ChildNodes.Num() > Valid.Num())
    {
        Random->RemoveChildNode(Random->ChildNodes.Num() - 1);
    }
    if (Modulator->ChildNodes.IsEmpty())
    {
        Modulator->InsertChildNode(0);
    }
    Modulator->ChildNodes[0] = Random;
    Cue->FirstNode = Modulator;

    Cue->bOverrideAttenuation = FalloffDistance > 0.f;
    if (Cue->bOverrideAttenuation)
    {
        Cue->AttenuationOverrides.bAttenuate = true;
        Cue->AttenuationOverrides.bSpatialize = true;
        Cue->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
        Cue->AttenuationOverrides.AttenuationShapeExtents = FVector(350.f, 0.f, 0.f);
        Cue->AttenuationOverrides.FalloffDistance = FalloffDistance;
    }

    if (USoundCue::GetSoundCueAudioEditor().IsValid())
    {
        Cue->LinkGraphNodesFromSoundNodes();
    }
    Cue->CacheAggregateValues();
    Cue->PostEditChange();
    Cue->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}

bool UHouseEditorTools::SetLodRange(USkeletalMesh* Mesh, const TArray<float>& ScreenSizes, const int32 MinimumLod)
{
#if WITH_EDITOR
    if (!Mesh || Mesh->GetLODNum() != ScreenSizes.Num() || !ScreenSizes.IsValidIndex(MinimumLod))
    {
        return false;
    }
    Mesh->Modify();
    for (int32 Index = 0; Index < ScreenSizes.Num(); ++Index)
    {
        Mesh->GetLODInfo(Index)->ScreenSize.Default = ScreenSizes[Index];
    }
    Mesh->SetMinLod(MinimumLod);
    Mesh->PostEditChange();
    Mesh->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}
