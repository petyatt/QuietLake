"""Blender: orthographic impostor for all seven sets of lace, behind the actual frames."""
import bpy
from pathlib import Path
from math import pi
house=Path(bpy.data.filepath).stem
assert house in ('House01','House02','House03')
out=Path(__file__).resolve().parents[1]/'Saved'/house
out.mkdir(exist_ok=True,parents=True)
s=bpy.context.scene
cam=s.camera
cam.data.type='ORTHO'
cam.data.clip_start=.001
cam.data.ortho_scale=1.26
cam.location=(0,-3.092,1.909) if house=='House02' else (.115,-2.412,2.163)
if house=='House03':cam.location=(-.49,-2.872,1.909)
cam.rotation_euler=(pi/2,0,0)
s.render.resolution_x=s.render.resolution_y=1024
s.render.resolution_percentage=100
s.render.filepath=str(out/'Pane.png')
s.cycles.samples=14
s.cycles.device='CPU'
s.cycles.max_bounces=3
# The joinery remains modelled in game. Leave only the cloth in the opening.
for o in s.objects:
    if o.name.startswith('Окно 1.2') and 'Тюль' not in o.name:o.hide_render=True
bpy.ops.render.render(write_still=True)
