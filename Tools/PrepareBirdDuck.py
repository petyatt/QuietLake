"""Makes the duck (Tripo Studio model) swim and flee: imports the rigged glb, adds two wing bones
with weights, authors a 2-second paddle loop and a 1-second frightened paddle, renders check frames
and exports the mesh, the actions and the textures for Unreal.

    blender --background --factory-startup --python Tools/PrepareBirdDuck.py

The model and its rig come from Tripo Studio (text prompt, HD v3.1, rigged as an avian). Tripo's own
retarget refused the generated motion on the avian skeleton, so the clips are made here by hand:
root bob and rock, spine and head nods, webbed feet paddling, tail wag, folded wings that stir.
The glb is stored unpacked (Saved/TripoGet/duck_rigged_plain.glb) because it uses
EXT_meshopt_compression, which Blender cannot read.

Wings: the Tripo rig has no wing bones, so two are added here (Duck_Wing_L/R) and skinned by distance
to the folded wing, which sits on the flank above the waterline. The flee clip flaps them.
"""
import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SOURCE = os.path.join(ROOT, "Saved", "TripoGet", "duck_rigged_plain.glb")
OUT = os.path.join(ROOT, "Tools", "GeneratedBirds")
os.makedirs(OUT, exist_ok=True)

FPS = 24
SWIM_FRAMES = 48          # 2 s
FLEE_FRAMES = 24          # 1 s

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SOURCE)

# Tripo puts a 2 m icosphere next to the model as a scale reference: not part of the bird.
for ob in list(bpy.data.objects):
    if ob.type == "MESH" and ob.name.startswith("Icosphere"):
        bpy.data.objects.remove(ob, do_unlink=True)

arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
mesh = next((o for o in bpy.data.objects if o.type == "MESH"), None)
if arm is None or mesh is None:
    raise RuntimeError("the duck glb has no armature or mesh")

print("QUIET_LAKE_BIRD_DUCK mesh:", mesh.name, len(mesh.data.vertices), "verts")

# ------------------------------------------------------------------ wing bones
# The folded wing lies on the flank: shoulder near the spine, quills back towards the tail.
WING_ROOT = Vector((0.0, 0.02, 0.60))          # on the spine, between the shoulders
WING_TIP = Vector((0.185, -0.24, 0.575))       # inside the folded quills, towards the tail
WING_REACH = 0.090                             # how far the skin follows the wing

bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
for side, sign in (("L", -1.0), ("R", 1.0)):
    name = "Duck_Wing_" + side
    if name in arm.data.edit_bones:
        arm.data.edit_bones.remove(arm.data.edit_bones[name])
    bone = arm.data.edit_bones.new(name)
    bone.head = (sign * WING_ROOT.x, WING_ROOT.y, WING_ROOT.z)
    bone.tail = (sign * WING_TIP.x, WING_TIP.y, WING_TIP.z)
    bone.parent = arm.data.edit_bones.get("tripo::Spine_1")
    bone.use_connect = False
bpy.ops.object.mode_set(mode="OBJECT")

# weights: soft falloff around the wing bone
for side, sign in (("L", -1.0), ("R", 1.0)):
    group = mesh.vertex_groups.get("Duck_Wing_" + side) or mesh.vertex_groups.new(name="Duck_Wing_" + side)
    a = Vector((sign * WING_ROOT.x, WING_ROOT.y, WING_ROOT.z))
    b = Vector((sign * WING_TIP.x, WING_TIP.y, WING_TIP.z))
    ab = b - a
    touched = 0
    for v in mesh.data.vertices:
        p = v.co
        if p.z < 0.40 or p.y > 0.30 or p.y < -0.45:
            continue
        t = max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
        d = (p - (a + ab * t)).length
        w = max(0.0, min(1.0, 1.0 - d / WING_REACH))
        w = w * w * (3.0 - 2.0 * w)          # smoothstep
        if w <= 0.001:
            continue
        touched += 1
        for ge in v.groups:
            other = mesh.vertex_groups[ge.group]
            if other.name == group.name:
                continue
            if ge.weight > 0.0:
                other.add([v.index], ge.weight * (1.0 - w), "REPLACE")
        group.add([v.index], w, "REPLACE")
    print("QUIET_LAKE_BIRD_DUCK wing", side, "vertices", touched)

bpy.context.view_layer.update()
bones = {b.name: b for b in arm.data.bones}
print("QUIET_LAKE_BIRD_DUCK bones:", ", ".join(sorted(bones)))

# ------------------------------------------------------------------ actions
arm.animation_data_create()
for pb in arm.pose.bones:
    pb.rotation_mode = "XYZ"

wing_l = arm.pose.bones.get("Duck_Wing_L")
wing_r = arm.pose.bones.get("Duck_Wing_R")
root = arm.pose.bones.get("tripo::Root")
spine0 = arm.pose.bones.get("tripo::Spine_0")
spine1 = arm.pose.bones.get("tripo::Spine_1")
neck = arm.pose.bones.get("tripo::Head_0")
head = arm.pose.bones.get("tripo::Head_1")
tail = arm.pose.bones.get("bone_1")

leg_pairs = []
for bone_name, side in (
    ("tripo::0_Right_Limb_0", +1),
    ("tripo::0_Right_Limb_1", +1),
    ("tripo::0_Right_Limb_2", +1),
    ("tripo::0_Left_Limb_0", -1),
    ("tripo::0_Left_Limb_1", -1),
    ("tripo::0_Left_Limb_2", -1),
):
    pb = arm.pose.bones.get(bone_name)
    if pb is not None:
        leg_pairs.append((pb, side))


def new_action(name):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    if hasattr(action, "slots") and action.slots:
        arm.animation_data.action_slot = action.slots[0]
    return action


def key_legs(frame, t, rate, amplitude):
    """One webbed foot: hip swings forward and back, the knee follows a little later."""
    for pb, side in leg_pairs:
        phase = 0.0 if side > 0 else math.pi
        k = 0.0
        if pb.name.endswith("_0"):
            k = amplitude * math.sin(2 * math.pi * rate * t + phase)
        elif pb.name.endswith("_1"):
            k = 0.55 * amplitude * math.sin(2 * math.pi * rate * t + phase + 1.9)
        else:
            k = 0.30 * amplitude * math.sin(2 * math.pi * rate * t + phase + 2.6)
        pb.rotation_euler = (k, 0.0, 0.12 * k)
        pb.keyframe_insert("rotation_euler", frame=frame)


def key_wings(frame, angle, sweep):
    for pb, sign in ((wing_l, -1.0), (wing_r, 1.0)):
        if pb is None:
            continue
        # local X of the wing bone runs along the body: turning around it lifts the quills
        pb.rotation_euler = (sign * angle, 0.0, sign * sweep)
        pb.keyframe_insert("rotation_euler", frame=frame)


def swim_pose(frame, total):
    t = (frame - 1) / float(total)
    w = 2 * math.pi * t
    bob = 0.006 * math.sin(2 * w)
    if root is not None:
        root.location = (0.0, bob, 0.0)                     # bone Y is up
        root.rotation_euler = (0.030 * math.sin(2 * w + 0.8), 0.045 * math.sin(w), 0.0)
        root.keyframe_insert("location", frame=frame)
        root.keyframe_insert("rotation_euler", frame=frame)
    if spine0 is not None:
        spine0.rotation_euler = (0.012 * math.sin(2 * w + 0.5), 0.0, 0.0)
        spine0.keyframe_insert("rotation_euler", frame=frame)
    if spine1 is not None:
        spine1.rotation_euler = (0.020 * math.sin(2 * w + 1.1), 0.0, 0.0)
        spine1.keyframe_insert("rotation_euler", frame=frame)
    if neck is not None:
        neck.rotation_euler = (0.040 * math.sin(w + 2.0), 0.0, 0.030 * math.sin(w * 0.5 + 0.4))
        neck.keyframe_insert("rotation_euler", frame=frame)
    if head is not None:
        head.rotation_euler = (0.045 * math.sin(w + 2.6), 0.0, 0.040 * math.sin(w + 1.1))
        head.keyframe_insert("rotation_euler", frame=frame)
    if tail is not None:
        tail.rotation_euler = (0.0, 0.0, 0.050 * math.sin(2 * w + 0.3))
        tail.keyframe_insert("rotation_euler", frame=frame)
    key_legs(frame, t, 2.0, 0.42)                            # two paddle strokes a second
    # Folded wings mostly lie still, but a real duck stirs them and flicks them now and then.
    stir = 0.12 + 0.07 * math.sin(2 * w + 0.7)
    shuffle = 0.55 * max(0.0, math.sin(w - 1.2)) ** 6        # one sharp flick per loop
    key_wings(frame, stir + shuffle, 0.04 * math.sin(w))


def flee_pose(frame, total):
    t = (frame - 1) / float(total)
    w = 2 * math.pi * t
    if root is not None:
        root.location = (0.0, 0.004 * math.sin(2 * w), 0.0)
        root.rotation_euler = (0.05 * math.sin(w) + 0.04, 0.05 * math.sin(w), 0.0)
        root.keyframe_insert("location", frame=frame)
        root.keyframe_insert("rotation_euler", frame=frame)
    if spine1 is not None:
        spine1.rotation_euler = (0.06, 0.0, 0.0)             # tail lifted, chest up
        spine1.keyframe_insert("rotation_euler", frame=frame)
    if neck is not None:
        neck.rotation_euler = (-0.16, 0.0, 0.0)              # neck stretched forward
        neck.keyframe_insert("rotation_euler", frame=frame)
    if head is not None:
        head.rotation_euler = (-0.08, 0.0, 0.02 * math.sin(3 * w))
        head.keyframe_insert("rotation_euler", frame=frame)
    if tail is not None:
        tail.rotation_euler = (0.0, 0.0, 0.04 * math.sin(3 * w))
        tail.keyframe_insert("rotation_euler", frame=frame)
    key_legs(frame, t, 4.0, 0.55)                            # four frantic strokes a second
    key_wings(frame, 0.28 + 0.34 * math.sin(2 * math.pi * 3 * t), 0.10 * math.sin(2 * math.pi * 3 * t))


swim = new_action("DuckSwim")
for f in range(1, SWIM_FRAMES + 2):
    swim_pose(f, SWIM_FRAMES)
flee = new_action("DuckFlee")
for f in range(1, FLEE_FRAMES + 2):
    flee_pose(f, FLEE_FRAMES)


def all_fcurves(a):
    """Blender 5.x keeps curves in slotted channel bags; older builds have action.fcurves."""
    try:
        return list(a.fcurves)
    except AttributeError:
        pass
    out = []
    for layer in getattr(a, "layers", []):
        for strip in getattr(a, "strips", []):
            for bag in getattr(strip, "channelbags", []):
                out.extend(bag.fcurves)
    return out


for action in (swim, flee):
    for fc in all_fcurves(action):
        for kp in fc.keyframe_points:
            kp.interpolation = "BEZIER"
    print("QUIET_LAKE_BIRD_DUCK action", action.name, action.frame_range[:])

bpy.context.scene.render.fps = FPS

# ------------------------------------------------------------------ check render
scene = bpy.context.scene

cam_data = bpy.data.cameras.new("BirdCam")
cam = bpy.data.objects.new("BirdCam", cam_data)
scene.collection.objects.link(cam)
cam.location = (2.1, -1.45, 1.02)
target = Vector((0.0, 0.0, 0.40))
cam.rotation_euler = (target - Vector(cam.location)).to_track_quat("-Z", "Y").to_euler()
scene.camera = cam
cam_data.lens = 60

sun_data = bpy.data.lights.new("Sun", "SUN")
sun_data.energy = 3.2
sun = bpy.data.objects.new("Sun", sun_data)
sun.rotation_euler = (math.radians(48), 0.0, math.radians(35))
scene.collection.objects.link(sun)
fill_data = bpy.data.lights.new("Fill", "AREA")
fill_data.energy = 120
fill_data.size = 3.0
fill = bpy.data.objects.new("Fill", fill_data)
fill.location = (-1.4, -1.6, 1.6)
fill.rotation_euler = (math.radians(55), 0.0, math.radians(-35))
scene.collection.objects.link(fill)

world = bpy.data.worlds.new("BirdWorld")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.30, 0.34, 0.38, 1.0)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.8
scene.world = world

scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 20
scene.render.resolution_x = 960
scene.render.resolution_y = 640
scene.render.image_settings.file_format = "PNG"

shots = [
    ("BirdDuck_swim", swim, (5, 17, 29, 41)),
    ("BirdDuck_flee", flee, (3, 7, 11, 15)),
]
for prefix, action, frames in shots:
    arm.animation_data.action = action
    if hasattr(action, "slots") and action.slots:
        arm.animation_data.action_slot = action.slots[0]
    for shot, frame in enumerate(frames):
        scene.frame_set(frame)
        scene.render.filepath = os.path.join(ROOT, "Saved", "%s_%d.png" % (prefix, shot))
        bpy.ops.render.render(write_still=True)
        print("QUIET_LAKE_BIRD_DUCK shot", prefix, shot, "frame", frame)

# ------------------------------------------------------------------ textures
images = {img.name: img for img in bpy.data.images if img.size[0] > 0}
color_img = None
normal_img = None
orm_img = None
for name, img in images.items():
    low = name.lower()
    if low.startswith("color"):
        color_img = img
    elif low.startswith("normal"):
        normal_img = img
    elif low.startswith("orm"):
        orm_img = img

for img, kind in ((color_img, "Color"), (normal_img, "Normal"), (orm_img, "ORM")):
    if img is None:
        continue
    path = os.path.join(OUT, "T_Duck_%s.png" % kind)
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    print("QUIET_LAKE_BIRD_DUCK texture", kind, path)

# downy duckling: desaturate and warm the adult plumage
if color_img is not None:
    import numpy as np

    w, h = color_img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    color_img.pixels.foreach_get(px)
    px = px.reshape(-1, 4)
    lum = px[:, :3].mean(axis=1, keepdims=True)
    # Downy chicks: dark olive-brown back, warm cream breast; keep the adult pattern as a hint.
    down = (0.15 * px[:, :3] + 0.85 * lum) * np.array([0.64, 0.52, 0.29])
    down = down * (0.82 + 0.35 * lum)
    down = np.clip(down, 0.0, 1.0)
    out_px = np.concatenate([down, px[:, 3:4]], axis=1).astype(np.float32)
    chick = bpy.data.images.new("T_Duck_Duckling", w, h)
    chick.colorspace_settings.name = color_img.colorspace_settings.name
    chick.pixels.foreach_set(out_px.ravel())
    chick.filepath_raw = os.path.join(OUT, "T_Duck_Duckling.png")
    chick.file_format = "PNG"
    chick.save()
    print("QUIET_LAKE_BIRD_DUCK texture Duckling", chick.filepath_raw)

# ------------------------------------------------------------------ export
mesh.select_set(True)
arm.select_set(True)
bpy.context.view_layer.objects.active = arm
fbx = os.path.join(OUT, "SKM_Duck.fbx")
bpy.ops.export_scene.fbx(
    filepath=fbx,
    use_selection=True,
    object_types={"ARMATURE", "MESH"},
    add_leaf_bones=False,
    bake_anim=True,
    bake_anim_use_all_actions=True,
    bake_anim_use_all_bones=True,
    bake_anim_use_nla_strips=False,
    bake_anim_force_startend_keying=True,
    mesh_smooth_type="FACE",
    path_mode="COPY",
    embed_textures=False,
)
print("QUIET_LAKE_BIRD_DUCK exported", fbx, os.path.getsize(fbx))
print("QUIET_LAKE_BIRD_DUCK_READY")
