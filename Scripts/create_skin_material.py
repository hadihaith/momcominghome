"""Create /Game/House/Materials/M_SkinSolid with Color and Roughness parameters."""

import unreal as ue


ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
EDIT = ue.MaterialEditingLibrary

MAT_DIR = "/Game/House/Materials"
MAT_NAME = "M_SkinSolid"
MAT_PATH = f"{MAT_DIR}/{MAT_NAME}"


def main():
    if ASSETS.does_asset_exist(MAT_PATH):
        mat = ASSETS.load_asset(MAT_PATH)
    else:
        mat = TOOLS.create_asset(MAT_NAME, MAT_DIR, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"Could not create or load {MAT_PATH}")

    EDIT.delete_all_material_expressions(mat)

    color_expr = EDIT.create_material_expression(mat, ue.MaterialExpressionVectorParameter, -320, 0)
    color_expr.set_editor_property("parameter_name", "Color")
    color_expr.set_editor_property("default_value", ue.LinearColor(1.0, 1.0, 1.0, 1.0))
    EDIT.connect_material_property(color_expr, "", ue.MaterialProperty.MP_BASE_COLOR)

    rough_expr = EDIT.create_material_expression(mat, ue.MaterialExpressionScalarParameter, -320, 200)
    rough_expr.set_editor_property("parameter_name", "Roughness")
    rough_expr.set_editor_property("default_value", 0.72)
    EDIT.connect_material_property(rough_expr, "", ue.MaterialProperty.MP_ROUGHNESS)

    EDIT.recompile_material(mat)
    if not ASSETS.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {MAT_PATH}")

    ue.log(f"MomsComingHome: created and saved {MAT_PATH}")


if __name__ == "__main__":
    main()
