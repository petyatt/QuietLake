"""After BuildVillageMeadow and the forest bake, dress the current Lake level.
In the editor run 'py .../DressLakeBanks.py'. The original forest can be recovered
from a pre-trim level or regenerated with BuildLakeBiomes. Bank dressing is replaced
by tag. The ground, beds, water actors, village plots and stocking are read only.
"""
from collections import defaultdict, Counter
import math
from pathlib import Path
from random import Random
import struct
import unreal as u

BL = u.LakeBiomeLibrary
MAP = '/Game/Maps/Lake'
TAG = 'QuietLake_BankFlora'
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split('.')[0] == MAP
forest, = [a for a in actors.get_all_level_actors() if a.get_actor_label()=='LakeVegetation']
meadow, = [a for a in actors.get_all_level_actors() if a.actor_has_tag('QuietLake_VillageMeadow')]
old = [a for a in actors.get_all_level_actors() if a.actor_has_tag(TAG)]
banks = [v.to_tuple() for v in BL.fishing_banks()]
src = Path(u.Paths.project_content_dir(), 'Maps/LakeGround.bin').resolve().read_bytes()
assert struct.unpack('<4sii', src[:12]) == (b'QLG1',1387,1135)
data = memoryview(src)[32:].cast('H')
WATER = -25.


def height(x,y):
    a,b = x*.01+620,y*.01+580
    i,j = int(a),int(b)
    p,q = a-i,b-j
    k = i+1387*j
    return ((data[k]*(1-p)+data[k+1]*p)*(1-q)+(data[k+1387]*(1-p)+data[k+1388]*p)*q-32768)*.78125


def log(text):
    u.log('BANKS '+str(text))


def lane(x,y,pad=0):
    for a,b,dx,dy in banks:
        dist = (x-a)*dx+(y-b)*dy
        if -3500 < dist < 1350 and abs((x-a)*dy-(y-b)*dx) < 320+pad:
            return True
    return False


def transform(x,y,z,scale,r,angle=None):
    return u.Transform(location=[x,y,z], rotation=u.Rotator(0,0,r.uniform(-180,180) if angle is None else angle),
                       scale=[scale]*3 if isinstance(scale,float) else scale)


def point(i,side,land):
    x,y,dx,dy = banks[i]
    return x+dy*side+dx*land,y-dx*side+dy*land


# Dominant canopy tree, flowers, rush colonies, lily colonies, shrubs, and shore stones.
profiles = [
    ('Alder','WhiteClover',3,2,2,0),     # camp, willow placed by LakeVillage
    ('','Dandelion',2,3,1,0),            # village pier
    ('Alder','Dock',6,3,5,1),
    ('Birch','BankFern',2,0,3,10),
    ('Spruce','BankFern',1,1,6,5),
    ('Birch','VillageDaisy',2,0,2,3),
    ('Alder','BankFern',2,1,7,5),
    ('Pine','Yarrow',1,0,2,8),
    ('Birch','VillageButtercup',3,1,2,1),
    ('Spruce','BankFern',4,2,6,2),
    ('','WhiteClover',2,1,0,2),
    ('','VillageDaisy',1,1,1,1),
    ('Pine','Yarrow',1,0,3,9),
    ('Alder','Dock',3,2,4,2),
    ('Alder','VillageButtercup',8,5,4,1),
    ('','WhiteClover',7,6,3,0),
    ('','VillageCornflower',2,3,1,0),
    ('Birch','VillageDaisy',2,1,2,7),
    ('','Dandelion',4,2,2,0),
]
assert len(profiles)==len(banks)==19
batches = defaultdict(list)
wind = list(forest.get_components_by_class(u.InstancedSkinnedMeshComponent))
assert len(wind)>=6
groups = defaultdict(list)
used = defaultdict(list)


def mark(x,y):
    used[x//500,y//500].append((x,y))


def room(x,y):
    return all((x-a)**2+(y-b)**2>440**2 for i in (-1,0,1) for j in (-1,0,1)
               for a,b in used[x//500+i,y//500+j])


def thin():
    for c in wind:
        for t in BL.wind_tree_transforms(c):
            x,y = t.translation.x,t.translation.y
            margin,green = BL.planting_mask(x,y).to_tuple()
            fade = (margin + 4*math.sin(.0037*x+.0021*y)+2*math.cos(.005*y)) / 32
            threshold = ((int(x)*73856093 ^ int(y)*19349663) & 65535)/65536
            if margin<1 or fade<threshold or green>.48 or lane(x,y,230):
                continue
            if height(x,y)<=WATER+10 or BL.clearing_at(x,y) or BL.village_plant_blocked(x,y,True):
                continue
            groups[c].append(t)
            mark(x,y)
    before = sum(c.get_instance_count() for c in wind)
    count = sum(len(groups[c]) for c in wind)
    assert 1500<count<=before
    log(('tree retention',before,count))
    for c in forest.get_components_by_class(u.InstancedStaticMeshComponent):
        name = c.get_editor_property('static_mesh').get_name()
        # PCG meadow now owns this whole layer, including the former lawn islands.
        if name.startswith('SM_Lawn'):
            groups[c] = []
            continue
        rush = name.startswith(('SM_Reed','SM_Bulrush','SM_Sedge'))
        for j in range(c.get_instance_count()):
            t = c.get_instance_transform(j,True)
            x,y = t.translation.x,t.translation.y
            margin,green = BL.planting_mask(x,y).to_tuple()
            if margin<=0 or lane(x,y,140) or (not rush and green>.15): continue
            z = height(x,y)
            if rush:
                if not (-90<z<82) or ('Sedge' in name and z<-35): continue
            elif z<=WATER+4: continue
            if BL.bank_access_reserved(x,y): continue
            t.translation = u.Vector(x,y,z-3)
            groups[c].append(t)


def cover(name,x,y,scale,r,sink=1.5):
    z = height(x,y)
    if z<WATER+6 or BL.bank_access_reserved(x,y): return False
    if abs(z-height(x+29,y))>13 or abs(z-height(x,y+29))>13: return False
    batches[name].append(transform(x,y,z-sink,scale,r))
    return True


def shore(i,side):
    # Find the waterline separately for each patch along a curved bank.
    def h(t):
        return height(*point(i,side,t))-WATER
    lo,hi=-850,920
    if h(lo)>0 or h(hi)<0: return None
    for _ in range(10):
        mid=(lo+hi)/2
        if h(mid)>0: hi=mid
        else: lo=mid
    return hi


def plant_bank(i):
    tree,flower,reeds,lilies,shrubs,stones = profiles[i]
    r = Random(36713+719*i)
    before = Counter({n:len(a) for n,a in batches.items()})
    if tree:
        kinds = [c for c in wind if tree in c.get_name()]
        for k in range(3 if i not in (0,17) else 1):
            for _ in range(0 if old else 34):
                side = r.uniform(820,1690) * (-1 if (k+i)%2 else 1)
                x,y = point(i,side,r.uniform(310,1270))
                z = height(x,y)
                if (z<10 or lane(x,y,385) or not room(x,y) or BL.bank_access_reserved(x,y)
                        or BL.village_plant_blocked(x,y,True) or BL.clearing_at(x,y) in ('path','landing','footbridge','stream','camp','pier','lookout')):
                    continue
                groups[r.choice(kinds)].append(transform(x,y,z-8,r.uniform(.65,.91),r))
                mark(x,y)
                break

    r = Random(1009+i*4711)
    # Lower tufts feather the edge of the worn standing area. The centre stays bare.
    for _ in range(1280):
        side=r.choice((-1,1))*r.uniform(205,1510)
        base=shore(i,side)
        if base is None: continue
        inland=r.uniform(39,1060)
        x,y=point(i,side,base+inland)
        if lane(x,y,-80) or BL.planting_mask(x,y).y>.58 and inland>590: continue
        if i==0 and abs(side)<730 and inland>160: continue
        island=math.sin(x/141)+.57*math.sin(y/74)+.83*math.cos((x+2*y)/290)
        small=abs(side)<405 or island<-.31 or i in (7,10,12)
        if i in (7,10,12) and r.random()<.52: continue
        if inland< 90 and not small:
            name=r.choice(['Sedge_A','Sedge_B'])
        elif small:
            name=r.choice(['Lawn_A','Grass_Low','Grass_Low'])
        elif island>1 and i in (2,6,9,14,16):
            name=r.choice(['Grass_B','VillageTimothy','Sedge_B'])
        else:
            name=r.choice(['VillageFescue','Grass_A','Grass_Low'])
        cover(name,x,y,r.uniform(.65,1.11),r)

    for k in range(12+shrubs+stones):
        side=r.choice((-1,1))*r.uniform(510,1410)
        base=shore(i,side)
        if base is None: continue
        stone = k<stones
        shrub = stones<=k<stones+shrubs
        inland=r.uniform(34,172) if stone else r.uniform(225,1040)
        kind='Boulders' if stone else r.choice(['Shrub_A','Shrub_B']) if shrub else flower
        for j in range(1 if shrub else r.randint(2,5)):
            x,y=point(i,side+r.gauss(0,62),base+inland+r.gauss(0,46))
            if lane(x,y,260 if shrub else 50) or BL.village_plant_blocked(x,y,True): continue
            if i==0 and abs(side)<800: continue
            if shrub and (not room(x,y) or BL.clearing_at(x,y) in ('path','pier','landing','camp')): continue
            size = r.uniform(.09,.32) if stone else r.uniform(.19,.43) if shrub else r.uniform(.55,1.02)
            cover(kind,x,y,size,r,5 if stone or shrub else 1)

    for k in range(reeds+lilies):
        floating=k>=reeds
        for attempt in range(16):
            side=(-1 if (k+i)%2 else 1)*r.uniform(550 if not floating else 670,1530)
            base=shore(i,side)
            if base is None: continue
            offshore = r.uniform(210,570) if floating else r.uniform(9,131)
            x,y=point(i,side,base-offshore)
            d=WATER-height(x,y)
            if (41<d<162 if floating else 2<d<61) and not lane(x,y,175): break
        else: continue
        for _ in range(r.randint(7,17)):
            x,y=point(i,side+r.gauss(0,117),base-offshore+r.gauss(0,73 if floating else 52))
            z=height(x,y)
            if lane(x,y,145) or BL.bank_access_reserved(x,y): continue
            if floating:
                if not 37<WATER-z<174: continue
                if any(height(x+a,y+b)>WATER-3 for a,b in [(58,0),(-58,0),(0,58),(0,-58)]): continue
                kind=r.choice(['LilyPads']*5+['LilyWhite','LilyNuphar'])
                z=WATER+.36
            else:
                if not -68<z<6: continue
                kind=r.choice(['Reed_A','Reed_B','Bulrush','Bulrush' if i in (2,14,15) else 'Reed_A'])
                z-=4
            batches[kind].append(transform(x,y,z,r.uniform(.64,.99),r))
    diff = Counter({n:len(a) for n,a in batches.items()})-before
    log(('site',i+1,sum(diff.values()),dict(diff)))
    assert sum(diff.values())>35

def understory(i):
    """Interrupted sweeps of vegetation following the shore and contours above each swim."""
    tree,flower,reeds,lilies,shrubs,stones = profiles[i]
    r=Random(100011+i*211)
    wooded = i in (2,3,4,5,6,7,8,9,11,12,13,14)
    wild = i in (2,3,4,6,9,13,14)
    step=33 if wooded else 39
    for s in range(-1890,1890,step):
        base=shore(i,s)
        if base is None: continue
        for d in range(10, 1810 if wooded else 1080, step):
            side=s+r.uniform(-step*.49,step*.49)
            x,y=point(i,side,base+d+r.uniform(-step*.48,step*.48))
            z=height(x,y)
            if z<WATER+6: continue
            apron=abs(side)
            if apron<160 or (apron<285 and d<380) or (i==0 and apron<720 and d<830): continue
            if i==1 and apron<298: continue
            if not wooded and d>420 and BL.planting_mask(x,y).y>.48: continue
            if BL.bank_access_reserved(x,y): continue
            if d>720 and BL.village_plant_blocked(x,y,True): continue
            phase=math.sin((x+y*.23)/184)+.64*math.sin((x*.8-y)/71)+.53*math.sin((x*.42+y)/256)
            rate=.6+.22*phase
            if i in (7,10,12): rate*=.65
            if d>910: rate*=.53
            if r.random()>rate: continue
            if apron<355 or phase<-.7:
                name=r.choice(['Lawn_B','Grass_Low'])
            elif d<133:
                name=r.choice(['Sedge_A','Sedge_B','Grass_A','VillageFescue'])
            elif phase>.45:
                name=r.choice(['VillageFescue','VillageTimothy','Grass_A','Grass_B','VillageFescue'])
            else:
                name=r.choice(['Lawn_A','Grass_A','Grass_Low','VillageFescue'])
            if d<175 and i==10 and r.random()<.65: continue
            if name not in ('Grass_Low','Lawn_A','Lawn_B') and lane(x,y,22): continue
            cover(name,x,y,r.uniform(.75,1.18),r,2)
    # Saplings and ferns stay out of the path and the angler's backswing.
    if wooded:
        for k in range(8+shrubs*3):
            s=r.choice([-1,1])*r.uniform(680,1930)
            d=r.uniform(325,1980)
            x,y=point(i,s,d)
            if lane(x,y,365) or BL.clearing_at(x,y) in ('path','stream','footbridge','landing','lookout','camp'): continue
            if BL.village_plant_blocked(x,y,True) or not room(x,y): continue
            if wild or k%2==0:
                cover(r.choice(['Shrub_A','Shrub_B']),x,y,r.uniform(.23,.58),r,9)
            for _ in range(r.randint(4,11)):
                a,b=x+r.gauss(0,95),y+r.gauss(0,91)
                if lane(a,b,85): continue
                cover(r.choice(['BankFern' if wild else 'Sedge_B',flower,'Dock','BankFern']),
                      a,b,r.uniform(.71,1.26),r,3)
    for k in range(2 if i in (3,4,7,9,12,13) else 0):
        s=r.choice([-1,1])*r.uniform(680,1200)
        base=shore(i,s)
        if base is not None:
            x,y=point(i,s,base+r.uniform(150,350))
            if not lane(x,y,290):
                cover('Branch',x,y,r.uniform(.43,.92),r,7)
    # Irregular small clusters at the edge of the path, not a line of identical shrubs.
    for k in range(10):
        s=r.choice([-1,1])*r.uniform(414,1430)
        base=shore(i,s)
        if base is None: continue
        d=r.uniform(86,641)
        herb=flower if k%3 else ('BankFern' if wild else 'WhiteClover')
        for _ in range(6):
            x,y=point(i,s+r.gauss(0,61),base+d+r.gauss(0,57))
            if not lane(x,y,64) and not (i==0 and abs(s)<720):
                cover(herb,x,y,r.uniform(.74,1.09),r)




def apron(i):
    # Keep the landing and the swing clear, but break up the straight meeting of
    # the meadow and the clearing with short blades and low-growing clover.
    r=Random(231*i+27)
    for s in range(-580,581,19):
        side=s+r.uniform(-8,8)
        if i==1 and abs(side)<188: continue
        base=shore(i,side)
        if base is None: continue
        for d in range(0,780,24):
            y0=d+r.uniform(-11,11)
            x,y=point(i,side,base+y0)
            z=height(x,y)
            if z<WATER+2 or BL.bank_access_reserved(x,y): continue
            border=122+32*math.sin(d*.023+i)+17*math.sin(.045*side)
            if i==0 and d>110 and abs(side)<465:continue
            if abs(side)<border and d>43: continue
            if abs(side)<80 and d>28: continue
            if d<72:
                if abs(side)<90 and i not in (16,17):continue
                name='Grass_Low' if r.random()<.67 else 'Lawn_B'
                scale=r.uniform(.55,.96)
                sink=3.6
            else:
                if r.random()>.42+.12*math.sin(.04*x+.014*y):continue
                name=r.choice(['Grass_Low','Lawn_A','Lawn_B'])
                if abs(side)>275 and math.sin(.043*x)+math.cos(.036*y)>1.2 and r.random()<.28:
                    name='WhiteClover' if i%3 else 'Dandelion'
                scale=r.uniform(.59,1.)*min(1.,abs(side)/243)
                sink=1.7
            batches[name].append(transform(x,y,z-sink,scale,r))
    # Low, open shoreline between the village plots. Stop on either side of the track.
    if i in (0,1,10,15,16,17,18):
        for side in range(-2440,2440,32):
            if abs(side)<820: continue
            base=shore(i,side)
            if base is None: continue
            for d in range(25,375,32):
                x,y=point(i,side+r.uniform(-15,15),base+d+r.uniform(-15,15))
                if lane(x,y,160):continue
                kind='Sedge_B' if d<105 and math.sin(x*.013)+math.sin(y*.024)>.77 else r.choice(['Lawn_B','Grass_A','Grass_Low'])
                cover(kind,x,y,r.uniform(.61,.99),r,2)


def fine_sward():
    # Fill between the small PCG clumps with lower, broad patches at a different angle.
    r=Random(46174)
    for c in meadow.get_components_by_class(u.InstancedStaticMeshComponent):
        if c.get_editor_property('static_mesh').get_name()!='SM_Grass_Low' or c.get_instance_count()<30000: continue
        for i in range(c.get_instance_count()):
            if r.random()>.56: continue
            p=c.get_instance_transform(i,True).translation
            x,y=p.x+r.uniform(12,31),p.y+r.uniform(12,31)
            if BL.village_plant_blocked(x,y,False) or lane(x,y,80):continue
            scale=r.uniform(.98,1.22)
            cover('Lawn_A',x,y,[scale,scale,r.uniform(.69,.94)],r,1.35)


def village_herbs():
    r = Random(101077)
    for c in meadow.get_components_by_class(u.InstancedStaticMeshComponent):
        kind=c.get_editor_property('static_mesh').get_name()
        if kind not in ('SM_VillageTimothy','SM_VillageFescue','SM_VillageClover','SM_VillageDaisy','SM_Lawn_B'): continue
        for i in range(c.get_instance_count()):
            if r.random()>(.24 if kind=='SM_VillageClover' else .018): continue
            q=c.get_instance_transform(i,True).translation
            if lane(q.x,q.y,90): continue
            edge=BL.village_plant_blocked(q.x,q.y,True)
            if kind=='SM_Lawn_B' or kind=='SM_VillageClover':
                herb=r.choice(['WhiteClover']*3+['Dandelion'])
            elif edge and kind=='SM_VillageTimothy':
                herb=r.choice(['Dock','Nettle'])
            else:
                herb=r.choice(['Yarrow','WhiteClover','Dandelion','Yarrow'])
            for _ in range(r.randint(2,6)):
                x,y=q.x+r.gauss(0,68),q.y+r.gauss(0,64)
                if not lane(x,y,90):
                    cover(herb,x,y,r.uniform(.62,1.),r)


def bake():
    if not old:
        thin()
    else:
        for c in wind:
            for t in BL.wind_tree_transforms(c):
                groups[c].append(t)
                mark(t.translation.x,t.translation.y)
    for i in range(len(profiles)):
        plant_bank(i)
        understory(i)
        apron(i)
    village_herbs()
    fine_sward()
    out=actors.spawn_actor_from_class(u.Actor,u.Vector(0,0,0))
    out.get_editor_property('root_component').set_mobility(u.ComponentMobility.STATIC)
    out.set_editor_property('tags',[TAG])
    for name,plants in batches.items():
        path='/Game/Plants/Shore/SM_'+name
        cull=3200 if name in ('Lawn_A','Lawn_B','Grass_Low') else 5200
        if name.startswith('Shrub'):
            path='/Game/Plants/PV/SM_PV_'+name
            cull=12000
        elif name in ('Boulders','Branch'):
            path='/Game/Village/Lakeside/SM_'+name
            cull=10300
        elif name.startswith(('Lily','Reed','Bulrush')):
            cull=15100
        assert BL.add_bank_instances(out,u.load_asset(path),plants,cull), name
    forest.modify()
    for c,ts in groups.items():
        c.modify()
        c.clear_instances()
        if ts:
            if c in wind: c.add_instances(ts,[0]*len(ts),False,True)
            else: c.add_instances(ts,False,True,False)
        assert c.get_instance_count()==len(ts)
    for a in old: assert actors.destroy_actor(a)
    out.set_actor_label('LakeBankFlora')
    assert u.EditorLoadingAndSavingUtils.save_map(world,MAP)
    log(('saved',sum(len(groups[c]) for c in wind),sum(map(len,batches.values())),{n:len(v) for n,v in batches.items()}))


if __name__=='__main__':
    bake()
