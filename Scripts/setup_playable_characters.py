"""Build the Mom and Kid IK assets and wire the playable role Blueprints in UE 5.8."""

import math
from pathlib import Path
import unreal as ue


CHARACTERS = "/Game/House/Characters"
MANNEQUINS = "/Game/Characters/Mannequins/Meshes"


def asset(path):
    obj = ue.load_asset(path)
    if not obj:
        raise RuntimeError(f"Missing asset {path}")
    return obj


def find_or_create(folder, name, cls, factory):
    path = f"{folder}/{name}"
    if ue.EditorAssetLibrary.does_asset_exist(path):
        return asset(path)
    return ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)


def save(obj):
    if not ue.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {obj.get_path_name()}")


def chain_definitions():
    yield "Spine", ("spine_01", "spine_05"), ("Spine", "Spine2")
    yield "Neck", ("neck_01", "neck_02"), ("Neck", "Neck")
    yield "Head", ("head", "head"), ("Head", "Head")
    for side, suffix in (("Left", "l"), ("Right", "r")):
        yield f"{side}Clavicle", (f"clavicle_{suffix}", f"clavicle_{suffix}"), (
            f"{side}Shoulder", f"{side}Shoulder")
        yield f"{side}Arm", (f"upperarm_{suffix}", f"hand_{suffix}"), (
            f"{side}Arm", f"{side}Hand")
        yield f"{side}Leg", (f"thigh_{suffix}", f"foot_{suffix}"), (
            f"{side}UpLeg", f"{side}Foot")
        yield f"{side}Toe", (f"ball_{suffix}", f"ball_{suffix}"), (
            f"{side}ToeBase", f"{side}ToeBase")
        for source, target in (("thumb", "Thumb"), ("index", "Index"), ("middle", "Middle"),
                               ("ring", "Ring"), ("pinky", "Pinky")):
            yield f"{side}{target}", (f"{source}_01_{suffix}", f"{source}_03_{suffix}"), (
                f"{side}Hand{target}1", f"{side}Hand{target}3")


def make_rig(folder, name, mesh, target):
    rig = find_or_create(folder, name, ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    controller = ue.IKRigController.get_controller(rig)
    controller.set_skeletal_mesh(mesh)
    controller.set_retarget_root("Hips" if target else "pelvis")
    existing = {str(chain.get_editor_property("chain_name")) for chain in controller.get_retarget_chains()}
    for name, source_bones, target_bones in chain_definitions():
        if name in existing:
            continue
        start, end = target_bones if target else source_bones
        if str(controller.add_retarget_chain(name, start, end, "None")) != name:
            raise RuntimeError(f"Could not create chain {name}")
    save(rig)
    return rig


def make_retargeter(folder, role, driver, source_rig, target_rig):
    retargeter = find_or_create(
        folder, f"RTG_{driver}_To_{role}", ue.IKRetargeter, ue.IKRetargetFactory())
    controller = ue.IKRetargeterController.get_controller(retargeter)
    source = ue.RetargetSourceOrTarget.SOURCE
    target = ue.RetargetSourceOrTarget.TARGET
    controller.set_ik_rig(source, source_rig)
    controller.set_ik_rig(target, target_rig)
    controller.remove_all_ops()
    pelvis = controller.add_retarget_op("/Script/IKRig.IKRetargetPelvisMotionOp")
    fk = controller.add_retarget_op("/Script/IKRig.IKRetargetFKChainsOp")
    if min(pelvis, fk) < 0:
        raise RuntimeError(f"Could not create retarget operations for {role}")
    controller.assign_ik_rig_to_all_ops(source, source_rig)
    controller.assign_ik_rig_to_all_ops(target, target_rig)
    controller.get_op_controller(pelvis).set_source_pelvis_bone("pelvis")
    controller.get_op_controller(pelvis).set_target_pelvis_bone("Hips")
    controller.auto_map_chains(ue.AutoMapChainType.EXACT, True, "None")
    controller.auto_align_all_bones(target, ue.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
    save(retargeter)
    return retargeter


def make_animation_blueprint(folder, role, mesh, retargeter):
    name = f"ABP_{role}_Retarget"
    factory = ue.AnimBlueprintFactory()
    factory.set_editor_property("target_skeleton", mesh.get_editor_property("skeleton"))
    factory.set_editor_property("preview_skeletal_mesh", mesh)
    blueprint = find_or_create(folder, name, ue.AnimBlueprint, factory)
    if not ue.HouseEditorTools.wire_retargeted_pose(blueprint, retargeter):
        raise RuntimeError(f"Could not compile {name}")
    save(blueprint)
    return ue.EditorAssetLibrary.load_blueprint_class(f"{folder}/{name}")


def foot_heading(mesh, foot, toe):
    component = ue.new_object(ue.SkeletalMeshComponent)
    component.set_skeletal_mesh_asset(mesh)

    def ref_position(bone):
        location = ue.Vector()
        while str(bone) != "None":
            index = component.get_bone_index(bone)
            if index < 0:
                raise RuntimeError(f"Missing bone {bone} on {mesh.get_name()}")
            location = component.get_ref_pose_transform(index).transform_location(location)
            bone = component.get_parent_bone(bone)
        return location

    direction = ref_position(toe) - ref_position(foot)
    return math.degrees(math.atan2(direction.y, direction.x))


def setup_role(role, driver, pawn):
    folder = f"{CHARACTERS}/{role}"
    source_mesh = asset(f"{MANNEQUINS}/SKM_{driver}_Simple")
    target_mesh = asset(f"{folder}/{role}/SkeletalMeshes/{role}")
    morph_count = len(target_mesh.get_all_morph_target_names())
    if morph_count < 30 or not target_mesh.get_editor_property("physics_asset"):
        raise RuntimeError(f"{role} is missing facial controls or a physics asset")
    source_rig = make_rig(CHARACTERS, f"IK_{driver}_House", source_mesh, False)
    target_rig = make_rig(folder, f"IK_{role}", target_mesh, True)
    retargeter = make_retargeter(folder, role, driver, source_rig, target_rig)
    anim_class = make_animation_blueprint(folder, role, target_mesh, retargeter)
    pawn_path = f"/Game/House/Blueprints/{pawn}"
    defaults = ue.get_default_object(ue.EditorAssetLibrary.load_blueprint_class(pawn_path))
    source_heading = foot_heading(source_mesh, "foot_l", "ball_l")
    target_heading = foot_heading(target_mesh, "LeftFoot", "LeftToeBase")
    yaw = round((source_heading - target_heading) / 90) * 90
    ue.log(f"CHARACTER_SETUP {role} uses {morph_count} morphs, "
           f"foot headings {source_heading:.1f}/{target_heading:.1f}, mesh yaw {yaw}")
    defaults.modify()
    defaults.set_editor_property("character_visual_mesh", target_mesh)
    defaults.set_editor_property("character_visual_animation", anim_class)
    defaults.set_editor_property("character_visual_yaw", float(yaw))
    stage = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "RoleBlueprintStaging"
    stage.mkdir(exist_ok=True)
    if not ue.HouseEditorTools.save_role_blueprint_copy(asset(pawn_path), str(stage / f"{pawn}.uasset")):
        raise RuntimeError(f"Could not save staged Blueprint {pawn}")


if __name__ == "__main__":
    setup_role("Mom", "Quinn", "BP_Seeker")
    setup_role("Kid", "Manny", "BP_Hider")
