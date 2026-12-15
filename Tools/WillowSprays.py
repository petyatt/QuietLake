"""Blender background script. Build three willow sprays for the PVE foliage palette.
Local +Z follows the distributor's aim. Distances are in centimetres.
"""
import bpy
import math
import random
from mathutils import Vector
from pathlib import Path

out = Path(__file__).resolve().parents[1] / 'Saved' / 'Willow'
out.mkdir(exist_ok=True, parents=True)
for variant, length in enumerate((66, 110, 148)):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rng = random.Random(12 + variant)
    verts, faces, uv = [], [], []

    def point(p, u, v):
        verts.append(tuple(p))
        uv.append((u, v))
        return len(verts) - 1

    def shoot(base, span, phase, spread):
        along = Vector((math.cos(phase), math.sin(phase), 0))
        side = Vector((-along.y, along.x, 0))
        def centre(t):
            return (base + along * (spread * (1 - math.exp(-4*t)) + math.sin(t*5)*3)
                    + side * (3*math.sin(phase+6*t) - 3*math.sin(phase))
                    + Vector((0, 0, span*t)))
        rings = []
        for j in range(11):
            t = j / 10
            r = (.32 - .26*t) * (1 if span > 60 else .63)
            rings.append([point(centre(t) + r*(along*math.cos(i*math.tau/3)+side*math.sin(i*math.tau/3)),
                                .02, .5) for i in range(3)])
            if j:
                for i in range(3):
                    faces.append((rings[j-1][i-1],rings[j-1][i],rings[j][i],rings[j][i-1]))
        count = int(span/2.8)
        for j in range(count):
            t = (j + .65)/count
            a = phase + j*2.4 + rng.uniform(-.4,.4)
            angle = rng.uniform(.42,1.25) * (1-.32*t)
            p = centre(t)
            radial = Vector((math.cos(a), math.sin(a), 0))
            d = radial*math.sin(angle) + Vector((0,0,math.cos(angle)))
            w = Vector((-radial.y, radial.x, rng.uniform(-.52,.52))).normalized()
            size = rng.uniform(10,18)*(1-.24*t)
            colour = rng.uniform(.27,.95)
            mid = p + d*size*.38
            end = p + d*size*.86 + Vector((0,0,size*.21))
            i = point(p, colour, .46)
            point(mid-w*size*.103, colour, 0)
            point(mid+radial*.42, colour+.045, .5)
            point(mid+w*size*.103, colour, 1)
            point(end, colour-.04, .54)
            faces.extend([(i,i+1,i+2),(i,i+2,i+3),(i+2,i+1,i+4),(i+3,i+2,i+4)])
        return centre

    main = shoot(Vector(), length, .9+variant*2, 21)
    for j in range(3):
        shoot(main(.08+j*.19), length*rng.uniform(.33,.69), j*2.4 + variant, rng.uniform(14,32))
    name = 'SM_WillowSpray' + str(variant+1)
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    me.materials.append(bpy.data.materials.new('Willow'))
    layer = me.uv_layers.new()
    for loop in me.loops:
        layer.data[loop.index].uv = uv[loop.vertex_index]
    bpy.ops.export_scene.fbx(filepath=str(out / (name+'.fbx')), global_scale=.01, axis_forward='-Y',
                             axis_up='Z', apply_unit_scale=True, bake_space_transform=True, mesh_smooth_type='FACE')
