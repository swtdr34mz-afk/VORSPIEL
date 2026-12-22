#!/usr/bin/env python3
"""VORSPIEL's parts as real objects: modelled here, lit by one studio lamp at the upper left, rendered with Blender's Cycles.
   pip install bpy;  python3 render_parts.py OUTDIR [knob|cutoff|lever|led|key ...]
   Lengths are panel units (the panel is 1960 x 676). The camera looks down on the panel, as in the studio photograph,
   tilted a little (TILT) so that a tall part shows a sliver of its body behind the cap; the picture is stretched by 1/cos so that round stays round."""
import bpy, math, sys, os, random
from mathutils import Vector
OUT = sys.argv[1]; WHAT = sys.argv[2:] or ["knob", "cutoff", "lever", "led", "key"]
TILT = math.radians(-12)
PPU = float(os.environ.get("PPU", "0"))
SAMPLES = int(os.environ.get("SAMPLES", "160"))
os.makedirs(OUT, exist_ok=True)

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = SAMPLES
    s.cycles.use_denoising = True; s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.cycles.max_bounces = 8; s.render.film_transparent = True
    s.view_settings.view_transform = "Standard"
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.9, 0.95, 1.0, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.42
    def area(loc, size, power, col=(1, 1, 1), sy=None):
        l = bpy.data.lights.new("a", "AREA"); l.energy = power; l.size = size; l.color = col
        if sy: l.shape = "RECTANGLE"; l.size_y = sy
        o = bpy.data.objects.new("a", l); s.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler(); return o
    area((-215, 245, 420), 130, 3.0e6, (1.0, 0.985, 0.96))            # the lamp: upper left, a softbox
    area((60, -420, 260), 420, 5.0e5, (0.93, 0.96, 1.0), 60)          # the room in front: lets the near edge glint
    return s

def camera(s, w, h, cx, cy, ppu):
    c = bpy.data.cameras.new("c"); c.type = "ORTHO"; c.clip_end = 5000
    hh = h * math.cos(TILT)
    c.sensor_fit = "HORIZONTAL"; c.ortho_scale = w
    o = bpy.data.objects.new("c", c); s.collection.objects.link(o); s.camera = o
    o.rotation_euler = (TILT, 0, 0)
    d = Vector((0, -math.sin(TILT), math.cos(TILT))) * 1000
    o.location = Vector((cx, cy, 0)) + d
    s.render.resolution_x = round(w * ppu); s.render.resolution_y = round(hh * ppu); s.render.resolution_percentage = 100

def mat(name, col, rough, metal=0.0, spec=0.5, bump=0.0, bscale=3.0, aniso=0.0, emit=None, power=0.0, trans=0.0, rvar=0.0, stretch=(1, 1, 1)):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*col, 1); p.inputs["Roughness"].default_value = rough; p.inputs["Metallic"].default_value = metal
    p.inputs["Specular IOR Level"].default_value = spec; p.inputs["Anisotropic"].default_value = aniso
    p.inputs["Transmission Weight"].default_value = trans
    if emit: p.inputs["Emission Color"].default_value = (*emit, 1); p.inputs["Emission Strength"].default_value = power
    if bump or rvar:
        t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch
        nt.links.new(t.outputs["Object"], mp.inputs[0])
        n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = bscale; n.inputs["Detail"].default_value = 6
        nt.links.new(mp.outputs[0], n.inputs["Vector"])
        if bump:
            b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = bump; b.inputs["Distance"].default_value = 0.25
            nt.links.new(n.outputs[0], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"])
        if rvar:
            n2 = nt.nodes.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 0.06; n2.inputs["Detail"].default_value = 3
            nt.links.new(mp.outputs[0], n2.inputs["Vector"])
            r = nt.nodes.new("ShaderNodeMapRange"); r.inputs[3].default_value = rough - rvar; r.inputs[4].default_value = rough + rvar; r.inputs[1].default_value = 0.3; r.inputs[2].default_value = 0.7
            nt.links.new(n2.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], p.inputs["Roughness"])
    return m

def blasted(name, col):
    """bead-blasted, anodised aluminium: a fine even grain of facets, some catching the lamp"""
    m = mat(name, col, 0.50, 0.0, 0.5); nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    t = nt.nodes.new("ShaderNodeTexCoord")
    v = nt.nodes.new("ShaderNodeTexVoronoi"); v.inputs["Scale"].default_value = 2.6; nt.links.new(t.outputs["Object"], v.inputs["Vector"])
    n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 2.2; n.inputs["Detail"].default_value = 3; nt.links.new(t.outputs["Object"], n.inputs["Vector"])
    b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.55; b.inputs["Distance"].default_value = 0.10
    nt.links.new(n.outputs[0], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"])
    r = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(v.outputs["Color"], r.inputs[0])
    q = nt.nodes.new("ShaderNodeValToRGB"); q.color_ramp.elements[0].color = (*[c * 0.62 for c in col], 1); q.color_ramp.elements[1].color = (*[c * 2.1 for c in col], 1)
    e = q.color_ramp.elements.new(0.72); e.color = (*[c * 1.12 for c in col], 1)
    nt.links.new(r.outputs[0], q.inputs[0]); nt.links.new(q.outputs[0], p.inputs["Base Color"]); return m

def turned(name, col):
    """an end faced on the lathe: rings so fine that the light fans out over it"""
    m = mat(name, col, 0.30, 1.0, aniso=0.85); nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    g = nt.nodes.new("ShaderNodeTangent"); g.direction_type = "RADIAL"; g.axis = "Z"; nt.links.new(g.outputs[0], p.inputs["Tangent"])
    t = nt.nodes.new("ShaderNodeTexCoord"); w = nt.nodes.new("ShaderNodeTexWave"); w.wave_type = "RINGS"; w.rings_direction = "Z"; w.inputs["Scale"].default_value = 1.1; w.inputs["Distortion"].default_value = 0.6
    nt.links.new(t.outputs["Object"], w.inputs["Vector"]); b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.12; b.inputs["Distance"].default_value = 0.1
    nt.links.new(w.outputs[1], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"]); return m

def lathe(s, prof, mats, seg=256, name="l"):
    """prof: [(r, z, material of the ring up to the next point)]"""
    v, f, mi = [], [], []
    for r, z, _ in prof:
        for i in range(seg):
            a = 2 * math.pi * i / seg; v.append((r * math.cos(a), r * math.sin(a), z))
    for k in range(len(prof) - 1):
        for i in range(seg):
            j = (i + 1) % seg; f.append((k * seg + i, k * seg + j, (k + 1) * seg + j, (k + 1) * seg + i)); mi.append(prof[k][2])
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.material_index = mi[i]; p.use_smooth = True
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    try: me.set_sharp_from_angle(angle=math.radians(24))
    except Exception: pass
    return o

def catcher(s, hole=None):
    if hole is None: bpy.ops.mesh.primitive_plane_add(size=1200)
    o = bpy.context.object; o.is_shadow_catcher = True
    o.data.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38)); return o

def render(s, name):
    f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    # upright again (1/cos), and the shadow's last breath fades out before the picture's edge: no box round a part
    import numpy as np
    from PIL import Image
    im = Image.open(f).convert("RGBA"); im = im.resize((im.size[0], round(im.size[1] / math.cos(TILT))), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32); h, w = a.shape[:2]; m = 0.10
    ex = np.clip(np.minimum(np.arange(w) + 0.5, w - 0.5 - np.arange(w)) / (m * w), 0, 1); ey = np.clip(np.minimum(np.arange(h) + 0.5, h - 0.5 - np.arange(h)) / (m * h), 0, 1)
    e = ex[None, :] * ey[:, None]; e = e * e * (3 - 2 * e); al = a[..., 3] / 255
    al = np.where(al < 0.97, np.clip((al - 0.02) / 0.98, 0, 1) * e, al); a[..., 3] = al * 255; a[al <= 0] = 0
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8)).save(f, optimize=True)

def knob(name, R, H, ppu, seed, cool):
    s = reset(); s.cycles.seed = seed; catcher(s)
    base = (0.030, 0.0295 + 0.0004 * cool, 0.0335 + 0.003 * cool)
    cap = blasted("cap", base)
    side = mat("side", (0.0030, 0.0030, 0.0033), 0.15, 0.0, 0.75, bump=0.02, bscale=0.8)
    edge = mat("edge", (0.36, 0.36, 0.38), 0.30, 1.0)
    c = 0.008 * R + 0.20
    prof = [(R * 1.03, 0.4, 1), (R * 1.025, H * 0.2, 1), (R * 1.0, H - c * 1.6, 1), (R - c * 0.25, H - c * 0.9, 2), (R - c * 1.1, H - c * 0.10, 0), (R - c * 1.5, H - 0.0, 0),
            (R * 0.80, H - 0.10, 0), (R * 0.45, H - 0.22, 0), (0.001, H - 0.26, 0)]
    o = lathe(s, prof, [cap, side, edge]); o.rotation_euler[2] = seed
    # the picture's middle is the cap's middle
    off = H * math.tan(TILT)
    camera(s, R * 4.0, R * 4.0, R * 0.45, off - R * 0.45, ppu); render(s, name)

def tube(s, pts, rs, m, seg=64):
    """a round pin through pts with radii rs"""
    a, b = Vector(pts[0]), Vector(pts[-1]); ax = (b - a).normalized(); L = (b - a).length
    o = lathe(s, [(r, z * L, k) for (r, z, k) in rs], m, seg); o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(ax); o.location = a; return o

def slotted(s, w, h, depth, size=700):
    """the panel with a long round-ended hole, its walls and its dark floor"""
    rr = w / 2; n = 48; ring = []
    for i in range(n + 1): a = math.pi * i / n; ring.append((rr * math.cos(a), h / 2 - rr + rr * math.sin(a)))
    for i in range(n + 1): a = math.pi + math.pi * i / n; ring.append((rr * math.cos(a), -h / 2 + rr + rr * math.sin(a)))
    N = len(ring)
    def out(k):                                                       # the same direction, on a far square
        x, y = ring[k]; m = max(abs(x), abs(y) * 0.6, 1e-3); return (x / m * size, y / m * size)
    v = [(x, y, 0) for x, y in ring] + [(*out(k), 0) for k in range(N)]
    f = [(k, N + k, N + (k + 1) % N, (k + 1) % N) for k in range(N)]
    me = bpy.data.meshes.new("p"); me.from_pydata(v, [], f); o = bpy.data.objects.new("p", me); s.collection.objects.link(o)
    me.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38)); o.is_shadow_catcher = True
    b = 0.7                                                           # the rounded lip, the wall, the floor
    off = lambda x, y, d: (x * (1 - d / max(math.hypot(x, y), 1e-3)), y * (1 - d / max(math.hypot(x, y), 1e-3)))
    v = [(x * 1.004, y * 1.002, 0.02) for x, y in ring] + [(*off(x, y, b * 0.5), -b * 0.35) for x, y in ring] + [(*off(x, y, b * 0.8), -b) for x, y in ring] + [(*off(x, y, b * 0.8), -depth) for x, y in ring]
    f = [(j * N + k, j * N + (k + 1) % N, (j + 1) * N + (k + 1) % N, (j + 1) * N + k) for j in range(3) for k in range(N)] + [tuple(range(3 * N, 4 * N))]
    me = bpy.data.meshes.new("h"); me.from_pydata(v, [], f); me.materials.append(mat("lip", (0.05, 0.05, 0.05), 0.35, 0.0, 0.6)); me.materials.append(mat("dark", (0.010, 0.010, 0.010), 0.85, bump=1.0, bscale=1.3))
    for i, q in enumerate(me.polygons): q.material_index = 0 if i < 2 * N else 1; q.use_smooth = i < 3 * N
    o = bpy.data.objects.new("h", me); s.collection.objects.link(o)

def lever(name, h, t, reach, ppu, seed):
    s = reset(); s.cycles.seed = seed; slotted(s, 17, h, 26)
    l = bpy.data.lights.new("f", "AREA"); l.energy = 2.2e5; l.size = 160; q = bpy.data.objects.new("f", l); s.collection.objects.link(q); q.location = (-60, -40, 330); q.rotation_euler = (Vector((0, 0, 0)) - q.location).to_track_quat("-Z", "Y").to_euler()
    top = 17.0; ang = t * math.radians(26); off = top * math.tan(TILT)   # the end appears off its place by the tilt: aim so that it lands on its name
    tip = Vector((0, -t * reach + top * math.tan(-TILT) * -1.0, top)); tip.y = -t * reach - (-top * math.tan(-TILT))
    foot = Vector((0, -t * reach * 0.25, -20)); ax = (tip - foot).normalized()
    pin = mat("pin", (0.80, 0.80, 0.82), 0.36, 0.72, bump=0.10, bscale=1.6, stretch=(1, 1, 0.03)); end = turned("end", (0.60, 0.60, 0.61))
    tube(s, [foot, tip], [(5.6, 0, 0), (6.1, 0.955, 0), (6.35, 0.96, 1), (6.35, 0.985, 1), (6.0, 1.0, 1), (4.5, 1.004, 1), (0.001, 1.006, 1)], [pin, end], 96)
    camera(s, 44, h + 37, 0, 0, ppu); render(s, name)

def led(name, on, ppu):
    s = reset()
    bpy.ops.mesh.primitive_plane_add(size=1200); o = bpy.context.object; o.is_shadow_catcher = True; o.data.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38))
    hole = mat("hole", (0.006, 0.006, 0.006), 0.5); lathe(s, [(3.9, 0.05, 0), (3.6, 0.12, 0), (0.001, 0.12, 0)], [hole], 64)
    lens = mat("lens", (0.13, 0.145, 0.15) if not on else (0.5, 0.95, 1.0), 0.12, 0.0, 0.6, trans=0.0 if on else 0.35, emit=(0.03, 0.62, 0.90) if on else None, power=0.95)
    lathe(s, [(3.1, 0.1, 0), (3.1, 0.7, 0)] + [(3.1 * math.cos(a * math.pi / 24), 0.7 + 1.7 * math.sin(a * math.pi / 24), 0) for a in range(1, 12)] + [(0.001, 2.4, 0)], [lens], 64)
    if on:                                                            # its hot core
        lathe(s, [(1.5, 2.2, 0), (1.0, 2.46, 0), (0.001, 2.52, 0)], [mat("core", (1, 1, 1), 0.5, emit=(0.62, 0.95, 1.0), power=1.0)], 48)
    camera(s, 24, 24, 0, 0, ppu); render(s, name)

def box(s, w, h, z0, z1, bev, m, loc=(0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(loc[0], loc[1], (z0 + z1) / 2)); o = bpy.context.object; o.scale = (w, h, z1 - z0)
    bpy.ops.object.transform_apply(scale=True); b = o.modifiers.new("b", "BEVEL"); b.width = bev; b.segments = 4; o.data.materials.append(m)
    for p in o.data.polygons: p.use_smooth = True
    return o

def key(name, w, h, state, ppu):
    """one key in its black frame: smoked satin plastic; lit, the lamp under it shows through, brightest in the middle"""
    s = reset(); catcher(s)
    fr = mat("frame", (0.001, 0.001, 0.001), 0.6, 0.0, 0.1)
    box(s, w + 5.2, h + 4.8, -2, 0.35, 0.3, fr)
    k = mat("key", (0.036, 0.039, 0.047), 0.42, 0.0, 0.5, bump=0.10, bscale=4.0)
    if state == "lit":
        nt = k.node_tree; p = nt.nodes["Principled BSDF"]
        t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (2.0 / w, 1.25 / h, 0)
        g = nt.nodes.new("ShaderNodeTexGradient"); g.gradient_type = "SPHERICAL"; c = nt.nodes.new("ShaderNodeValToRGB")
        c.color_ramp.elements[0].color = (0.0, 0.13, 0.20, 1); c.color_ramp.elements[1].color = (0.42, 0.97, 1.0, 1); e = c.color_ramp.elements.new(0.45); e.color = (0.015, 0.52, 0.74, 1)
        nt.links.new(t.outputs["Object"], mp.inputs[0]); nt.links.new(mp.outputs[0], g.inputs[0]); nt.links.new(g.outputs[0], c.inputs[0]); nt.links.new(c.outputs[0], p.inputs["Emission Color"]); p.inputs["Emission Strength"].default_value = 1.15
    box(s, w - 1.4, h, -2, 2.6, 0.7, k)
    camera(s, w + 44, h + 44, 0, 0, ppu); render(s, name)

if "knob" in WHAT:
    for i in range(int(os.environ.get("VARIANTS", "4"))): knob(f"knob{i}", 25.4, 33.0, PPU or 6, 11 + i, (0.0, 0.9, 0.45, 0.2)[i])
if "cutoff" in WHAT: knob("cutoff", 41.3, 38.0, PPU or 5, 31, 0.3)
if "lever" in WHAT:
    for n, h in ((2, 45.0), (3, 53.0), (4, 65.0)):
        for i in range(n): lever(f"lever{n}_{i}", h, 2.0 * i / (n - 1) - 1.0, (h - 3.0) / 2 - 8.0, PPU or 6, 50 + n * 4 + i)
if "led" in WHAT:
    led("led0", False, PPU or 8); led("led1", True, PPU or 8)
if "key" in WHAT:
    key("key0", 52.0, 17.0, "", PPU or 6); key("key1", 52.0, 17.0, "lit", PPU or 6)
