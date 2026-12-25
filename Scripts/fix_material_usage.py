"""Let every material in the house draw on instanced, lightmapped and Nanite meshes.

A packaged game cannot add these flags itself: it draws the surface with the grey default material instead. GPUs
without Shader Model 6.6 skip Nanite and hit this on the walls, floors, trim and appliance glass.
Run it again after adding materials or rerunning optimize_house_performance.py.
"""

import unreal as ue

MAP = "/Game/House/L_House"
USAGES = (ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, ue.MaterialUsage.MATUSAGE_STATIC_LIGHTING, ue.MaterialUsage.MATUSAGE_NANITE)

library = ue.MaterialEditingLibrary
registry = ue.AssetRegistryHelpers.get_asset_registry()
options = ue.AssetRegistryDependencyOptions()
pending, used = [MAP, "/Game/House/Blueprints/BP_Hider", "/Game/House/Blueprints/BP_Seeker"], set()
while pending:
    package = pending.pop()
    if package in used:
        continue
    used.add(package)
    pending += [str(name) for name in registry.get_dependencies(package, options) or () if str(name).startswith("/Game/")]

fixed = []
for package in sorted(used):
    for data in registry.get_assets_by_package_name(package):
        if str(data.asset_class_path.asset_name) != "Material":
            continue
        material = data.get_asset()
        if material.get_editor_property("material_domain") != ue.MaterialDomain.MD_SURFACE:
            continue
        missing = [usage for usage in USAGES if not library.has_material_usage(material, usage)]
        for usage in missing:
            library.set_base_material_usage(material, usage, True)
        if missing:
            library.recompile_material(material)
            ue.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)
            fixed.append(material.get_name())

# The imported furniture inherits from engine materials, which are not ours to change, so its instances override the flag.
for package in sorted(used):
    for data in registry.get_assets_by_package_name(package):
        if str(data.asset_class_path.asset_name) != "MaterialInstanceConstant":
            continue
        instance = data.get_asset()
        missing = [usage for usage in USAGES if not library.has_material_usage(instance, usage)]
        for usage in missing:
            library.set_material_usage_override(instance, usage, True, True)
        if missing:
            library.update_material_instance(instance)
            ue.EditorAssetLibrary.save_loaded_asset(instance, only_if_is_dirty=False)
            fixed.append(instance.get_path_name())
        if not all(library.has_material_usage(instance, usage) for usage in USAGES):
            raise RuntimeError(f"Could not fix {instance.get_path_name()}")
ue.log_warning(f"USAGE fixed {len(fixed)} materials")
