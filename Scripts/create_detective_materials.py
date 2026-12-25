"""Create the materials of Mom's detective kit in /Game/House/Materials.

M_CamGlint          the faint dusty cone in front of a nanny cam (AHouseNannyCam)
M_NannyNightVision  how a nanny cam sees: a picture made of shape and distance, without any of the house's light
M_NannyMonitor      the screen in Mom's hand, with the dino sticker, the stink and no signal (UHouseNannyMonitor)
M_Footprint         a small bare foot on the floor (UHouseFootprints)
M_Spill             something spilled on the floor, and an instance for each kind of it (AHouseSpill)
"""

from pathlib import Path
import sys

import unreal as ue

if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
import house_materials as kit

EDIT, PROPERTY = kit.EDIT, ue.MaterialProperty

NOISE = """
struct Speckle
{
    float dice(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
    float soft(float2 p)
    {
        float2 i = floor(p), f = p - i;
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(dice(i), dice(i + float2(1, 0)), f.x), lerp(dice(i + float2(0, 1)), dice(i + 1.0), f.x), f.y);
    }
};
Speckle noise;
"""

GLINT = NOISE + """
// The tip of the cone is at the lens.
float away = saturate((50.0 - Local.z) / 100.0);
float body = pow(saturate(abs(dot(normalize(N), V))), 1.6) * pow(1.0 - away, 1.7) * saturate(14.0 * away);
float3 q = P * 0.21 + float3(0.0, 0.0, 0.35 * Time);
float dust = pow(noise.soft(q.xy + q.z), 5.0) + pow(noise.soft(2.3 * q.yz - 3.0), 6.0);
return float3(1.0, 0.24, 0.16) * body * (0.085 + 0.42 * dust);
"""

NIGHT_VISION = """
float seen = dot(Base.rgb, float3(0.3, 0.55, 0.15));
float3 way = Normal.rgb / max(length(Normal.rgb), 0.001);
// The cam lights the room itself, so what faces it is bright and what is far away is dark.
float facing = saturate(dot(way, V));
float bright = (0.07 + 0.93 * sqrt(max(seen, 0.0))) * (0.20 + 0.80 * facing);
bright *= 1.0 / (1.0 + pow(Depth.r / 1150.0, 2.0)) + 0.10;
return saturate(bright).xxx;
"""

MONITOR = NOISE + """
struct Shape
{
    float disc(float2 p, float2 at, float2 size, float turn)
    {
        float c = cos(turn), s = sin(turn);
        p -= at;
        p = float2(c * p.x + s * p.y, c * p.y - s * p.x) / size;
        return 1.0 - smoothstep(0.94, 1.06, length(p));
    }
};
Shape shape;
float2 px = floor(UV * float2(512.0, 384.0));
float tick = floor(Time * 20.0);
float snow = noise.dice(px + float2(tick * 17.0, tick * 5.0));
// Bent a little by a small cheap screen.
float2 c = UV - 0.5;
float2 at = saturate(0.5 + c * (1.0 + 0.09 * dot(c, c)));
float2 step_ = float2(1.0 / 512.0, 1.0 / 384.0);
float light = Texture2DSampleLevel(Feed, FeedSampler, at, 0).r;
light = lerp(light, 0.5 * (Texture2DSampleLevel(Feed, FeedSampler, at + step_, 0).r + Texture2DSampleLevel(Feed, FeedSampler, at - step_, 0).r), 0.4);
light = pow(light, 1.7) * 1.15 + 0.035 * (snow - 0.35);
float3 color = lerp(float3(0.004, 0.035, 0.014), float3(0.50, 1.0, 0.56), saturate(light));

// A crayon dino on paper, seen from the wrong side with the light behind it.
float2 d = float2(-c.x * 1.333, -c.y);
float wobble = 0.006 * sin(41.0 * d.y + 3.0) + 0.006 * sin(37.0 * d.x);
d += wobble;
float paper = 0.13 + 0.05 * noise.soft(UV * float2(90.0, 70.0)) + 0.03 * noise.soft(UV * float2(400.0, 60.0));
float dino = max(shape.disc(d, float2(0.03, -0.05), float2(0.20, 0.13), 0.0), shape.disc(d, float2(-0.13, 0.10), float2(0.06, 0.16), 0.45));
dino = max(dino, max(shape.disc(d, float2(-0.20, 0.23), float2(0.10, 0.06), 0.1), shape.disc(d, float2(0.25, -0.08), float2(0.13, 0.04), -0.5)));
dino = max(dino, max(shape.disc(d, float2(-0.05, -0.19), float2(0.035, 0.08), 0.0), shape.disc(d, float2(0.11, -0.19), float2(0.035, 0.08), 0.0)));
float spikes = 0.0;
for (int k = 0; k < 5; ++k)
{
    spikes = max(spikes, shape.disc(d, float2(-0.10 + 0.072 * k, 0.125 - 0.018 * (k - 1.0) * (k - 1.0)), float2(0.026, 0.045), 0.0));
}
float eye = shape.disc(d, float2(-0.225, 0.245), float2(0.015, 0.018), 0.0);
float strokes = 0.72 + 0.28 * sin(150.0 * (d.x + 0.6 * d.y) + 5.0 * noise.soft(d * 24.0));
float3 sheet = float3(0.62, 0.50, 0.33) * paper;
sheet = lerp(sheet, float3(0.030, 0.105, 0.028) * strokes, 0.92 * dino);
sheet = lerp(sheet, float3(0.20, 0.060, 0.008) * strokes, 0.92 * spikes * (1.0 - dino));
sheet = lerp(sheet, float3(0.004, 0.004, 0.004), eye);
color = lerp(color, sheet, Sticker);

// Stink: the lens is wet with it.
float2 drift = float2(0.35 * Time, -0.22 * Time);
float cloud = 0.6 * noise.soft(UV * 5.0 + drift) + 0.4 * noise.soft(UV * 13.0 - 1.7 * drift);
float torn = step(0.93, noise.dice(float2(floor(UV.y * 48.0), tick)));
float3 stink = lerp(float3(0.045, 0.12, 0.004), float3(0.26, 0.46, 0.05), saturate(1.5 * cloud - 0.25)) * (0.62 + 0.75 * snow) + torn * float3(0.10, 0.20, 0.02);
color = lerp(color, stink, Stink);

float3 nothing = float3(0.10, 0.17, 0.12) * (0.25 + 0.75 * snow) * (0.8 + 0.2 * sin(UV.y * 9.0 - 3.0 * Time));
color = lerp(nothing, color, Signal);

float line_ = 0.90 + 0.10 * sin(UV.y * 192.0 * 6.2831853);
float roll = 1.0 + 0.10 * smoothstep(0.10, 0.0, abs(frac(UV.y - 0.11 * Time) - 0.5));
float corner = 1.0 - 0.62 * smoothstep(0.34, 0.74, length(c * float2(1.0, 0.92)));
return color * line_ * roll * corner;
"""

FOOTPRINT = NOISE + """
struct Shape
{
    float oval(float2 p, float2 at, float2 size) { return (length((p - at) / size) - 1.0) * min(size.x, size.y); }
};
Shape shape;
// In centimetres, from the middle of the sole: x to the outside of the foot, y to the toes.
float2 p = float2((UV.x - 0.5) * 14.0, (UV.y - 0.5) * 26.0);
p.x *= lerp(-1.0, 1.0, Left);
float d = min(shape.oval(p, float2(0.2, -8.2), float2(2.9, 3.4)), shape.oval(p, float2(-0.1, 2.9), float2(4.4, 4.0)));
d = min(d, shape.oval(p, float2(1.4, -2.8), float2(2.1, 6.0)));
float2 toes[5] = { float2(-3.1, 8.7), float2(-0.75, 9.5), float2(1.2, 8.9), float2(2.8, 7.8), float2(4.1, 6.3) };
float sizes[5] = { 1.55, 1.10, 1.0, 0.92, 0.82 };
for (int k = 0; k < 5; ++k) { d = min(d, shape.oval(p, toes[k], float2(1.0, 1.2) * sizes[k])); }
float blotch = noise.soft(P.xy * 0.9) * 0.6 + noise.soft(P.xy * 2.7) * 0.4;
d += 0.55 * (blotch - 0.5);
float ink = saturate(0.5 - d / max(0.35, 1.5 * length(fwidth(p)))) * lerp(0.72, 1.0, blotch);
float left = saturate(1.0 - (Time - BornAt) / FADE);
Alpha = ink * Strength * lerp(0.92, 0.80, Wet) * smoothstep(0.0, 0.55, left);
Rough = lerp(0.92, 0.12, Wet);
return Tint;
"""

SPILL = NOISE + """
float2 q = (UV - 0.5) * 2.0;
float2 w = P.xy;
float angle = noise.soft(w * 0.021) * 0.5 + noise.soft(w * 0.055) * 0.32 + noise.soft(w * 0.16) * 0.18;
float edge = length(q) - lerp(0.62, 0.96, angle);
float soft = lerp(0.03, 0.20, Powder);
float body = 1.0 - smoothstep(-soft, soft, edge);
// Drops that got away from it.
float2 cell = floor(w / 17.0);
float2 spot = (cell + 0.25 + 0.5 * float2(noise.dice(cell), noise.dice(cell + 5.0))) * 17.0;
float size = 1.2 + 4.0 * pow(noise.dice(cell + 11.0), 3.0);
float drops = (1.0 - smoothstep(size - 0.7, size + 0.5, length(w - spot))) * step(0.45, noise.dice(cell + 3.0)) * step(length(q), 0.93);
float grain = noise.dice(floor(w * 2.2)) * 0.5 + noise.soft(w * 0.45) * 0.5;
body *= lerp(1.0, smoothstep(0.10, 0.62, grain + 0.75 * saturate(-3.0 * edge)), Powder);
float thick = saturate(-3.4 * edge);
Alpha = max(body, drops) * Cover * lerp(1.0, 0.75 + 0.25 * thick, Wet);
Rough = lerp(0.95, lerp(0.16, 0.05, thick), Wet);
// Thick mud and paint have lumps and streaks in them; dirty soles have been through all of it.
float streak = noise.soft(float2(dot(w, float2(0.8, 0.6)) * 0.05, dot(w, float2(-0.6, 0.8)) * 0.35));
return Tint * (0.72 + 0.56 * lerp(grain, streak, Wet)) * lerp(1.08, 0.86, thick * Wet);
"""

SPILLS = {
    "Flour": dict(tint=(0.86, 0.83, 0.76), Powder=1.0, Wet=0.0, Cover=0.93),
    "Water": dict(tint=(0.115, 0.165, 0.185), Powder=0.0, Wet=1.0, Cover=0.52),
    "Mud": dict(tint=(0.085, 0.045, 0.018), Powder=0.25, Wet=0.75, Cover=0.96),
    "Paint": dict(tint=(0.035, 0.26, 0.52), Powder=0.0, Wet=1.0, Cover=0.97),
}


def local_position(material, world):
    """Where a pixel is in the mesh itself."""
    source = ue.MaterialPositionTransformSource
    node = EDIT.create_material_expression(material, ue.MaterialExpressionTransformPosition, -480, 60)
    node.set_editor_property("transform_source_type", source.TRANSFORMPOSSOURCE_WORLD)
    node.set_editor_property("transform_type", source.TRANSFORMPOSSOURCE_LOCAL)
    EDIT.connect_material_expressions(world, "", node, "")
    return node


def glint():
    material = kit.blank("M_CamGlint", material_domain=ue.MaterialDomain.MD_SURFACE, blend_mode=ue.BlendMode.BLEND_ADDITIVE,
                         shading_model=ue.MaterialShadingModel.MSM_UNLIT, two_sided=False)
    pins = kit.pins_of(material, P="WorldPosition", N="VertexNormalWS", V="CameraVectorWS", Time="Time")
    look = kit.snippet(material, (-200, 0), GLINT, Local=local_position(material, pins["P"]), **pins)
    kit.connect(material, look, EMISSIVE_COLOR="")
    return kit.finished(material, ())


def night_vision():
    material = kit.blank("M_NannyNightVision", material_domain=ue.MaterialDomain.MD_POST_PROCESS,
                         blendable_location=ue.BlendableLocation.BL_REPLACING_TONEMAPPER)
    pins = kit.pins_of(material, V="CameraVectorWS", Base="SceneTexture", Normal="SceneTexture", Depth="SceneTexture")
    for name, scene in (("Base", "PPI_BASE_COLOR"), ("Normal", "PPI_WORLD_NORMAL"), ("Depth", "PPI_SCENE_DEPTH")):
        pins[name].set_editor_property("scene_texture_id", getattr(ue.SceneTextureId, scene))
    look = kit.snippet(material, (-200, 0), NIGHT_VISION, **{name: (pin, "" if name == "V" else "Color") for name, pin in pins.items()})
    kit.connect(material, look, EMISSIVE_COLOR="")
    return kit.finished(material, ())


def monitor():
    material = kit.blank("M_NannyMonitor", material_domain=ue.MaterialDomain.MD_UI, blend_mode=ue.BlendMode.BLEND_OPAQUE)
    pins = kit.pins_of(material, None, {"Sticker": 0.0, "Stink": 0.0, "Signal": 1.0}, UV="TextureCoordinate", Time="Time", Feed="TextureObjectParameter")
    pins["Feed"].set_editor_property("parameter_name", "Feed")
    pins["Feed"].set_editor_property("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
    pins["Feed"].set_editor_property("texture", ue.load_asset("/Engine/EngineResources/DefaultTexture"))
    look = kit.snippet(material, (-200, 0), MONITOR, **pins)
    kit.connect(material, look, EMISSIVE_COLOR="")
    return kit.finished(material, ())


def decal(name, code, vectors, scalars):
    material = kit.blank(name, blend_mode=ue.BlendMode.BLEND_TRANSLUCENT, material_domain=ue.MaterialDomain.MD_DEFERRED_DECAL)
    nodes = dict(UV="TextureCoordinate", P="WorldPosition")
    if "Time" in code:
        nodes["Time"] = "Time"
    look = kit.snippet(material, (-200, 0), code, ("Alpha", "Rough"), **kit.pins_of(material, vectors, scalars, **nodes))
    kit.connect(material, look, BASE_COLOR="return", OPACITY="Alpha", ROUGHNESS="Rough")
    return kit.finished(material, ())


def main():
    made = [glint(), night_vision(), monitor()]
    # As long as HouseFootprintTuning::FadeSeconds.
    made.append(decal("M_Footprint", FOOTPRINT.replace("FADE", "6.0"), {"Tint": (0.5, 0.5, 0.5)}, {"BornAt": 0.0, "Strength": 1.0, "Left": 0.0, "Wet": 1.0}))
    spill = decal("M_Spill", SPILL, {"Tint": (0.5, 0.5, 0.5)}, {"Powder": 0.0, "Wet": 1.0, "Cover": 0.9})
    made.append(spill)
    for name, look in SPILLS.items():
        scalars = {key: value for key, value in look.items() if key != "tint"}
        made.append(kit.instance(f"MI_Spill{name}", kit.FINISH_FOLDER, spill, vectors={"Tint": look["tint"]}, scalars=scalars))
    ue.log_warning(f"DETECTIVE MATERIALS built {len(made)}")


if __name__ == "__main__":
    main()
