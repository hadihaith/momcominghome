"""The house's shared materials: two masters and one palette, so every pack looks painted by the same hand.

M_HouseWorldAlignedPBR  walls, floors, rugs and ground. Everything is projected from world space, so every floorboard and tile
                        is the same size however the box underneath is stretched. A photo texture only brings its detail: the
                        colour is the palette's Tint and the shine its Roughness. It can also lay tiles, tuft a carpet, wear
                        concrete, print wallpaper and give a rug its border.
M_HouseFinish           furniture, trim and toys. Colours come from the mesh's texture atlas or the palette. Boxes get softly
                        rounded, slightly worn edges; wood gets grain, cloth a weave and paint the marks of its brush.
M_HouseWindowGlass, M_HouseCurtainFabric, M_HouseDuskSky and M_HouseSuburb are the windows, what hangs in them and what they
look out at.

Nothing here is brighter than BRIGHTEST. Lumen bounces light from wall to wall, and white paint would hand nearly all of it on until
every shadow in the room is washed out.

The level scripts lay the house out with flat colours (M_Wood, M_Trim...); PLAIN says which finish each of them becomes.
furnish_rooms.py decides which room gets which walls and floor.
"""

from pathlib import Path
import sys

import unreal as ue

if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_yard_meshes import SUBURB

IMPORTED = "/Game/House/Imported"
SURFACE_FOLDER = f"{IMPORTED}/Materials"
MATERIAL_FOLDER = "/Game/House/Materials"
FINISH_FOLDER = f"{MATERIAL_FOLDER}/Finishes"
ASSETS = ue.EditorAssetLibrary
EDIT = ue.MaterialEditingLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
FLAT_COLOR = "/Engine/EngineResources/WhiteSquareTexture"
FLAT_NORMAL = "/Engine/EngineMaterials/FlatNormal"
BRIGHTEST = 0.80

# Where a point sits on its own box, in centimetres from each edge. Shared by rug borders and rounded edges.
BOX_EDGES = """
float3 size = float3(length(AxisX), length(AxisY), length(AxisZ));
float3 axes[3] = { AxisX / size.x, AxisY / size.y, AxisZ / size.z };
float3 gap = (50.0 - abs(Local)) * size;
"""

SURFACE_CODE = """
struct Grid
{
    float dice(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
    float soft(float2 p)
    {
        float2 i = floor(p), f = p - i;
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(dice(i), dice(i + float2(1, 0)), f.x), lerp(dice(i + float2(0, 1)), dice(i + 1.0), f.x), f.y);
    }
};
Grid grid;
float3 a = abs(N);
bool isFlat = a.z > 0.5;
bool alongY = a.x > a.y;
float3 T = isFlat || !alongY ? float3(1, 0, 0) : float3(0, 1, 0);
float3 B = isFlat ? float3(0, 1, 0) : float3(0, 0, -1);
float2 at = float2(dot(P, T), dot(P, B));
float2 uv = at / max(TileSize, 1.0);
float footprint = max(length(fwidth(at)), 0.001);

// The texture's own average is divided out, so Tint is the colour you get and Roughness the shine.
float3 photo = Texture2DSample(ColorTex, ColorTexSampler, uv).rgb;
float3 mean = max(Texture2DSampleLevel(ColorTex, ColorTexSampler, uv, 12).rgb, 0.02);
float3 detail = clamp(photo / mean, 0.15, 2.4);
detail = lerp(dot(detail, 0.3333).xxx, detail, 0.45);
float3 color = Tint.rgb * lerp(1.0, detail, Contrast);
// A slow drift hides the repeat.
color *= 1.0 + 0.07 * sin(dot(P, float3(0.0061, 0.0043, 0.0052))) * sin(dot(P, float3(-0.0037, 0.0071, 0.0063)));
float2 bump = UnpackNormalMap(Texture2DSample(NormalTex, NormalTexSampler, uv)).xy * NormalStrength;
float3 tilt = T * bump.x + B * bump.y;
float shine = Texture2DSample(RoughTex, RoughTexSampler, uv).r / max(Texture2DSampleLevel(RoughTex, RoughTexSampler, uv, 12).r, 0.05) - 1.0;
float rough = Roughness + RoughRange * clamp(2.5 * shine, -1.0, 1.0);

if (Layout > 0.5)
{
    // Laid tiles, 1: twice as wide as high, every other row moved by half. 2: six-sided. `d` is the way to the joint in cm.
    float2 cell, away;
    float d;
    if (Layout < 1.5)
    {
        float2 size = float2(LaidSize, 0.5 * LaidSize);
        float row = floor(at.y / size.y);
        float2 q = float2(at.x / size.x + 0.5 * frac(0.5 * row) * 2.0, at.y / size.y);
        cell = floor(q);
        float2 c = (frac(q) - 0.5) * size, e = 0.5 * size - abs(c);
        d = min(e.x, e.y);
        away = e.x < e.y ? float2(sign(c.x), 0) : float2(0, sign(c.y));
    }
    else
    {
        float2 step_ = LaidSize * float2(1.0, 1.7320508);
        float2 one = at - step_ * floor(at / step_) - 0.5 * step_, half_ = at - 0.5 * step_;
        float2 two = half_ - step_ * floor(half_ / step_) - 0.5 * step_;
        float2 c = dot(one, one) < dot(two, two) ? one : two;
        cell = round((at - c) / (0.5 * step_));
        float slant = dot(abs(c), float2(0.5, 0.8660254));
        d = 0.5 * LaidSize - max(abs(c.x), slant);
        away = abs(c.x) > slant ? float2(sign(c.x), 0) : float2(0.5, 0.8660254) * sign(c);
    }
    float blur = max(0.75 * footprint, 0.12);
    float grout = 1.0 - smoothstep(Joint - blur, Joint + blur, d);
    float close = saturate(3.0 / footprint - 0.3);
    float lip = saturate(1.0 - (d - Joint) / 1.5) * (1.0 - grout);
    color = lerp(color * (1.0 + 0.16 * (grid.dice(cell) - 0.5)), GroutTint.rgb, grout * saturate(5.0 * Joint / footprint));
    tilt += close * (0.42 * lip * (T * away.x + B * away.y) + (1.0 - grout) * 0.030 * (T * (grid.dice(cell + 7.0) - 0.5) + B * (grid.dice(cell + 19.0) - 0.5)));
    // Never quite dry: broad patches shine more than others.
    rough = lerp(rough + 1.6 * RoughRange * (grid.soft(at / 74.0) - 0.5), 0.86, grout);
}
if (Pile > 0.0)
{
    // Carpet: tufts up close, the marks of a vacuum cleaner from afar, and a soft rim where you look along it.
    float2 t = at / 1.7;
    float tuft = 0.6 * grid.soft(t) + 0.4 * grid.soft(2.3 * t + 17.0), close = saturate(1.9 / footprint - 0.25);
    float2 lean = float2(grid.soft(t + float2(0.5, 0)) - grid.soft(t - float2(0.5, 0)), grid.soft(t + float2(0, 0.5)) - grid.soft(t - float2(0, 0.5)));
    float comb = smoothstep(-0.25, 0.25, sin(at.x * 0.052 + 1.4 * grid.soft(at / 240.0)));
    color *= 1.0 + Pile * (0.75 * close * (tuft - 0.5) + 0.035 * (comb - 0.5) + 0.06 * (grid.soft(at / 58.0) - 0.5));
    color *= 1.0 + 0.45 * Pile * pow(1.0 - saturate(abs(dot(N, V))), 3.0);
    tilt -= 0.55 * Pile * close * (T * lean.x + B * lean.y);
}
if (Wear > 0.0)
{
    float2 blotch = float2(grid.soft(at / 210.0), grid.soft(at / 63.0 + 11.0));
    float worn = smoothstep(0.42, 0.78, 0.62 * blotch.x + 0.38 * blotch.y);
    color *= 1.0 - Wear * (0.34 * worn - 0.09 * blotch.y);
    rough += Wear * 0.22 * (worn - 0.35);
}
if (Pattern > 0.0 && !isFlat)
{
    // Wallpaper, tone on tone.
    float stripe = smoothstep(0.65, 0.99, cos(at.x * 0.106));
    float2 petal = frac(float2(at.x, P.z) / float2(59, 74)) - 0.5;
    float leaf = saturate(1.0 - 6.0 * abs(petal.x - 0.24 * sin(petal.y * 9.0)) - 2.5 * abs(petal.y));
    color *= 1.0 + Pattern * (0.075 * stripe + 0.07 * leaf);
}
if (Stars > 0.0)
{
    // Five-pointed stars with dots between them, on wallpaper and on the play rugs.
    float row = floor(at.y / Stars);
    float2 q = float2(at.x / Stars + 0.5 * frac(0.5 * row) * 2.0, at.y / Stars);
    float2 id = floor(q), c = (frac(q) - 0.5) * Stars;
    float r = length(c), turn = (atan2(c.x, -c.y) + 0.5 * (grid.dice(id) - 0.5)) / 1.2566371;
    float fold = abs(frac(turn + 0.5) - 0.5) * 1.2566371, tip = Stars * (0.17 + 0.07 * grid.dice(id + 3.0));
    float2 edge = float2(0.47 * tip * 0.8090170 - tip, 0.47 * tip * 0.5877853);
    float star = dot(r * float2(cos(fold), sin(fold)) - float2(tip, 0), normalize(float2(edge.y, -edge.x)));
    float2 dot_ = float2(abs(c.x) - 0.5 * Stars, c.y);
    float mark = min(star, length(dot_) - 0.045 * Stars), blur = max(0.7 * footprint, 0.3);
    color = lerp(color, StarTint.rgb * lerp(1.0, detail, Contrast), 1.0 - smoothstep(-blur, blur, mark));
}
if (Border > 0.0)
{
    float edge = 1e5;
    for (int k = 0; k < 3; ++k) { if (abs(dot(N, axes[k])) < 0.7) { edge = min(edge, gap[k]); } }
    float soft = max(fwidth(edge), 0.6);
    float band = smoothstep(-soft, soft, edge - 0.35 * Border) * (1.0 - smoothstep(-soft, soft, edge - Border));
    float thin = smoothstep(-soft, soft, edge - 1.25 * Border) * (1.0 - smoothstep(-soft, soft, edge - 1.42 * Border));
    color = lerp(color, BorderTint.rgb * lerp(1.0, detail, Contrast), saturate(band + thin));
}
Rough = clamp(rough, 0.12, 0.97);
WorldNormal = normalize(N + tilt);
return min(color, BRIGHTEST);
"""

FINISH_CODE = """
float3 color = Tint.rgb * Texture2DSample(ColorTex, ColorTexSampler, UV).rgb;
float3 normal = N;
float3 cm = Local * size;
float footprint = max(length(fwidth(cm)), 0.001);
if (Bevel > 0.0 && all(abs(Local) < 50.1))
{
    // Boxes only: round the shading over every edge and rub a little paint off it. A model reaches further than a box's 50.
    float worn = 0.0;
    for (int k = 0; k < 3; ++k)
    {
        float reach = min(Bevel, 0.22 * size[k]);
        float e = saturate(1.0 - max(gap[k], 0.0) / reach) * step(abs(dot(N, axes[k])), 0.7) * saturate(2.5 * reach / footprint - 0.5);
        normal += axes[k] * sign(Local[k]) * e * e * 0.95;
        worn = max(worn, e);
    }
    color *= 1.0 + 0.12 * worn;
}
float grain = 0.0, stroke = 0.0;
if (Grain + Brush > 0.0)
{
    // Boxes are sawn along their longest side; anything else is upright, with the grain of its top running along X.
    float3 at = Bevel > 0.0 ? cm : P;
    float3 facing = Bevel > 0.0 ? float3(abs(dot(N, axes[0])), abs(dot(N, axes[1])), abs(dot(N, axes[2]))) : abs(N);
    float3 reach = Bevel > 0.0 ? size : facing.z > 0.6 ? float3(3, 2, 1) : float3(1, 2, 3);
    int along = reach.x >= reach.y && reach.x >= reach.z ? 0 : reach.y >= reach.z ? 1 : 2;
    int one = (along + 1) % 3, two = (along + 2) % 3;
    int across = facing[one] < facing[two] ? one : two;
    float ring = at[across] * 0.55 + 1.7 * sin(at[along] * 0.019 + at[across] * 0.045) + 0.5 * sin(at[along] * 0.061);
    // Paint is brushed on the way the wood runs.
    stroke = Brush * (0.6 * sin(at[across] * 4.3 + 1.5 * sin(at[along] * 0.05)) + 0.4 * sin(at[across] * 9.7 + at[along] * 0.03)) * saturate(1.4 / footprint - 0.3);
    // Spelled out, because Shader Model 5 cannot write to normal[across].
    normal += (Bevel > 0.0 ? 0.0 : 0.045 * stroke) * float3(across == 0, across == 1, across == 2);
    grain = 0.065 * sin(ring) * saturate(4.0 / footprint - 0.5) + 0.04 * sin(ring * 3.7 + at[along] * 0.05) * saturate(1.3 / footprint - 0.5);
    grain *= Grain;
    color *= 1.0 + grain;
}
if (Weave > 0.0)
{
    float thread = sin(P.x * 2.6 + P.z * 0.4) * sin(P.y * 2.5 + P.z * 2.2) * saturate(1.2 / footprint - 0.3);
    color *= 1.0 + 0.10 * Weave * thread;
    normal += 0.10 * Weave * thread * float3(0.5, 0.5, 0.5);
}
float smudge = sin(dot(P, float3(0.091, 0.113, 0.077))) * sin(dot(P, float3(-0.067, 0.083, 0.121)));
Rough = clamp(Roughness + 0.05 * smudge - 0.6 * grain + 0.035 * stroke, 0.08, 0.97);
WorldNormal = normalize(normal);
return Glow > 0.0 ? color : min(color, BRIGHTEST);
"""


def asset(name, folder, cls, factory):
    path = f"{folder}/{name}"
    found = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(name, folder, cls, factory)
    if not found:
        raise RuntimeError(f"Could not create {path}")
    return found


def save(thing):
    if not ASSETS.save_loaded_asset(thing, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {thing.get_path_name()}")
    return thing


def finished(material, usages=("INSTANCED_STATIC_MESHES", "STATIC_LIGHTING", "NANITE")):
    """A packaged game cannot add these flags: it would draw the grey default material instead."""
    for usage in usages:
        EDIT.set_base_material_usage(material, getattr(ue.MaterialUsage, f"MATUSAGE_{usage}"), True)
    EDIT.recompile_material(material)
    return save(material)


def power_switch():
    """Three numbers for the whole house: "Power" is 1 until the lights go out, "RoomsOff" has a bit for every room whose lights are
    switched off, and "Night" is 1 when the game is played in the middle of it. UHouseChaosEventComponent turns them all."""
    switch = asset("MPC_House", MATERIAL_FOLDER, ue.MaterialParameterCollection, ue.MaterialParameterCollectionFactoryNew())
    # Materials know a number by an id of its own, so the ones already there stay as they are.
    numbers = list(switch.get_editor_property("scalar_parameters"))
    for name, value in (("Power", 1.0), ("RoomsOff", 0.0), ("Night", 0.0)):
        if not any(str(number.get_editor_property("parameter_name")) == name for number in numbers):
            number = ue.CollectionScalarParameter()
            number.set_editor_property("parameter_name", name)
            number.set_editor_property("default_value", value)
            numbers.append(number)
    switch.set_editor_property("scalar_parameters", numbers)
    return save(switch)


def snippet(material, place, code, outputs=(), **inputs):
    """A Custom node that returns a colour, called "return" when there are more outputs: single numbers, or colours if their name
    ends in "Color". An input is an expression, or an expression and the name of its output."""
    node = EDIT.create_material_expression(material, ue.MaterialExpressionCustom, *place)
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    extra = []
    for name in outputs:
        item = ue.CustomOutput()
        item.set_editor_property("output_name", name)
        item.set_editor_property("output_type", getattr(ue.CustomMaterialOutputType, "CMOT_FLOAT3" if name.endswith("Color") else "CMOT_FLOAT1"))
        extra.append(item)
    for key, value in (("inputs", pins), ("additional_outputs", extra), ("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3), ("code", code.strip())):
        node.set_editor_property(key, value)
    for name, source in inputs.items():
        expression, output = source if isinstance(source, tuple) else (source, "")
        if not EDIT.connect_material_expressions(expression, output, node, name):
            raise RuntimeError(f"Could not wire {name} in {material.get_path_name()}")
    return node


def power(material, place, name="Power"):
    """The house's electricity as a number in this material."""
    node = EDIT.create_material_expression(material, ue.MaterialExpressionCollectionParameter, *place)
    node.set_editor_property("collection", power_switch())
    node.set_editor_property("parameter_name", name)
    return node


# With Mains at 1 it hangs on the house's electricity. Lumen records the house once and keeps it, so such a light has to stay out of
# that recording: it would shine on all through a power cut. With Switched at 1 the wall switch of the room it is in turns it off too;
# one ceiling can span several rooms, so every pixel looks up its own.
GLOW_CODE = """
#if LUMEN_CARD_CAPTURE
return Color * Glow * (1.0 - Mains);
#else
float lit = lerp(1.0, Power, Mains);
BRANCH
if (Mains * Switched * RoomsOff > 0.0)
{
    static const float3 low[] = { ROOMS_LOW };
    static const float3 high[] = { ROOMS_HIGH };
    uint off = (uint)(RoomsOff + 0.5);
    for (uint room = 0; room < ROOMS; ++room)
    {
        if (all(P > low[room]) && all(P < high[room]))
        {
            lit *= ((off >> room) & 1u) ? 0.0 : 1.0;
            break;
        }
    }
}
return Color * Glow * lit;
#endif
"""


def glow_code():
    """GLOW_CODE with the rooms of HouseRooms::GetSpaces written into it."""
    spaces = ue.HouseEditorTools.get_room_spaces()
    corners = [", ".join("float3({0:.1f}, {1:.1f}, {2:.1f})".format(*getattr(space, side).to_tuple()) for space in spaces) for side in ("min", "max")]
    return GLOW_CODE.replace("ROOMS_LOW", corners[0]).replace("ROOMS_HIGH", corners[1]).replace("ROOMS", str(len(spaces)))


def build(material, code, vectors, scalars, textures, *, uses_uv):
    """One Custom node fed by the parameters, giving colour, roughness and a world-space normal."""
    ue.HouseEditorTools.release_material_nodes(material)
    EDIT.delete_all_material_expressions(material)
    material.set_editor_property("tangent_space_normal", False)
    pins, y = {}, -700

    def node(cls, name=None, **values):
        nonlocal y
        expression = EDIT.create_material_expression(material, cls, -700, y)
        y += 110
        for key, value in values.items():
            expression.set_editor_property(key, value)
        if name:
            pins[name] = expression
        return expression

    world = node(ue.MaterialExpressionWorldPosition, "P")
    node(ue.MaterialExpressionVertexNormalWS, "N")
    node(ue.MaterialExpressionCameraVectorWS, "V")
    # The box a pixel belongs to: instance space, so that instanced trim gets the right edges too.
    source, vector, target = ue.MaterialPositionTransformSource, ue.MaterialVectorCoordTransformSource, ue.MaterialVectorCoordTransform
    local = node(ue.MaterialExpressionTransformPosition, "Local", transform_source_type=source.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=source.TRANSFORMPOSSOURCE_INSTANCE)
    links = [(world, local)]
    for name, axis in (("AxisX", (1, 0, 0)), ("AxisY", (0, 1, 0)), ("AxisZ", (0, 0, 1))):
        unit = node(ue.MaterialExpressionConstant3Vector, constant=ue.LinearColor(*axis, 1))
        links.append((unit, node(ue.MaterialExpressionTransform, name, transform_source_type=vector.TRANSFORMSOURCE_INSTANCE,
                                 transform_type=target.TRANSFORM_WORLD)))
    if uses_uv:
        node(ue.MaterialExpressionTextureCoordinate, "UV")
    for name, value in vectors.items():
        node(ue.MaterialExpressionVectorParameter, name, parameter_name=name, default_value=ue.LinearColor(*value, 1))
    for name, value in scalars.items():
        node(ue.MaterialExpressionScalarParameter, name, parameter_name=name, default_value=value)
    for name, (parameter, path, sampler) in textures.items():
        if not ASSETS.does_asset_exist(path):
            raise RuntimeError(f"Missing texture {path}")
        node(ue.MaterialExpressionTextureObjectParameter, name, parameter_name=parameter, texture=ue.load_asset(path), sampler_type=sampler)

    custom = EDIT.create_material_expression(material, ue.MaterialExpressionCustom, -200, 0)
    inputs = []
    for name in pins:
        item = ue.CustomInput()
        item.set_editor_property("input_name", name)
        inputs.append(item)
    extra = []
    for name, kind in (("Rough", ue.CustomMaterialOutputType.CMOT_FLOAT1), ("WorldNormal", ue.CustomMaterialOutputType.CMOT_FLOAT3)):
        item = ue.CustomOutput()
        item.set_editor_property("output_name", name)
        item.set_editor_property("output_type", kind)
        extra.append(item)
    for key, value in (("inputs", inputs), ("additional_outputs", extra), ("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3),
                       ("code", (BOX_EDGES + code).replace("BRIGHTEST", str(BRIGHTEST)).strip())):
        custom.set_editor_property(key, value)
    joined = all(EDIT.connect_material_expressions(a, "", b, "") for a, b in links)
    joined &= all(EDIT.connect_material_expressions(pin, "", custom, name) for name, pin in pins.items())
    # With extra outputs the first one is called "return".
    joined &= EDIT.connect_material_property(custom, "return", ue.MaterialProperty.MP_BASE_COLOR)
    joined &= EDIT.connect_material_property(custom, "Rough", ue.MaterialProperty.MP_ROUGHNESS)
    joined &= EDIT.connect_material_property(custom, "WorldNormal", ue.MaterialProperty.MP_NORMAL)
    if "Metallic" in scalars:
        metal = pins["Metallic"]
        joined &= EDIT.connect_material_property(metal, "", ue.MaterialProperty.MP_METALLIC)
    if "Glow" in scalars:
        glow = snippet(material, (460, 500), glow_code(), Color=(custom, "return"), Glow=pins["Glow"], Mains=pins["Mains"], P=pins["P"],
                       Switched=pins["Switched"], Power=power(material, (60, 640)), RoomsOff=power(material, (60, 760), "RoomsOff"))
        joined &= EDIT.connect_material_property(glow, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    if not joined:
        raise RuntimeError(f"Could not wire {material.get_path_name()}")
    return finished(material)


def surface_master():
    sampler = ue.MaterialSamplerType
    return build(asset("M_HouseWorldAlignedPBR", SURFACE_FOLDER, ue.Material, ue.MaterialFactoryNew()), SURFACE_CODE,
                 {"Tint": (0.5, 0.5, 0.5), "BorderTint": (0.7, 0.62, 0.48), "GroutTint": (0.5, 0.48, 0.44), "StarTint": (0.7, 0.62, 0.40)},
                 {"TileSize": 220.0, "Contrast": 1.0, "Roughness": 0.6, "RoughRange": 0.08, "NormalStrength": 0.7, "Pattern": 0.0, "Border": 0.0,
                  "Layout": 0.0, "LaidSize": 30.0, "Joint": 0.5, "Pile": 0.0, "Wear": 0.0, "Stars": 0.0, "Glow": 0.0, "Mains": 0.0, "Switched": 1.0},
                 {"ColorTex": ("BaseColorTex", FLAT_COLOR, sampler.SAMPLERTYPE_COLOR),
                  "NormalTex": ("NormalTex", FLAT_NORMAL, sampler.SAMPLERTYPE_NORMAL),
                  "RoughTex": ("RoughTex", "/Game/House/Imported/Textures/oak_wood_planks/T_oak_wood_planks_Rough", sampler.SAMPLERTYPE_LINEAR_GRAYSCALE)},
                 uses_uv=False)


def finish_master():
    return build(asset("M_HouseFinish", FINISH_FOLDER, ue.Material, ue.MaterialFactoryNew()), FINISH_CODE, {"Tint": (0.6, 0.6, 0.6)},
                 {"Roughness": 0.55, "Metallic": 0.0, "Bevel": 0.0, "Grain": 0.0, "Weave": 0.0, "Brush": 0.0, "Glow": 0.0, "Mains": 0.0, "Switched": 1.0},
                 {"ColorTex": ("ColorTex", FLAT_COLOR, ue.MaterialSamplerType.SAMPLERTYPE_COLOR)}, uses_uv=True)


def blank(name, **settings):
    """An empty material with these settings."""
    material = asset(name, MATERIAL_FOLDER, ue.Material, ue.MaterialFactoryNew())
    ue.HouseEditorTools.release_material_nodes(material)
    EDIT.delete_all_material_expressions(material)
    for key, value in settings.items():
        material.set_editor_property(key, value)
    return material


def pins_of(material, vectors=None, scalars=None, **nodes):
    """The inputs of a snippet by name: parameters with their defaults, and plain expressions such as VertexNormalWS."""
    made = {}

    def node(name, cls):
        made[name] = EDIT.create_material_expression(material, cls, -700, -500 + 110 * len(made))
        return made[name]

    for name, cls in nodes.items():
        node(name, getattr(ue, f"MaterialExpression{cls}"))
    for cls, given in ((ue.MaterialExpressionVectorParameter, vectors), (ue.MaterialExpressionScalarParameter, scalars)):
        for name, value in (given or {}).items():
            parameter = node(name, cls)
            parameter.set_editor_property("parameter_name", name)
            parameter.set_editor_property("default_value", ue.LinearColor(*value, 1) if isinstance(value, tuple) else value)
    return made


def connect(material, node, **links):
    """Wires outputs of a node to the material: BASE_COLOR="return"."""
    if not all(EDIT.connect_material_property(node, output, getattr(ue.MaterialProperty, f"MP_{name}")) for name, output in links.items()):
        raise RuntimeError(f"Could not wire {material.get_path_name()}")


GLASS_CODE = """
// Seen head-on a pane mirrors 4 % of the light, at a glancing angle a good third.
float mirror = 0.04 + 0.31 * pow(1.0 - saturate(abs(dot(normalize(N), V))), 4.0);
float2 at = float2(abs(N.x) > abs(N.y) ? P.y : P.x, P.z > 690.0 ? P.z - 700.0 : P.z);
float wipe = sin(dot(at, float2(0.041, 0.023))) * sin(dot(at, float2(-0.019, 0.057)) + 1.7);
float hand = 0.0;
float2 cell = floor(at / 62.0);
float3 dice = frac(sin(dot(cell, float2(12.9898, 78.233)) + floor(P.x / 900.0) * 3.1 + float3(0.0, 1.9, 4.3)) * 43758.5453);
if (cell.y > 0.0 && cell.y < 5.0 && dice.x < 0.42)
{
    // Somebody small had to touch it: a palm, four fingers and a thumb.
    float2 q = at - (cell + 0.3 + 0.4 * dice.yz) * 62.0;
    float turn = (dice.y - 0.5) * 1.1, c = cos(turn), s = sin(turn);
    q = float2(c * q.x - s * q.y, s * q.x + c * q.y);
    if (dice.z > 0.5) { q.x = -q.x; }
    float d = length(q) - 4.6;
    for (int k = 0; k < 5; ++k)
    {
        bool thumb = k == 4;
        float lean = thumb ? -1.15 : (k - 1.4) * 0.27;
        float2 way = float2(sin(lean), cos(lean)), from = way * 4.0;
        float reach = thumb ? 5.0 : 8.2 - 0.9 * abs(k - 1.3);
        d = min(d, length(q - from - way * clamp(dot(q - from, way), 0.0, reach)) - 1.25);
    }
    float footprint = max(length(fwidth(at)), 0.01);
    hand = saturate(0.5 - d / max(1.1, footprint)) * saturate(1.6 - footprint) * (0.65 + 0.35 * sin(dot(q, float2(1.9, 2.7))));
}
Rough = 0.05 + 0.035 * wipe + 0.30 * hand;
Alpha = Clear + mirror * 0.62 + 0.012 * wipe + 0.07 * hand;
return lerp(Tint, 0.75, saturate(hand + mirror));
"""


def window_glass():
    """One pane, one layer. Clear glass that catches the evening at a slant and still shows small handprints."""
    material = blank("M_HouseWindowGlass", blend_mode=ue.BlendMode.BLEND_TRANSLUCENT, shading_model=ue.MaterialShadingModel.MSM_DEFAULT_LIT,
                     translucency_lighting_mode=ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, two_sided=False)
    pins = pins_of(material, {"Tint": (0.34, 0.42, 0.44)}, {"Clear": 0.095}, N="VertexNormalWS", V="CameraVectorWS", P="WorldPosition")
    pane = snippet(material, (-250, 0), GLASS_CODE, ("Rough", "Alpha"), **pins)
    connect(material, pane, BASE_COLOR="return", ROUGHNESS="Rough", OPACITY="Alpha")
    return finished(material, ("STATIC_LIGHTING",))


CURTAIN_CODE = """
// UV.x runs along the cloth in metres. UV.y says what it is: 0.5 cloth, one off that the hem, two off the tie-back.
float part = abs(UV.y - 0.5);
float along = UV.x * 100.0;
float footprint = max(length(fwidth(float2(along, P.z))), 0.001);
float thread = sin(along * 5.2) * sin(P.z * 4.6) * saturate(1.1 / footprint - 0.4);
float slub = sin(along * 0.9 + 1.7 * sin(P.z * 0.021)) * saturate(6.0 / footprint - 0.4);
float3 color = Tint * (1.0 + 0.10 * thread + 0.05 * slub);
color *= part > 1.5 ? 0.62 : part > 0.5 ? 0.84 : 1.0;
// Light that comes through is warmer than the cloth.
float3 through = pow(max(Tint, 0.02), 0.75) * float3(1.0, 0.74, 0.46) * Backlight;
ThroughColor = through * (1.0 + 0.16 * thread + 0.10 * slub) * (part > 0.5 ? 0.5 : 1.0);
return color;
"""


def curtain_fabric():
    material = blank("M_HouseCurtainFabric", blend_mode=ue.BlendMode.BLEND_OPAQUE, shading_model=ue.MaterialShadingModel.MSM_SUBSURFACE, two_sided=True)
    cloth = snippet(material, (-250, 0), CURTAIN_CODE, ("ThroughColor",),
                    **pins_of(material, {"Tint": (0.6, 0.5, 0.4)}, {"Backlight": 1.0}, UV="TextureCoordinate", P="WorldPosition"))
    connect(material, cloth, BASE_COLOR="return", SUBSURFACE_COLOR="ThroughColor")
    for value, name in ((0.9, "ROUGHNESS"), (0.2, "SPECULAR"), (0.42, "OPACITY")):
        number = EDIT.create_material_expression(material, ue.MaterialExpressionConstant, -250, 300)
        number.set_editor_property("r", value)
        connect(material, number, **{name: ""})
    return finished(material)


SKY_CODE = """
float3 d = normalize(-V), s = normalize(Sun);
float up = saturate(d.z), toward = dot(d, s);
float side = 0.5 + 0.5 * dot(normalize(d.xy + 0.0001), normalize(s.xy));
// Gold at the horizon where the sun goes down, rose and lavender on the other side, blue overhead.
float3 low = lerp(float3(0.86, 0.50, 0.46), float3(2.10, 0.98, 0.30), side * side);
float3 middle = lerp(float3(0.48, 0.37, 0.53), float3(1.35, 0.70, 0.38), side * side);
float3 sky = lerp(low, middle, smoothstep(0.0, 0.24, up));
sky = lerp(sky, float3(0.19, 0.25, 0.48), smoothstep(0.10, 0.72, up));
sky += float3(1.0, 0.48, 0.15) * (0.55 * pow(saturate(toward), 10.0) + 1.4 * pow(saturate(toward), 90.0));
float2 uv = float2(frac(atan2(d.y, d.x) / 6.2831853 + 1.0), 1.0 - sqrt(up));
// Without the gradients of the wrapped coordinate, or a seam would show in the east.
float2 cloud = Texture2DSampleLevel(CloudTex, CloudTexSampler, uv, 0.0).rg;
float3 dark = lerp(float3(0.30, 0.27, 0.38), float3(0.74, 0.42, 0.34), side), bright = lerp(float3(1.02, 0.66, 0.56), float3(2.50, 1.25, 0.52), side);
sky = lerp(sky + 5.0 * float3(1.0, 0.80, 0.50) * smoothstep(0.99955, 0.99975, toward), lerp(dark, bright, cloud.r), cloud.g * 0.92);
// With the power out it is as good as night. What is left is moonlight behind the clouds and the last ember of the day.
float3 night = lerp(float3(0.060, 0.050, 0.075), float3(0.014, 0.022, 0.052), smoothstep(0.0, 0.35, up)) + float3(0.020, 0.026, 0.042) * cloud.g * (0.3 + cloud.r);
// The moon stands where the sun was, because that is where the light comes from, and there are stars between the clouds.
float2 cell = float2(atan2(d.y, d.x) * 34.0, d.z * 62.0);
float2 dice = frac(sin(float2(dot(floor(cell), float2(127.1, 311.7)), dot(floor(cell), float2(269.5, 183.3)))) * 43758.5);
float star = dice.x > 0.86 ? saturate(1.0 - 9.0 * length(frac(cell) - 0.2 - 0.6 * dice)) * dice.y : 0.0;
float clear = 1.0 - 0.85 * cloud.g;
float3 heaven = night + clear * (0.55 * star * float3(0.80, 0.88, 1.0) * smoothstep(0.02, 0.2, up)
    + float3(0.92, 0.95, 1.0) * (1.6 * smoothstep(0.99905, 0.99930, toward) + 0.10 * pow(saturate(toward), 220.0)) + float3(0.05, 0.07, 0.12) * pow(saturate(toward), 12.0));
return lerp(lerp(night, sky * Brightness, Power), heaven, Night);
"""


def dusk_sky():
    """The whole sky for the price of one texture. create_sky_texture.py paints its clouds."""
    material = blank("M_HouseDuskSky", blend_mode=ue.BlendMode.BLEND_OPAQUE, shading_model=ue.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
    pins = pins_of(material, {"Sun": (-0.48, -0.83, 0.28)}, {"Brightness": 1.0}, V="CameraVectorWS")
    clouds = EDIT.create_material_expression(material, ue.MaterialExpressionTextureObjectParameter, -700, 300)
    for key, value in (("parameter_name", "Clouds"), ("texture", ASSETS.load_asset(f"{MATERIAL_FOLDER}/T_DuskClouds")), ("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_MASKS)):
        clouds.set_editor_property(key, value)
    sky = snippet(material, (-250, 0), SKY_CODE, CloudTex=clouds, Power=power(material, (-700, 420)), Night=power(material, (-700, 540), "Night"), **pins)
    connect(material, sky, EMISSIVE_COLOR="")
    return finished(material, ("STATIC_LIGHTING",))


# What the neighbourhood is painted with, by the names in create_yard_meshes.SUBURB. The sidings vary from house to house.
SUBURB_COLORS = {
    "siding": (0.52, 0.45, 0.35), "trim": (0.66, 0.62, 0.55), "shingle": (0.115, 0.082, 0.075), "brick": (0.30, 0.125, 0.085),
    "glow": (1.0, 0.44, 0.10), "door": (0.30, 0.070, 0.055), "glass": (0.030, 0.038, 0.055), "bark": (0.115, 0.080, 0.058),
    "leaf": (0.115, 0.160, 0.040), "hedge": (0.060, 0.115, 0.032), "fence": (0.29, 0.175, 0.095), "lamp": (1.0, 0.62, 0.28),
    "hill": (0.095, 0.120, 0.075), "garage": (0.56, 0.52, 0.46), "iron": (0.030, 0.032, 0.036),
}
SUBURB_CODE = """
int part = (int)floor(UV.x);
float tone = frac(UV.y + 8.0);
float3 color = Colors[part];
float footprint = max(length(fwidth(P)), 0.001);
float shade = 1.0;
if (part == PART_SIDING)
{
    const float3 paints[6] = { float3(1.0, 1.0, 1.0), float3(0.62, 0.80, 0.98), float3(1.12, 0.78, 0.58), float3(0.74, 0.92, 0.66), float3(1.18, 1.10, 1.00), float3(0.96, 0.66, 0.60) };
    color *= paints[(int)(frac(Dice * 5.77) * 5.999)];
    shade = 1.0 - 0.16 * smoothstep(0.80, 1.0, frac(P.z / 21.0)) * saturate(9.0 / footprint - 0.5);
}
else if (part == PART_SHINGLE)
{
    color *= lerp(float3(0.85, 0.95, 1.10), float3(1.35, 0.95, 0.80), frac(Dice * 3.31));
    shade = 1.0 - 0.22 * smoothstep(0.75, 1.0, frac(P.z / 17.0)) * saturate(8.0 / footprint - 0.5);
}
else if (part == PART_LEAF || part == PART_HEDGE || part == PART_HILL)
{
    float size = part == PART_HILL ? 0.0021 : 0.021;
    float clump = sin(P.x * size + 2.0 * sin(P.z * size * 0.7)) * sin(P.y * size * 1.13 + 2.0 * sin(P.x * size * 0.6)) + 0.6 * sin(P.z * size * 2.3 + P.x * size * 1.9) * sin(P.y * size * 2.9);
    color *= lerp(float3(0.85, 1.05, 0.90), float3(1.45, 1.02, 0.55), frac(Dice * 7.13));
    shade = 1.0 + 0.26 * clump;
}
else if (part == PART_FENCE)
{
    float board = (abs(N.x) > abs(N.y) ? P.y : P.x) / 31.0;
    shade = (0.86 + 0.28 * frac(sin(floor(board) * 12.9) * 437.6)) * (1.0 - 0.6 * smoothstep(0.90, 0.97, frac(board)) * saturate(5.0 / footprint - 0.5));
}
// Three windows in four are lit, and nobody else's fuse blows with ours.
bool home = frac(tone + Dice * 7.77) < 0.74;
float Glow = 0.0;
#if !LUMEN_CARD_CAPTURE
Glow = part == PART_GLOW && home ? 1.9 * (0.7 + 0.5 * frac(tone * 13.7)) : part == PART_LAMP ? 2.6 : 0.0;
#endif
if (part == PART_GLOW && !home) { color = Colors[PART_GLASS]; }
Rough = part == PART_GLOW || part == PART_GLASS ? 0.25 : 0.92;
LightColor = color * Glow;
return Glow > 0.0 ? 0.02 : color * shade;
"""


def suburb():
    """Everything across the street in a single material, so that a whole row of houses is one draw."""
    names = [f"#define PART_{name.upper()} {index}" for index, name in enumerate(SUBURB)]
    table = ", ".join("float3({}, {}, {})".format(*SUBURB_COLORS[name]) for name in SUBURB)
    material = blank("M_HouseSuburb", blend_mode=ue.BlendMode.BLEND_OPAQUE, shading_model=ue.MaterialShadingModel.MSM_DEFAULT_LIT, two_sided=False)
    pins = pins_of(material, UV="TextureCoordinate", P="WorldPosition", N="VertexNormalWS", Dice="PerInstanceRandom")
    code = "\n".join((*names, f"const float3 Colors[{len(SUBURB)}] = {{ {table} }};", SUBURB_CODE))
    paint = snippet(material, (-250, 0), code, ("Rough", "LightColor"), **pins)
    connect(material, paint, BASE_COLOR="return", ROUGHNESS="Rough", EMISSIVE_COLOR="LightColor")
    return finished(material)


def instance(name, folder, parent, *, vectors=None, scalars=None, textures=None, physical=None):
    made = asset(name, folder, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    EDIT.set_material_instance_parent(made, parent)
    EDIT.clear_all_material_instance_parameters(made)
    for key, value in (vectors or {}).items():
        EDIT.set_material_instance_vector_parameter_value(made, key, ue.LinearColor(*value, 1))
    for key, value in (scalars or {}).items():
        EDIT.set_material_instance_scalar_parameter_value(made, key, value)
    for key, value in (textures or {}).items():
        EDIT.set_material_instance_texture_parameter_value(made, key, value)
    if physical:
        made.set_editor_property("phys_material", physical)
    EDIT.update_material_instance(made)
    return save(made)


# ---------------------------------------------------------------------------
# The palette. Colours are linear and are what a surface really shows.
# ---------------------------------------------------------------------------

CREAM, WARM_WHITE, HONEY, WALNUT = (0.60, 0.50, 0.37), (0.70, 0.66, 0.58), (0.36, 0.205, 0.095), (0.17, 0.085, 0.045)
WALL = dict(texture="painted_plaster_wall", step="Concrete", tile=280, rough=0.82, sheen=0.05, relief=0.16, detail=0.16)
CARPET = dict(texture="fabric_pattern_07", step="Carpet", tile=120, rough=0.92, sheen=0.02, relief=0.10, detail=0.0, Pile=1.0)
RUG = dict(texture="fabric_pattern_07", step="Carpet", rough=0.94, sheen=0.02, relief=0.65, detail=0.8)
SLAB = dict(texture="concrete_floor_02", step="Concrete", rough=0.62, sheen=0.10, relief=0.60, detail=0.8)
# Six-sided porcelain on the floor, and glazed bricks on the wall.
HEX = dict(texture="painted_plaster_wall", step="Tile", tile=280, rough=0.24, sheen=0.09, relief=0.03, detail=0.10, Layout=2.0, LaidSize=26.0, Joint=0.45)
SUBWAY = dict(texture="painted_plaster_wall", step="Tile", tile=280, rough=0.16, sheen=0.05, relief=0.02, detail=0.06, Layout=1.0, LaidSize=32.0, Joint=0.4)

# Per surface: texture set, footstep surface, tint, size of a texture tile, roughness and how far it varies, relief, detail. What starts
# with a capital is a parameter of the material.
SURFACES = {
    # Living room, foyer, hallway and stairs.
    "LivingOakWood": dict(texture="laminate_floor_02", step="Wood", tint=HONEY, tile=260, rough=0.40, sheen=0.08, relief=0.55, detail=1.0),
    "KidsOakWood": dict(texture="oak_wood_planks", step="Wood", tint=(0.42, 0.275, 0.15), tile=240, rough=0.44, sheen=0.08, relief=0.55, detail=1.0),
    "MasterWalnutWood": dict(texture="oak_wood_planks", step="Wood", tint=(0.205, 0.105, 0.058), tile=240, rough=0.38, sheen=0.08, relief=0.60, detail=1.0),
    "StairWoodPlanks": dict(texture="brown_planks_03", step="Stairs", tint=(0.30, 0.18, 0.095), tile=220, rough=0.62, sheen=0.10, relief=0.65, detail=1.0),
    "WarmPlasterWall": dict(WALL, tint=CREAM),
    "PlainPlasterWall": dict(WALL, tint=CREAM),
    "EggshellSageWall": dict(WALL, tint=(0.50, 0.475, 0.325), Pattern=0.22),
    "HoneyStripeWall": dict(WALL, tint=(0.60, 0.44, 0.235), Pattern=0.8),
    "SageHallWall": dict(WALL, tint=(0.33, 0.40, 0.27), Pattern=1.0),
    # The glow stands in for the light that lamps throw at a ceiling, without a white spot over each of them.
    "CeilingPlaster": dict(WALL, tint=(0.77, 0.755, 0.71), rough=0.90, tile=150, relief=0.34, detail=0.10, Glow=0.45, Mains=1.0),
    # Kitchen.
    "KitchenCeramicTile": dict(texture="floor_tiles_06", step="Tile", tint=(0.50, 0.46, 0.38), tile=200, rough=0.27, sheen=0.09, relief=0.60, detail=0.66),
    "SubwayTile": dict(SUBWAY, tint=(0.72, 0.725, 0.69), GroutTint=(0.42, 0.40, 0.36)),
    "KitchenWovenMat": dict(RUG, tint=(0.085, 0.25, 0.235), tile=100, Border=24.0),
    # Bathrooms and laundry.
    "BathCeramicTile": dict(HEX, tint=(0.60, 0.665, 0.655), GroutTint=(0.27, 0.32, 0.33)),
    "AquaSubwayTile": dict(SUBWAY, tint=(0.24, 0.47, 0.47), GroutTint=(0.62, 0.64, 0.60)),
    "PorcelainSubwayTile": dict(SUBWAY, tint=(0.68, 0.71, 0.70), GroutTint=(0.32, 0.37, 0.38)),
    "MistBathWall": dict(WALL, tint=(0.52, 0.61, 0.58), rough=0.62),
    "BlushBathWall": dict(WALL, tint=(0.66, 0.475, 0.43), rough=0.62),
    # Bedrooms and the upstairs hall.
    "BlueKidsWall": dict(WALL, tint=(0.38, 0.53, 0.62), Pattern=0.5),
    "StarryKidsWall": dict(WALL, tint=(0.115, 0.215, 0.37), Stars=92.0, StarTint=(0.74, 0.60, 0.26)),
    "ButterPlayWall": dict(WALL, tint=(0.67, 0.555, 0.32), Pattern=0.4),
    "MintStarWall": dict(WALL, tint=(0.33, 0.56, 0.47), Stars=78.0, StarTint=(0.74, 0.70, 0.56)),
    "RoseMasterWall": dict(WALL, tint=(0.57, 0.43, 0.36), Pattern=0.6),
    "TerracottaWall": dict(WALL, tint=(0.40, 0.155, 0.085), Pattern=1.3),
    "LinenSuiteWall": dict(WALL, tint=(0.60, 0.525, 0.43), Pattern=0.5),
    "NavySuiteWall": dict(WALL, tint=(0.060, 0.098, 0.185), Pattern=2.2),
    "OatmealCarpet": dict(CARPET, tint=(0.43, 0.355, 0.255)),
    "HallCarpet": dict(CARPET, tint=(0.185, 0.082, 0.085)),
    "SkyCarpet": dict(CARPET, tint=(0.235, 0.345, 0.43)),
    "CocoaCarpet": dict(CARPET, tint=(0.315, 0.235, 0.185)),
    "DoveCarpet": dict(CARPET, tint=(0.385, 0.35, 0.33)),
    # Rugs.
    "LivingWovenRug": dict(RUG, tint=(0.36, 0.085, 0.095), tile=120, Border=26.0),
    "HallRunner": dict(RUG, tint=(0.30, 0.095, 0.085), tile=110, Border=22.0),
    "PlayroomRug": dict(RUG, tint=(0.115, 0.235, 0.40), tile=115, Border=30.0, BorderTint=(0.72, 0.40, 0.10)),
    "KidsPlayRug": dict(RUG, tint=(0.13, 0.36, 0.31), tile=115, detail=0.5, Border=34.0, BorderTint=(0.74, 0.46, 0.13), Stars=148.0, StarTint=(0.76, 0.52, 0.14)),
    "MasterRug": dict(RUG, tint=(0.46, 0.21, 0.20), tile=130, Border=36.0),
    "SofaUpholstery": dict(RUG, texture="denim_fabric_04", tint=(0.17, 0.25, 0.42), tile=95, relief=0.55, detail=0.7),
    # Garage, basement and outdoors.
    "GarageConcrete": dict(SLAB, tint=(0.33, 0.32, 0.30), tile=420, rough=0.42, sheen=0.12, detail=0.45, Wear=0.45),
    "CellarConcrete": dict(SLAB, tint=(0.25, 0.215, 0.18), tile=380, rough=0.70, detail=0.55, Wear=0.6),
    "GaragePlaster": dict(WALL, tint=(0.50, 0.475, 0.42), relief=0.30, detail=0.30, Wear=0.35),
    "PatioConcrete": dict(SLAB, tint=(0.42, 0.385, 0.33), tile=240, rough=0.80, Wear=0.4),
    "CedarDeck": dict(texture="brown_planks_03", step="Wood", tint=(0.35, 0.205, 0.12), tile=200, rough=0.74, sheen=0.10, relief=0.80, detail=1.0, Wear=0.6),
    "BrickSkirt": dict(texture="concrete_floor_02", step="Concrete", tint=(0.36, 0.135, 0.085), tile=130, rough=0.88, sheen=0.05, relief=0.9, detail=0.7,
                       Layout=1.0, LaidSize=30.0, Joint=0.75, GroutTint=(0.44, 0.40, 0.34)),
    "FenceWood": dict(texture="brown_planks_03", step="Wood", tint=(0.36, 0.215, 0.11), tile=200, rough=0.72, sheen=0.10, relief=0.70, detail=0.9),
    "BackyardGrass": dict(texture="leafy_grass", step="Grass", tint=(0.125, 0.205, 0.042), tile=260, rough=0.90, sheen=0.06, relief=0.80, detail=0.85),
    "Asphalt": dict(SLAB, tint=(0.062, 0.058, 0.062), tile=430, rough=0.86, relief=0.5, detail=0.9),
    "Sidewalk": dict(SLAB, tint=(0.36, 0.325, 0.285), tile=380, rough=0.84, relief=0.5),
}

# Curtain cloths: what they look like, and how much of the evening they let through.
CURTAINS = {
    "CurtainCream": ((0.66, 0.56, 0.42), 1.0), "CurtainRose": ((0.52, 0.235, 0.235), 1.0), "CurtainSage": ((0.175, 0.26, 0.135), 0.8),
    "CurtainNavy": ((0.075, 0.125, 0.27), 0.8),
}

# Furniture finishes: Kenney's colour slots and our own models' slots.
FINISHES = {
    "Trim": dict(tint=WARM_WHITE, rough=0.28, bevel=1.6, brush=0.7),
    # The same enamel for models: baseboards, mouldings and panels.
    "TrimPaint": dict(tint=WARM_WHITE, rough=0.28, brush=1.0),
    "TurnedWood": dict(tint=(0.27, 0.145, 0.066), rough=0.48, bevel=1.4, grain=1.0),
    "Felt": dict(tint=(0.37, 0.085, 0.10), rough=0.9, weave=1.0),
    "MintWood": dict(tint=(0.19, 0.44, 0.38), rough=0.5, bevel=1.4),
    "Mustard": dict(tint=(0.72, 0.39, 0.075), rough=0.5),
    "Slate": dict(tint=(0.045, 0.052, 0.085), rough=0.38, bevel=1.2),
    "ButcherBlock": dict(tint=(0.40, 0.215, 0.095), rough=0.36, grain=1.2),
    "Quartz": dict(tint=(0.50, 0.485, 0.45), rough=0.20, bevel=1.4),
    "WhiteTile": dict(tint=(0.58, 0.60, 0.58), rough=0.3, bevel=1.6),
    "Oak": dict(tint=(0.50, 0.29, 0.135), rough=0.5, grain=1.0),
    "Walnut": dict(tint=WALNUT, rough=0.42, grain=1.0),
    "WhitePaint": dict(tint=WARM_WHITE, rough=0.42),
    "MintPaint": dict(tint=(0.19, 0.44, 0.38), rough=0.32, brush=0.6),
    "BluePaint": dict(tint=(0.09, 0.23, 0.42), rough=0.34, brush=0.6),
    "MintCloth": dict(tint=(0.22, 0.46, 0.40), rough=0.88, weave=1.0),
    "BlanketKnit": dict(tint=(0.62, 0.40, 0.115), rough=0.94, weave=2.2),
    "Terry": dict(tint=(0.30, 0.52, 0.55), rough=0.95, weave=1.8),
    "LeafGreen": dict(tint=(0.075, 0.185, 0.045), rough=0.42),
    # A games console and the night lights in the sockets do not care about the wall switch.
    "LedBlue": dict(tint=(0.12, 0.45, 1.0), rough=0.4, glow=3.0, mains=1.0, switched=0.0),
    "NightGlow": dict(tint=(1.0, 0.74, 0.34), rough=0.5, glow=2.6, mains=1.0, switched=0.0),
    "MustardCloth": dict(tint=(0.62, 0.33, 0.075), rough=0.88, weave=1.0),
    "RoseCloth": dict(tint=(0.42, 0.10, 0.115), rough=0.88, weave=1.0),
    "BlueCloth": dict(tint=(0.13, 0.25, 0.44), rough=0.88, weave=1.0),
    "CreamCloth": dict(tint=(0.68, 0.60, 0.46), rough=0.88, weave=1.0),
    "BlushCloth": dict(tint=(0.66, 0.33, 0.29), rough=0.88, weave=1.0),
    "Brass": dict(tint=(0.72, 0.45, 0.17), rough=0.3, metal=1.0),
    "Steel": dict(tint=(0.56, 0.57, 0.58), rough=0.32, metal=1.0),
    "DarkSteel": dict(tint=(0.25, 0.27, 0.29), rough=0.42, metal=0.5),
    "Enamel": dict(tint=(0.72, 0.73, 0.70), rough=0.24),
    "Ink": dict(tint=(0.03, 0.034, 0.05), rough=0.28),
    "ToyRed": dict(tint=(0.55, 0.05, 0.04), rough=0.35),
    "ToyYellow": dict(tint=(0.80, 0.47, 0.05), rough=0.35),
    "ToyBlue": dict(tint=(0.05, 0.21, 0.52), rough=0.35),
    "ToyGreen": dict(tint=(0.09, 0.34, 0.10), rough=0.35),
    "Carton": dict(tint=(0.62, 0.20, 0.06), rough=0.7),
    "LampShade": dict(tint=(0.80, 0.60, 0.36), rough=0.9, weave=0.6, glow=0.9, mains=1.0),
    "Bulb": dict(tint=(1.0, 0.72, 0.40), rough=0.4, glow=5.0, mains=1.0),
    "OpalGlass": dict(tint=(1.0, 0.86, 0.66), rough=0.35, glow=2.4, mains=1.0),
    "GrassBlade": dict(tint=(0.20, 0.33, 0.07), rough=0.85),
}

PLAIN = {
    "M_Trim": "Trim", "M_Wood": "TurnedWood", "M_Rug": "Felt", "M_Mint": "MintWood", "M_Yellow": "Mustard", "M_Ink": "Slate", "M_Tile": "WhiteTile",
    "MI_HoneyOak": "LivingOakWood", "MI_HallRunner": "HallRunner",
}

KENNEY_SLOTS = {
    "wood": "Oak", "woodDark": "Walnut", "metal": "Steel", "metalLight": "Enamel", "metalMedium": "Steel", "metalDark": "DarkSteel",
    "carpet": "BlushCloth", "carpetDarker": "RoseCloth", "carpetWhite": "CreamCloth", "_defaultMat": "Enamel",
}


def mains_light(name, folder, tint, glow):
    """A bulb of any colour that goes out with the house's electricity."""
    path = f"{FINISH_FOLDER}/M_HouseFinish"
    parent = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else finish_master()
    return instance(name, folder, parent, vectors={"Tint": tint}, scalars={"Roughness": 0.4, "Glow": glow, "Mains": 1.0})


def physical_materials():
    """One per footstep surface. FindStepSurface reads the name when a floor has no StepSurface tag."""
    made = {}
    for name, friction, bounce in (("Wood", 0.72, 0.08), ("Carpet", 0.90, 0.04), ("Tile", 0.58, 0.12), ("Stairs", 0.76, 0.06),
                                   ("Grass", 0.88, 0.04), ("Water", 0.20, 0.02), ("Concrete", 0.82, 0.08)):
        thing = asset(f"PM_{name}", SURFACE_FOLDER, ue.PhysicalMaterial, ue.PhysicalMaterialFactoryNew())
        thing.set_editor_property("friction", friction)
        thing.set_editor_property("restitution", bounce)
        made[name] = save(thing)
    return made


def build_all():
    """Rebuilds every shared material and returns them by name."""
    surface = surface_master()
    physical = physical_materials()
    made = {}
    for name, look in SURFACES.items():
        texture = look["texture"]
        maps = {key: ASSETS.load_asset(f"{IMPORTED}/Textures/{texture}/T_{texture}_{suffix}")
                for key, suffix in (("BaseColorTex", "Color"), ("NormalTex", "Normal"), ("RoughTex", "Rough"))}
        if not all(maps.values()):
            raise RuntimeError(f"Texture set {texture} is missing: run import_and_standardize_assets.py")
        extra = {key: value for key, value in look.items() if key[0].isupper()}
        vectors = {"Tint": look["tint"], **{k: v for k, v in extra.items() if isinstance(v, tuple)}}
        scalars = {"TileSize": look["tile"], "Roughness": look["rough"], "RoughRange": look["sheen"], "NormalStrength": look["relief"], "Contrast": look["detail"],
                   **{k: v for k, v in extra.items() if not isinstance(v, tuple)}}
        made[name] = instance(f"MI_PBR_{name}", SURFACE_FOLDER, surface, vectors=vectors, scalars=scalars, textures=maps, physical=physical[look["step"]])

    finish = finish_master()
    names = dict(rough="Roughness", metal="Metallic", bevel="Bevel", grain="Grain", weave="Weave", brush="Brush", glow="Glow", mains="Mains", switched="Switched")
    for name, look in FINISHES.items():
        made[name] = instance(f"MI_{name}", FINISH_FOLDER, finish, vectors={"Tint": look["tint"]},
                              scalars={names[k]: v for k, v in look.items() if k != "tint"})
    atlas = {"ColorTex": ue.load_asset("/Game/Cute_Furniture_Free/Textures/T_Textures_4")}
    made["Cute"] = instance("MI_CuteFurniture", FINISH_FOLDER, finish, vectors={"Tint": (0.80, 0.775, 0.73)}, scalars={"Roughness": 0.5}, textures=atlas)
    made["CuteCloth"] = instance("MI_CuteUpholstery", FINISH_FOLDER, finish, vectors={"Tint": (0.80, 0.775, 0.73)},
                                 scalars={"Roughness": 0.88, "Weave": 1.0}, textures=atlas)
    made["WindowGlass"], made["DuskSky"], made["Suburb"] = window_glass(), dusk_sky(), suburb()
    fabric = curtain_fabric()
    for name, (tint, backlight) in CURTAINS.items():
        made[name] = instance(f"MI_{name}", FINISH_FOLDER, fabric, vectors={"Tint": tint}, scalars={"Backlight": backlight})
    made["Curtain"] = made["CurtainCream"]
    ue.log(f"House materials: built {len(made)}")
    return made
