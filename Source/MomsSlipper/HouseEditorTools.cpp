#include "HouseEditorTools.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimationBlueprintLibrary.h"
#include "AnimGraphNode_Inertialization.h"
#include "AnimGraphNode_RetargetPoseFromMesh.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimStateNode.h"
#include "AnimStateTransitionNode.h"
#include "AnimNotifyState_MotionWarping.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/StaticMesh.h"
#include "HouseHider.h"
#include "K2Node_CallFunction.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_InputKey.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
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

bool UHouseEditorTools::WirePlayDead(UBlueprint* Blueprint)
{
#if WITH_EDITOR
    if (!Blueprint || !Blueprint->ParentClass->IsChildOf(AHouseHider::StaticClass()))
    {
        return false;
    }

    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
    if (!Graph)
    {
        return false;
    }
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        const UK2Node_InputKey* Input = Cast<UK2Node_InputKey>(Node);
        if (Input && Input->InputKey == EKeys::R)
        {
            return !Input->GetPressedPin()->LinkedTo.IsEmpty() && CompileHouseBlueprint(Blueprint);
        }
    }

    Blueprint->Modify();
    Graph->Modify();
    FGraphNodeCreator<UK2Node_InputKey> KeyCreator(*Graph);
    UK2Node_InputKey* Key = KeyCreator.CreateNode();
    Key->InputKey = EKeys::R;
    Key->NodePosX = 0;
    Key->NodePosY = 510;
    KeyCreator.Finalize();

    FGraphNodeCreator<UK2Node_CallFunction> LocalCreator(*Graph);
    UK2Node_CallFunction* Local = LocalCreator.CreateNode();
    Local->SetFromFunction(APawn::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(APawn, IsLocallyControlled)));
    Local->NodePosX = 0;
    Local->NodePosY = 740;
    LocalCreator.Finalize();

    FGraphNodeCreator<UK2Node_IfThenElse> BranchCreator(*Graph);
    UK2Node_IfThenElse* Branch = BranchCreator.CreateNode();
    Branch->NodePosX = 325;
    Branch->NodePosY = 510;
    BranchCreator.Finalize();

    FGraphNodeCreator<UK2Node_CallFunction> ToggleCreator(*Graph);
    UK2Node_CallFunction* Toggle = ToggleCreator.CreateNode();
    Toggle->SetFromFunction(AHouseHider::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(AHouseHider, ToggleRagdoll)));
    Toggle->NodePosX = 560;
    Toggle->NodePosY = 510;
    ToggleCreator.Finalize();

    const UEdGraphSchema* Schema = Graph->GetSchema();
    if (!Schema->TryCreateConnection(Key->GetPressedPin(), Branch->GetExecPin()) ||
        !Schema->TryCreateConnection(Branch->GetThenPin(), Toggle->GetExecPin()) ||
        !Schema->TryCreateConnection(Local->GetReturnValuePin(), Branch->GetConditionPin()))
    {
        return false;
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    return CompileHouseBlueprint(Blueprint);
#else
    return false;
#endif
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
