import unreal as ue


LIFT = "/Game/FreeSampleAnimationSet/Animations/LiftSet/Mannequin/InPlace/Lightweight/02/R/A_Lift_Light_PickUp_0cm_02_R"
IDLE = "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"
CARRY = "/Game/House/Animation/A_MomCarryUpperBody"

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
lift = assets.load_asset(LIFT)
idle = assets.load_asset(IDLE)
output = assets.load_asset(CARRY) if assets.does_asset_exist(CARRY) else assets.duplicate_asset(IDLE, CARRY)
if not (lift and idle and output and ue.HouseEditorTools.author_carry_pose(output, lift, idle)):
    raise RuntimeError("Could not author the layered carry hold")
if not assets.save_loaded_asset(output, only_if_is_dirty=False):
    raise RuntimeError("Could not save the carry pose")
ue.log(f"PLAYPEN ANIMATION: saved {output.get_path_name()} from lift clip ({lift.get_play_length():.2f}s)")
