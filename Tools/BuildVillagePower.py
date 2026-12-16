"""Blender 5.2, --background --factory-startup --python Tools/BuildVillagePower.py.
Meshes use metric local coordinates. Blender +X stays +X in UE, -Y becomes +Y.
Keep the wire grooves in sync with the sockets in LakeVillagePower.cpp.
"""
import math
import sys
import wave
from array import array
from pathlib import Path

import bpy
from mathutils import Vector as V

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Tools'))
from VillageGeometry import Model, TILES, FACES, X, Y, Z

OUT = ROOT / 'Saved' / 'VillagePower'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
# Material tag in UV2.y. Tint and roughness survive instancing and LOD reduction.
STYLE = {
    'Iron': (0, (.098,.076,.061)), 'Zinc': (1,(.39,.41,.42)),
    'Clay': (2,(.78,.745,.63)), 'Cable': (3,(.014,.012,.011)),
    'Cement': (4,(.52,.485,.42)), 'Paint': (5,(.225,.31,.375)),
    'Brown': (6,(.126,.044,.027)), 'Yellow': (7,(.98,.59,.018)),
    'Pine': (0,(1.02,.95,.88)), 'Glass': (0,(.87,.84,.68)), 'Grid': (0,(.16,.16,.15))
}
SLOTS = ['Hardware','Timber','Globe','MeshFence']
for key, (tag, _) in STYLE.items():
    TILES[key] = ({'Pine':1,'Glass':2,'Grid':3}.get(key,0),tag)
preview = {}
for name in SLOTS:
    preview[name] = bpy.data.materials.new(name)

class Part(Model):
    def __init__(self,name):
        super().__init__(name, 170)
        self.name = 'SM_' + name

    def slab(self,center,size,kind='Iron',solid=False,basis=(X,Y,Z),value=1):
        self.box(center,size,kind,tuple(i*value for i in STYLE[kind][1]),basis,solid)

    def rod(self,p,q,r,kind='Iron',sides=8):
        a = V(q)-V(p)
        axis = a.normalized()
        u = axis.orthogonal().normalized()
        self.turn(p, [(0,r),(a.length,r)],kind,sides,(u,axis.cross(u),axis))

    def turn(self,p,profile,kind,sides=12,axes=(X,Y,Z),aspect=1):
        # A lathed profile, with continuous circumference UV and flat end caps.
        a,b,c = axes
        start = len(self.points)
        rings = len(profile)
        for h,r in profile:
            for j in range(sides):
                t = math.tau*j/sides
                self.points.append(V(p)+a*(math.cos(t)*r)+b*(math.sin(t)*r*aspect)+c*h)
        tint = STYLE[kind][1]
        for row in range(rings-1):
            k = start+row*sides
            u,v = [h/4.2 for h,r in profile[row:row+2]]
            for j in range(sides):
                l,m = k+j,k+(j+1)%sides
                i,o = j/sides*.63,(j+1)/sides*.63
                self.face([l,m,m+sides,l+sides],[(u,i),(u,o),(v,o),(v,i)],kind,tint,True)
        for row in (0,rings-1):
            seq = list(range(sides)) if row else list(reversed(range(sides)))
            self.face([start+row*sides+j for j in seq],
                      [(.5+.45*math.cos(math.tau*j/sides),.5+.45*math.sin(math.tau*j/sides)) for j in seq],kind,tint)

    def bend(self,points,r,kind='Cable',sides=7):
        # Smooth continuous tube. Parallel transport keeps the profile stable through a return bend.
        pts = list(map(V,points))
        start = len(self.points)
        n = (pts[1]-pts[0]).orthogonal().normalized()
        for i,point in enumerate(pts):
            d = (pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized()
            n = (n-d*n.dot(d)).normalized()
            b = d.cross(n)
            for j in range(sides):
                t = math.tau*j/sides
                self.points.append(point+r*(n*math.cos(t)+b*math.sin(t)))
            if i:
                k = start+(i-1)*sides
                for j in range(sides):
                    l,m = k+j,k+(j+1)%sides
                    self.face([l,m,m+sides,l+sides],[(0,0),(0,1),(1,1),(1,0)],kind,STYLE[kind][1],True)

    def pin(self,p,scale=1,kind='Clay'):
        # p is the centre of the tie groove, not the bottom of the porcelain.
        self.rod(V(p)-Z*.172*scale,V(p)-Z*.045*scale,.016*scale)
        profile=[(-.098,.069),(-.084,.069),(-.049,.052),(-.036,.047),
                 (-.028,.061),(-.016,.061),(-.011,.043),(.01,.043),(.016,.054),(.031,.051),(.041,.033)]
        self.turn(p,[(z*scale,r*scale) for z,r in profile],kind)

    def strap(self,z,r,kind='Iron',height=.05):
        self.turn((0,0,z),[(0,r),(height,r)],kind)
        self.slab((r,0,z+height/2),(.027,.09,height),kind)
        self.rod((r,0,z+height/2),(r+.031,0,z+height/2),.014,'Zinc',6)

    def export_art(self,offset):
        bpy.ops.object.select_all(action='DESELECT')
        def add(name,points,faces):
            data=bpy.data.meshes.new(name)
            data.from_pydata(points,[],faces)
            obj=bpy.data.objects.new(name,data)
            bpy.context.scene.collection.objects.link(obj)
            obj.select_set(True)
            return obj
        obj=add(self.name,self.points,self.faces)
        bpy.context.view_layer.objects.active=obj
        mesh=obj.data
        used=sorted(set(self.slots))
        for slot in used:
            mesh.materials.append(preview[SLOTS[slot]])
        mesh.polygons.foreach_set('material_index',[used.index(i) for i in self.slots])
        mesh.polygons.foreach_set('use_smooth',self.smooth)
        for key,values in zip(('Surface','VariationRG','BlueTile'),self.streams):
            layer=mesh.uv_layers.new(name=key,do_init=False)
            layer.uv.foreach_set('vector',values)
        mesh.uv_layers.active_index=0
        mesh.uv_layers[0].active_render=True
        mesh.update()
        assert not mesh.validate(),self.name
        for i,pts in enumerate(self.collision):
            add('UCX_'+self.name+'_%02d'%i,pts,FACES)
        bpy.ops.export_scene.fbx(filepath=str(OUT/(self.name+'.fbx')),use_selection=True,
            object_types={'MESH'},axis_forward='-Y',axis_up='Z',bake_space_transform=True,
            bake_anim=False,mesh_smooth_type='FACE',path_mode='STRIP')
        for item in list(bpy.context.selected_objects):
            item.location=offset
            if item!=obj:
                item.hide_set(True)
                item.hide_render=True
        # Give the editable .blend colour-coded material slots, separate from UE shader tags.
        colours={}
        for key,(slot,tag) in TILES.items():
            if key not in STYLE or slot not in used:continue
            mat=bpy.data.materials.get('Village.'+key) or bpy.data.materials.new('Village.'+key)
            mat.diffuse_color=(*((.22,.134,.068) if key=='Pine' else STYLE[key][1]),1)
            colours[slot,tag]=len(mesh.materials)
            mesh.materials.append(mat)
        for face,slot in zip(mesh.polygons,self.slots):
            face.material_index=colours[slot,round(8*(1-self.streams[2][2*face.loop_start+1]))]
        print('POWER_EXPORT',self.name,len(self.faces),len(self.collision))

def post(incoming=False):
    m=Part('FeederPole' if incoming else 'LinePole')
    m.turn((0,0,0),[(.03,.144),(1.24,.135),(3.1,.125),(5.2,.119),(7.76,.105),(7.79,.092)],'Pine',16)
    m.hull((0,0,3.84),(.234,.234,7.78))
    m.slab((-.241,0,.57),(.214,.236,1.82),'Cement',True)
    m.slab((-.241,0,1.49),(.205,.226,.028),'Cement')
    for h in (.34,1.17):
        m.strap(h,.148)
        for s in (-1,1):
            m.slab((-.166,s*.133,h+.025),(.405,.026,.051))
            m.rod((-.36,s*.087,h+.025),(-.39,s*.087,h+.025),.018,'Zinc',6)
        m.slab((-.361,0,h+.025),(.025,.29,.051))
    # Shelves for the four main insulators. The pole's local +X points into the street.
    for z in (7.22,7.62):m.strap(z,.116)
    m.slab((0,-.12,7.70),(1.93,.087,.083))
    for s in (-1,1):
        m.rod((0,-.12,7.24),(.63*s,-.12,7.68),.023)
        for x in (() if incoming else (.28,.84)):
            m.pin((x*s,-.12,7.90))
            m.rod((x*s,-.156,7.70),(x*s,-.18,7.70),.018,'Zinc',6)
    if incoming:
        # Western end: three brown line posts and a cable guard down the far side.
        m.rod((0,-.202,-.21),(0,-.202,6.32),.059,'Zinc',12)
        for z in (.72,1.49,3.42,5.9):
            m.slab((0,-.185,z),(.156,.178,.046))
        for x in (-.78,0,.78):
            m.pin((x,-.12,7.99),1.58,'Brown')
            m.bend([(x,-.12,7.99),(x,-.31,7.88),(x*.93,-.33,7.46),
                    (x*.55,-.29,6.95),(x*.04,-.202,6.47),(x*.04,-.202,6.27)],.018)
    m.export_art((-4,0,0) if incoming else (0,0,0))

def branch():
    m=Part('BranchArm')
    m.slab((0,-.124,-.20),(1.66,.095,.078),'Iron')
    m.strap(-.23,.122)
    for x in (-.72,-.24,.24,.72):
        m.pin((x,-.124,0))
    m.export_art((0,0,7.23))

def lamp():
    m=Part('VergeLamp')
    for z in (5.03,5.66):m.strap(z,.134,'Zinc')
    m.rod((.1,0,5.68),(1.58,0,6.04),.035,'Zinc')
    m.rod((.1,0,5.05),(1.11,0,5.93),.021)
    m.turn((1.67,0,6),[(-.025,.336),(.014,.338),(.092,.303),(.143,.218),(.165,.08)],'Zinc',20,aspect=.61)
    m.turn((1.67,0,6),[(-.046,.348),(-.012,.348)],'Iron',20,aspect=.61)
    m.turn((1.67,0,6),[(-.172,.07),(-.146,.19),(-.11,.251),(-.04,.301)],'Glass',20,aspect=.61)
    m.export_art((0,0,0))

def tap():
    m=Part('ServiceTap')
    m.strap(-.176,.131)
    m.slab((.19,0,-.154),(.225,.045,.052))
    m.slab((.289,0,-.154),(.048,.405,.048))
    for s in (-1,1):
        m.pin((.29,.155*s,0),.8)
        m.bend([(.29,s*.155,0),(.215,s*.14,-.07),(.17,s*.09,-.21),(.12,s*.073,-.24)],.009)
    m.export_art((0,0,6.91))

def mast():
    m=Part('Gooseneck')
    m.turn((0,0,0),[(-.12,.033),(.98,.033)],'Zinc')
    hook=[(0,0,.90)]+[(.129*(1-math.cos(t)),0,.98+.129*math.sin(t)) for t in
                           [j*math.pi/16 for j in range(17)]]+[(.258,0,.869)]
    m.bend(hook,.033,'Zinc',12)
    m.turn((.258,0,0),[(.85,.04),(.895,.04)],'Zinc')
    m.turn((.258,0,0),[(.846,.031),(.852,.031)],'Cable')
    m.strap(.555,.042)
    m.slab((.12,0,.58),(.245,.044,.038))
    m.slab((.218,0,.58),(.047,.414,.04))
    for s in (-1,1):
        m.pin((.218,s*.155,.727),.78)
        m.bend([(.218,s*.155,.727),(.291,s*.17,.68),(.339,s*.169,.529),
                (.335,s*.145,.455),(.315,s*.116,.421),(.276,s*.064,.425),
                (.254,s*.028,.49),(.258,s*.012,.71),(.258,s*.012,.86)],.0085)
    m.export_art((2,0,2))

def footings():
    m=Part('GableStand')
    m.rod((0,0,-1.9),(0,0,0),.033,'Zinc',12)
    for h in (-.91,-1.64):
        m.strap(h,.043,'Zinc')
        m.slab((-.275,0,h+.024),(.544,.048,.045),'Zinc')
        m.slab((-.514,0,h+.024),(.061,.24,.086),'Zinc')
        for sign in (-1,1):
            m.rod((-.5,.088*sign,h+.024),(-.463,.088*sign,h+.024),.014,'Iron',6)
    m.export_art((2,0,2))
    m=Part('RoofSeal')
    m.turn((0,0,0),[(-.245,.124),(.054,.12),(.137,.057),(.184,.045)],'Cable',12)
    m.strap(.135,.061,'Zinc',.022)
    m.export_art((3,0,.24))

def station():
    # Facing +X. A compact, weathered kiosk on runners, with a closed wire-netting gate.
    m=Part('TransformerKiosk')
    for s in (-1,1):
        m.slab((-.48,s*1.26,.03),(2.8,.43,.99),'Cement',True)
        m.slab((-.48,s*1.26,.56),(2.43,.18,.112))
    m.slab((-.48,0,1.745),(2.12,3.60,2.31),'Paint',True)
    for z in (.65,2.84):m.slab((-.48,0,z),(2.18,3.68,.094),'Iron')
    for side in (-1,1):
        m.slab((-.48,1.8*side,1.75),(2.17,.08,2.25),'Paint',value=.78)
        for x in (-1.47,.5):
            m.slab((x,1.845*side,1.75),(.09,.07,2.21),'Paint',value=.73)
        for z in (1.14,2.35):
            m.slab((-.49,1.853*side,z),(1.67,.035,.63),'Cable')
            for j in range(8):
                m.slab((-.49,1.885*side,z-.26+j*.075),(1.68,.081,.041),'Paint',value=.82)
        if side==1:m.slab((-.48,0,2.945),(2.42,3.95,.073),'Zinc',value=.62)
        m.slab((-.48,side*1.8,2.88),(2.44,.128,.105),'Iron')
    for j in range(-15,16):
        m.slab((-.48,j*.127,3.006),(2.46,.034,.052),'Zinc',value=.77)
    for j,y in enumerate((-.99,-.198,.594,1.386)):
        m.slab((.61,y,1.74),(.079,.778,2.02),'Paint',value=.94+j*.033)
        m.slab((.654,y,1.09),(.025,.618,.488),'Cable')
        for k in range(6):
            m.slab((.676,y,.91+k*.074),(.073,.623,.042),'Paint',value=.78)
        h=(-1)**j
        for z in (1.01,2.43):
            m.rod((.657,y-.372*h,z-.081),(.657,y-.372*h,z+.081),.024)
        m.slab((.691,y+.32*h,1.73),(.064,.102,.043),'Iron')
        m.rod((.731,y+.32*h,1.63),(.731,y+.32*h,1.75),.019,'Zinc')
    # Enamelled, two-colour warning plate with a raised lightning symbol.
    for x,r,kind in ((.661,.239,'Cable'),(.666,.203,'Yellow')):
        m.poly([(x,.594+y*r,2.17+z*r) for y,z in [(-1,-.62),(1,-.62),(0,1.09)]],kind,STYLE[kind][1])
    for pts in [[(-.012,.101),(-.047,-.018),(.004,-.011),(.041,.101)],
                [(-.035,.014),(-.015,-.099),(.056,.015)]]:
        ps=[(.671,.594+y,2.17+z) for y,z in pts]
        if (V(ps[1])-V(ps[0])).cross(V(ps[2])-V(ps[0])).x<0:ps.reverse()
        m.poly(ps,'Cable',STYLE['Cable'][1])
    m.slab((-.83,1.09,3.45),(1.29,1.04,.96),'Paint')
    m.slab((-.83,1.09,3.96),(1.42,1.17,.081),'Zinc')
    m.slab((-.83,1.09,4.06),(1.65,.091,.082))
    for x in (-1.44,-.83,-.22):
        m.turn((x,1.09,4.08),[(0,.069),(.48,.052)],'Brown')
        for j in range(3):
            m.turn((x,1.09,4.15+j*.121),[(0,.101),(.033,.104),(.077,.063)],'Brown')
        m.rod((x,1.09,4.53),(x,1.09,4.64),.035,'Zinc')
    for x in (-1.44,-.83,-.22,.39):
        m.pin((x,-1.64,3.25),1.14,'Brown')
        m.rod((x,-1.64,3.01),(x,-1.64,3.16),.035,'Zinc')
    # Ground follows a shallow slope. Skirt the posts and plinths into the soil.
    def panel(p,q,gate=False):
        p,q=V(p),V(q)
        width=(q-p).length
        for z in (.15,1.57):
            m.beam(p+Z*z,q+Z*z,.047,.056,'Iron',STYLE['Iron'][1])
        if gate:
            m.rod(p+Z*.15,q+Z*1.57,.019)
            m.slab(q+Z*.93,(.09,.19,.055))
        m.poly([p+Z*.15,q+Z*.15,q+Z*1.57,p+Z*1.57],'Grid',STYLE['Grid'][1],
               [(0,0),(width/.091,0),(width/.091,12),(0,12)])
        m.hull((p+q)*.5+Z*.76,(abs(p.x-q.x)+.065,abs(p.y-q.y)+.065,1.58+abs(p.z-q.z)))
    pts=[V((x,y,-x*.096)) for x,y in ((2.41,-3.08),(2.41,-.68),(2.41,.68),(2.41,3.08),
                  (0,3.08),(-2.69,3.08),(-2.69,1),(-2.69,-1),(-2.69,-3.08),(0,-3.08))]
    for i,p in enumerate(pts):
        m.slab(p+Z*.65,(.08,.08,2.03),'Iron')
        m.slab(p+Z*1.668,(.091,.091,.031),'Zinc')
        panel(p,pts[(i+1)%len(pts)],i==1)
    m.export_art((8,1,0))

def loop():
    # Integer cycles in an eight-second mono clip, including the slow sidebands.
    samples=array('h')
    for n in range(8*24000):
        t=math.tau*n/24000
        core=math.sin(100*t)+.29*math.sin(200*t+.43)+.18*math.sin(300*t+1.9)
        level=.84+.072*math.sin(.375*t)+.044*math.cos(.625*t)
        samples.append(round(16000*level*(core+.056*math.sin(600*t)+.024*math.sin(900*t))))
    with wave.open(str(OUT/'A_KioskHum.wav'),'wb') as f:
        f.setparams((1,2,24000,0,'NONE','NONE'))
        f.writeframes(samples.tobytes())

post()
post(True)
branch()
lamp()
tap()
mast()
footings()
station()
loop()
bpy.ops.object.select_all(action='DESELECT')
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Design/VillagePower/VillagePower.blend'), compress=True)
