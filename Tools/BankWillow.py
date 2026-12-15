"""blender -b --factory-startup --python Tools/BankWillow.py
Authoring coordinates in cm. X increases to the right in the bank view, Y into the lake.
The control cage is divided into the old pollard, scaffold limbs and hanging shoots.
"""
from pathlib import Path
from math import cos, sin, tau, exp, ceil
from random import Random
import bpy
from mathutils import Vector as V

out = Path(__file__).resolve().parents[1] / 'Saved' / 'Willow'
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = Random(173)
rand = rng.uniform
z = V((0, 0, 1))
verts, faces, uv = [], [], []


def vec(a):
    return V((cos(a), sin(a), 0))


def put(p, u, v):
    verts.append(tuple(p))
    uv.append((u, v))
    return len(verts)-1


def sweep(points, radii, n, wind=None):
    # Transport the cross section along the limb. Break up its ring with twisting flutes.
    start = rand(0, tau)
    axis = vec(start)
    dist = 0
    prev = []
    # The black alder atlas stores mature bark in the left half only.
    # Allow a gutter for the lower mip levels.
    u0, span = .004, .495
    tile_height = max(72, min(330, radii[0]*9.0))
    for j, (p, r) in enumerate(zip(points, radii)):
        t = (points[min(len(points)-1,j+1)] - points[max(0,j-1)]).normalized()
        if j:
            dist += (p-points[j-1]).length
        if abs(axis.dot(t)) > .999:
            axis = z if abs(t.z) < .85 else vec(0)
        side = t.cross(axis).normalized()
        axis = side.cross(t)
        ring = []
        for i in range(n+1):
            a = tau*(i%n)/n
            b = a + .0028*dist + .07*sin(.048*dist+start)
            rad = r
            if n >= 8:
                rad *= 1 + .063*cos(3*b+start)+.053*sin(7*b)+.032*cos(13*b+dist*.014)+.018*sin(25*b)
                if n > 20:
                    rad += min(1,r*.065)*(1.15*sin(35*b+.7*sin(5*a+dist*.12))+rand(-.65,.65))
                    rad += .037*r*sin(9*a+.071*dist+start)
            pos = p+rad*(cos(a)*axis+sin(a)*side)
            if wind is None:
                ring.append(put(pos, u0 + span*i/n, start + dist/tile_height))
            else:
                ring.append(put(pos, -.2-.05*i/n, 1-wind[j]))
            if j and i:
                faces.append((prev[i-1],prev[i],ring[i],ring[i-1]))
        prev = ring
    if wind is None:
        faces.append(tuple(prev[:-1]))


def limb(*knots):
    path = [V(x[:3]) for x in knots]
    pts, thickness = [], []
    for j, (b,c) in enumerate(zip(path,path[1:])):
        a, d = path[max(0,j-1)], path[min(len(path)-1,j+2)]
        steps = ceil((b-c).length/4.8)
        for k in range(steps):
            t = k/steps
            pts.append(b.lerp(c,t*t*(3-2*t)) + .44*t*(1-t)*((c-a)*(1-t)-(d-b)*t))
            thickness.append((1-t)*knots[j][3]+t*knots[j+1][3])
    sweep(pts+[path[-1]],thickness+[knots[-1][3]],max(9,min(96,int(knots[0][3]*2.5))))
    return path


# Low, asymmetrical fork, heaviest on the water side.
trunk = limb((0,0,-36,84),(1,0,6,79),(-4,0,38,59),(-7,4,88,47),(-23,2,146,49),
             (-42,0,202,55),(-48,-5,246,47),(-45,-6,267,26))
root_start = len(verts)
for i in range(14):
    a = i*tau/14+rand(-.12,.12)
    d, w = vec(a),vec(a+1.571)
    length = rand(125,240)
    width = rand(13,24)
    h = rand(56,99)
    origin = d*26 + z*h - V((13,0,0))
    knee = d*rand(66,93)+w*rand(-15,15)+z*rand(13,21)
    toe = d*length + w*rand(-33,33)-z*rand(11,24)
    joint = knee.lerp(toe,.49)+w*rand(-15,15)+z*10
    limb((*origin,width*.65),(*(d*42+z*47),width),(*knee,width*.92),(*joint,width*.55),(*toe,2))
    limb((*knee,width*.49),(*(joint+w*29-z*8),width*.38),(*(toe+w*63),1))

# The bank slopes away under the exposed roots. Bend their outer ends into the soil.
for i in range(root_start,len(verts)):
    x,y,h = verts[i]
    grade = .24*x-.12*y
    verts[i] = (x,y,h + min(grade,0) + .55*max(grade,0))

left = limb((-32,1,185,32),(-86,1,221,25),(-135,-3,239,20),(-187,4,237,18),
            (-251,9,280,16),(-300,-3,300,13),(-359,0,312,10),(-408,19,353,7),(-480,15,381,4))
low = limb((*left[4],13),(-303,31,272,10),(-347,52,239,9),(-396,67,245,6),
           (-457,96,224,4),(-516,114,249,2))
reach = limb((*left[6],9),(-405,-48,314,7),(-477,-82,350,6),(-510,-118,391,3))
top = limb((-15,-12,139,35),(-47,-27,224,33),(-63,-28,273,29),(-91,-34,313,25),
           (-152,-17,359,20),(-191,-6,411,15),(-213,-12,461,11),(-255,0,498,7),(-302,31,520,3))
high = limb((*top[5],13),(-148,-62,469,10),(-137,-71,504,8),(-91,-76,541,5),(-51,-57,565,2))
right = limb((-28,7,165,33),(-8,16,235,28),(-1,14,304,22),(45,30,352,17),
             (69,22,402,13),(94,11,469,10),(143,22,510,6),(204,20,550,3))
side = limb((-21,21,178,23),(22,18,235,16),(65,-11,275,12),(112,-27,305,8),
            (166,-44,321,6),(220,-59,322,4),(256,-47,349,2))
back = limb((-21,0,210,25),(-48,72,285,19),(-107,144,332,13),(-139,212,385,10),
            (-199,245,431,6),(-254,264,471,3))
front = limb((*top[4],14),(-188,-93,394,10),(-211,-153,418,7),(-278,-221,462,4))
land = limb((*right[4],11),(88,-67,431,8),(108,-121,489,5),(139,-187,511,3))
# Each entry gives the last woody joint, centre of a spray fan and its drop.
fans = [
    (low[5], -600,95,287,291),(low[4],-520,196,303,278),(low[3],-449,210,322,223),
    (low[2],-359,178,304,165),(low[1],-273,145,332,137),
    (left[8],-576,-14,437,302),(left[8],-545,117,448,205),(left[7],-462,127,510,193),
    (left[6],-388,6,483,192),(left[5],-309,89,465,163),
    (reach[3],-548,-167,409,398),(reach[2],-484,-225,362,356),
    (reach[1],-425,-178,462,242),(reach[3],-555,-74,480,197),
    (top[8],-380,47,559,219),(top[8],-346,-53,576,199),
    (top[7],-283,-22,618,201),(top[6],-226,102,579,170),
    (high[3],-156,-122,604,146),(high[4],-44,-122,626,167),
    (high[2],-117,-185,538,154),(high[1],-170,-163,473,137),
    (right[6],104,20,605,181),(right[7],233,53,554,195),
    (right[7],261,-42,515,149),(right[5],32,160,565,216),
    (right[4],126,156,483,245),(right[3],137,132,382,204),
    (side[6],299,-62,324,158),(side[5],234,-148,361,177),(side[4],181,32,358,163),
    (back[5],-343,266,493,237),(back[4],-202,309,527,202),
    (back[3],-67,300,452,190),(back[3],-129,338,386,205),(back[2],-225,261,365,188),
    (front[3],-365,-254,517,190),(front[3],-285,-295,550,155),
    (front[2],-187,-279,533,133),(front[2],-121,-208,460,123),
    (land[3],179,-210,503,205),(land[2],93,-171,556,175),(land[1],34,-134,605,215),
]
shoots = []
for base, x, y, h, drop in fans:
    end = V((x,y,h))
    middle = base.lerp(end,.54)+vec(rand(0,tau))*rand(12,26)+z*rand(0,20)
    limb((*base,4.3),(*middle,2.9),(*end,1.3))
    phase = rand(0,tau)
    for j in range(8):
        a = phase+j*2.4
        d = vec(a)
        level = end if j%3 else middle
        tip = level+d*rand(33,91)+z*rand(3,60)
        crook = level.lerp(tip,.48)+vec(a+1.571)*rand(-13,13)+z*rand(4,21)
        limb((*level,1.77),(*crook,1.05),(*tip,.39))
        for k in range(6):
            anchor = tip if k<3 else crook if k<5 else level
            length = rand(.52,1.07)*drop if k<4 else rand(.18,.68)*drop
            length = min(length,anchor.z-rand(6,39))
            shoots.append((anchor, a+rand(-1.7,1.7), length, rand(25,74)))

# Smaller, open forks between the main curtains, including a fringe below the lake limb.
for base, x, y, h, drop in [
        (low[4],-574,-43,246,237),(low[3],-485,-69,238,205),
        (low[3],-426,93,214,171),(low[2],-372,74,195,128),
        (left[5],-338,-54,367,108),(left[6],-434,-118,341,116),
        (top[5],-276,-97,401,96),(top[5],-94,20,463,104),
        (top[6],-323,-4,479,106),(right[3],16,-62,399,117),
        (right[4],138,-94,456,121),(side[3],149,-69,315,113),
        (side[4],239,30,384,158),(back[2],-17,215,374,148)]:
    end = V((x,y,h))
    mid = base.lerp(end,.54)+vec(rand(0,tau))*19+z*rand(-6,16)
    limb((*base,3.1),(*mid,2.1),(*end,1.1))
    for j in range(5):
        a = rand(0,tau)
        node = mid if j==0 else end
        tip = node+vec(a)*rand(24,46)+z*rand(-2,34)
        limb((*node,1.2),(*(node.lerp(tip,.6)+z*7),.75),(*tip,.26))
        for k in range(5):
            shoots.append((tip,a+rand(-1.4,1.4),min(tip.z-9,drop*rand(.4,1.06)),rand(16,43)))
# Fill the thinner landward rim without reshuffling the accepted crown or closing the fork.
leaf_state = rng.getstate()
for base, x, y, h, drop in [
        (right[5],172,83,517,189),(right[6],236,24,473,182),
        (land[2],185,-104,455,192),(land[3],236,-154,430,198),
        (side[5],262,18,353,215),(side[4],195,-85,316,183),
        (right[4],88,105,424,153),(land[1],65,-141,482,173)]:
    end = V((x,y,h))
    mid = base.lerp(end,.5)+vec(rand(0,tau))*16+z*18
    limb((*base,2.9),(*mid,2.0),(*end,1.1))
    for j in range(6):
        a = j*2.4+rand(-.5,.5)
        start = mid if j%3==0 else end
        tip = start+vec(a)*rand(28,63)+z*rand(6,51)
        limb((*start,1.3),(*(start.lerp(tip,.6)+z*11),.83),(*tip,.32))
        for k in range(6):
            shoots.append((tip,a+rand(-1.6,1.6),drop*rand(.55,1.12),rand(26,57)))
rng.setstate(leaf_state)
wood_count = len(faces)


def curtain(p, a, length, reach):
    along, side = vec(a), vec(a+tau/4)
    rise = rand(6,39)
    phase = rand(0,tau)
    tone = rand(.22,.74)
    def point(t):
        bow = 1-exp(-5*t)
        return (p+along*(reach*bow+3*sin(8*t))+side*(6*(cos(phase+6*t)-cos(phase)))
                + z*(rise*bow*(1-t)-length*t**1.43))
    steps = max(10,ceil(length/14))
    sweep([point(i/steps) for i in range(steps+1)], [.33-.26*i/steps for i in range(steps+1)],3,
          [min(1,length/270)*(i/steps)**1.6 for i in range(steps+1)])
    count = int((length+reach*.65)/3.3)
    for j in range(count):
        t = (j+.63)/count
        radial = vec(a+j*2.4+rand(-.44,.44))
        angle = rand(.51,1.31)*(1-.46*t)
        root = point(t)
        stem = (point(t+.01)-root).normalized()
        direction = (radial*sin(angle)-z*cos(angle)+stem*max(0,.68-t)).normalized()
        cross = V((-radial.y,radial.x,rand(-.61,.61))).normalized()
        size = rand(11,19)*(1.0-.25*t)
        mid = root+direction*size*.42
        tip = root+direction*size*.84-z*(size*.23)
        w = size*rand(.072,.104)
        colour = tone+rand(-.15,.18)+.07*t
        weight = min(1,length/270)*t**1.6
        i = put(root,colour-.066,1-weight)
        put(mid-cross*w,colour-.026,.984-weight)
        put(mid+radial*.43,colour+.13,.984-weight)
        put(mid+cross*w,colour-.024,.984-weight)
        put(tip,colour+.04,.96-weight)
        faces.extend([(i,i+1,i+2),(i,i+2,i+3),(i+2,i+1,i+4),(i+3,i+2,i+4)])


for args in shoots:
    curtain(*args)
name = 'SM_BankWillow'
mesh = bpy.data.meshes.new(name)
mesh.from_pydata(verts,[],faces)
obj = bpy.data.objects.new(name,mesh)
bpy.context.collection.objects.link(obj)
for slot, colour in [('Bark',(.18,.13,.085,1)),('Shoots',(.21,.32,.069,1))]:
    mat = bpy.data.materials.new(slot)
    mat.diffuse_color = colour
    mesh.materials.append(mat)
for f in mesh.polygons:
    f.use_smooth = f.index < wood_count
    f.material_index = int(f.index >= wood_count)
layer = mesh.uv_layers.new()
for loop in mesh.loops:
    layer.data[loop.index].uv = uv[loop.vertex_index]
print('Willow geometry',len(shoots),len(verts),len(faces),flush=True)
bpy.context.scene.unit_settings.scale_length = .01
# Frame the same silhouette when opening the editable source in Blender.
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.clip_end = 10000
            view.shading.color_type = 'MATERIAL'
            view.overlay.show_overlays = False
            view.region_3d.view_distance = 1320
            view.region_3d.view_location = V((-175,0,329))
            view.region_3d.view_rotation = (2**-.5,2**-.5,0,0)
            view.region_3d.view_perspective = 'ORTHO'
bpy.ops.wm.save_as_mainfile(filepath=str(out/(name+'.blend')), compress=True)
bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')), axis_forward='-Y',axis_up='Z',
                         apply_unit_scale=True,bake_space_transform=True,mesh_smooth_type='FACE',bake_anim=False)
