"""Builds /Game/House/Materials/M_KidOutfit, the baby's body with pajamas that can be dyed (HouseKidColors).

The one texture holds the skin, hair and outfit. The sage-green knit is the only part greener than it is red, which makes
the mask: the dye keeps the knit's light and dark, and the skin, hair, face and white and coral trim stay as they are.
"""
import unreal as ue

PATH = "/Game/House/Materials/M_KidOutfit"
TEXTURES = "/Game/House/Characters/Baby/BabyDiapered/Textures"
ASSETS = ue.EditorAssetLibrary


def main():
    if ASSETS.does_asset_exist(PATH):
        ASSETS.delete_asset(PATH)
    edit = ue.MaterialEditingLibrary
    folder, name = PATH.rsplit("/", 1)
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    material.set_editor_property("used_with_skeletal_mesh", True)

    def node(kind, x, y, **properties):
        made = edit.create_material_expression(material, kind, x, y)
        for key, value in properties.items():
            made.set_editor_property(key, value)
        return made

    def texture(asset, sampler, y):
        return node(ue.MaterialExpressionTextureSample, -1500, y, texture=ASSETS.load_asset(f"{TEXTURES}/{asset}"), sampler_type=sampler)

    def link(a, output, b, socket):
        edit.connect_material_expressions(a, output, b, socket)

    base = texture("rig_basecolor", ue.MaterialSamplerType.SAMPLERTYPE_COLOR, 0)
    # Scraps of knit sit among the hair in this texture. Sharper mips keep the hair from bleeding into them, and out of the mask.
    base.set_editor_property("mip_value_mode", ue.TextureMipValueMode.TMVM_MIP_BIAS)
    base.set_editor_property("const_mip_value", -4)
    surface = texture("rig_metallic-rig_roughness", ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, 400)
    normal = texture("rig_normal", ue.MaterialSamplerType.SAMPLERTYPE_NORMAL, 700)

    greener = node(ue.MaterialExpressionSubtract, -1200, 200)
    link(base, "G", greener, "A")
    link(base, "R", greener, "B")
    steep = node(ue.MaterialExpressionMultiply, -1040, 200, const_b=34.0)
    link(greener, "", steep, "A")
    mask = node(ue.MaterialExpressionSaturate, -880, 200)
    link(steep, "", mask, "")

    # The knit's green channel averages 0.40, so this keeps some of its light and dark while the dye sets the colour.
    shade = node(ue.MaterialExpressionMultiply, -1200, -160, const_b=1.5)
    link(base, "G", shade, "A")
    floor = node(ue.MaterialExpressionAdd, -1040, -160, const_b=0.30)
    link(shade, "", floor, "A")
    color = node(ue.MaterialExpressionVectorParameter, -1040, -340, parameter_name="Color", default_value=ue.LinearColor(0.27, 0.38, 0.29, 1))
    dyed = node(ue.MaterialExpressionMultiply, -800, -240)
    link(color, "", dyed, "A")
    link(floor, "", dyed, "B")
    chosen = node(ue.MaterialExpressionLinearInterpolate, -560, 0)
    link(base, "RGB", chosen, "A")
    link(dyed, "", chosen, "B")
    link(mask, "", chosen, "Alpha")

    edit.connect_material_property(chosen, "", ue.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(surface, "G", ue.MaterialProperty.MP_ROUGHNESS)
    edit.connect_material_property(surface, "B", ue.MaterialProperty.MP_METALLIC)
    edit.connect_material_property(normal, "RGB", ue.MaterialProperty.MP_NORMAL)
    edit.recompile_material(material)
    if not ASSETS.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {PATH}")
    ue.log_warning(f"OUTFIT {PATH}")


if __name__ == "__main__":
    main()
