"""Retarget the Grab3D CC0 Baby Toddler asset to the game's Manny animation driver."""

from pathlib import Path
import sys
import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
from setup_playable_characters import (
    asset, chain_definitions, find_or_create, foot_heading,
    make_animation_blueprint, make_retargeter, save,
)

folder = "/Game/House/Characters/Baby"
baby = asset(f"{folder}/BabyDiapered/SkeletalMeshes/BabyDiapered")
manny = asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
source_rig = asset("/Game/House/Characters/IK_Manny_House")
rig = find_or_create(folder, "IK_Baby", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
controller = ue.IKRigController.get_controller(rig)
controller.set_skeletal_mesh(baby)
controller.set_retarget_root("Hips")
target_bones = ue.new_object(ue.SkeletalMeshComponent)
target_bones.set_skeletal_mesh_asset(baby)
names = (str(target_bones.get_bone_name(i)) for i in range(target_bones.get_num_bones()))
bone_names = {name.casefold(): name for name in names}
existing = {str(chain.get_editor_property("chain_name")) for chain in controller.get_retarget_chains()}
for name, _, (start, end) in chain_definitions():
    start, end = (("Spine", "Spine02") if name == "Spine" else (start, end))
    if name not in existing and start.casefold() in bone_names and end.casefold() in bone_names:
        if str(controller.add_retarget_chain(name, bone_names[start.casefold()], bone_names[end.casefold()], "None")) != name:
            raise RuntimeError(f"Could not create baby chain {name}")
save(rig)
retargeter = make_retargeter(folder, "Baby", "Manny", source_rig, rig)
anim_class = make_animation_blueprint(folder, "Baby", baby, retargeter)

source_yaw = foot_heading(manny, "foot_l", "ball_l")
target_yaw = foot_heading(baby, "LeftFoot", "LeftToeBase")
yaw = round((source_yaw - target_yaw) / 90) * 90
ue.log(f"BABY RETARGET: {len(bone_names)} bones, foot headings {source_yaw:.1f}/{target_yaw:.1f}, mesh yaw {yaw}")
role_path = "/Game/House/Blueprints/BP_Hider"
defaults = ue.get_default_object(ue.EditorAssetLibrary.load_blueprint_class(role_path))
defaults.modify()
defaults.set_editor_property("character_visual_mesh", baby)
defaults.set_editor_property("character_visual_animation", anim_class)
defaults.set_editor_property("character_visual_yaw", float(yaw))
stage = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "RoleBlueprintStaging"
stage.mkdir(exist_ok=True)
if not ue.HouseEditorTools.save_role_blueprint_copy(asset(role_path), str(stage / "BP_Hider.uasset")):
    raise RuntimeError("Could not save the baby player Blueprint")

skeletal_editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
if skeletal_editor.get_num_verts(baby, 1) == 0:
    if not skeletal_editor.regenerate_lod(baby, 3, False, False):
        raise RuntimeError("Could not generate baby mesh LODs")
    save(baby)
ue.log(f"BABY LODS: {tuple(skeletal_editor.get_num_verts(baby, i) for i in range(3))}")
