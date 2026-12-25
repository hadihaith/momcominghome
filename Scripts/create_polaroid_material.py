"""Create /Game/House/Materials/M_Polaroid: how the photos on Mom's fridge are printed (UHouseHighlightCaptureSubsystem).

A UI material with one texture parameter, Photo. Warm, a little faded, dark in the corners and grainy, like film left in a drawer.
"""

import unreal as ue

ASSETS = ue.EditorAssetLibrary
EDIT = ue.MaterialEditingLibrary
FOLDER, NAME = "/Game/House/Materials", "M_Polaroid"

PRINT = """
float3 C = saturate(Photo);
float L = dot(C, float3(0.3, 0.59, 0.11));
// Warm lights, plum shadows, and colours that have faded a little.
C = lerp(C, L * float3(1.10, 0.98, 0.80), 0.16);
C = C * float3(1.05, 1.0, 0.92) + (1.0 - L) * float3(0.010, 0.004, 0.012);
float2 D = (UV - 0.5) * float2(1.0, 0.86);
C *= lerp(1.0, 0.52, smoothstep(0.30, 0.72, length(D)));
// The grain sits on the paper, so it is as coarse however large the photo is shown.
float2 G = floor(UV * float2(640.0, 480.0));
float N = frac(sin(dot(G, float2(12.9898, 78.233))) * 43758.5453) - 0.5;
return saturate(C * (1.0 + 0.11 * N));
"""


def main():
    path = f"{FOLDER}/{NAME}"
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else \
        ue.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, ue.Material, ue.MaterialFactoryNew())
    if not material:
        raise RuntimeError(f"Could not create or load {path}")
    EDIT.delete_all_material_expressions(material)
    material.set_editor_property("material_domain", ue.MaterialDomain.MD_UI)
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_OPAQUE)

    coordinates = EDIT.create_material_expression(material, ue.MaterialExpressionTextureCoordinate, -900, 200)
    photo = EDIT.create_material_expression(material, ue.MaterialExpressionTextureSampleParameter2D, -700, 0)
    photo.set_editor_property("parameter_name", "Photo")
    photo.set_editor_property("texture", ue.load_asset("/Engine/EngineResources/DefaultTexture"))
    look = EDIT.create_material_expression(material, ue.MaterialExpressionCustom, -350, 0)
    look.set_editor_property("description", "Printed on old film")
    look.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    look.set_editor_property("code", PRINT)
    inputs = []
    for name in ("Photo", "UV"):
        entry = ue.CustomInput()
        entry.set_editor_property("input_name", name)
        inputs.append(entry)
    look.set_editor_property("inputs", inputs)
    EDIT.connect_material_expressions(photo, "RGB", look, "Photo")
    EDIT.connect_material_expressions(coordinates, "", look, "UV")
    EDIT.connect_material_property(look, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)

    EDIT.recompile_material(material)
    if not ASSETS.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")
    ue.log_warning(f"POLAROID saved {path}")


if __name__ == "__main__":
    main()
