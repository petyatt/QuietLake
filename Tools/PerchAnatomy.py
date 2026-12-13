import bmesh
import numpy as np
from mathutils import Vector
from mathutils import geometry

def orient_shells(bm, min_volume=15000):
    # Propagate winding through each closed component separately. Even a
    # tiny tooth has its own inside and outside, independent of the jaw.
    todo=set(bm.faces)
    while todo:
        start=todo.pop()
        shell=[start]
        for f in shell:
            for edge in f.edges:
                a,b=edge.link_faces
                other=b if a==f else a
                if other in todo:
                    if not edge.is_contiguous:other.normal_flip()
                    todo.remove(other)
                    shell.append(other)
        origin=start.verts[0].co.copy()
        volume=0.
        for face in shell:
            a,b,c=[v.co-origin for v in face.verts]
            volume+=a.dot(b.cross(c))
        if volume<0:
            for face in shell:face.normal_flip()
    bm.normal_update()
    assert all(e.is_contiguous for e in bm.edges)
    volume=bm.calc_volume(signed=True)
    assert volume>min_volume, volume
    return volume

def flank(t,z):
    # Side profile interpolated between the scales above and below the fin.
    return 8.43-.0039*(t-37)**2-.018*(z+2.7-.078*(t-37))**2

def flank_uv(t,z):
    # Project the scale rows from the intact flank. Align the vertical
    # band at station 39 and keep the belly gradient on the same level.
    # The donor island narrows around its dark stripe. Reflect the rows
    # behind the blade so both shoulder stripes retain their natural width.
    span=abs(t-32.55)
    station=42.26+.91*min(span,8.35)+.22*max(0,span-8.35)
    stripe=min(1,max(0,(station-44.4)/2.45))
    depth=np.interp(z,[-17,-14,-10,-6,-3,-1,2],[-13.1,-12.1,-9.75,-6.05,-3.1,-1.45,-.4])
    depth-=(1-stripe)*min(3.5,max(0,(z+7)*.48))
    dx=station-46
    dx+=min(1,max(0,(-depth-9.4)/2.7))*(46-station)*.43
    dz=8+depth
    return .3401-.00773*dx-.00638*dz,.6326-.00645*dx+.00785*dz

def cut_fin(bm,s,part):
    def offset(p):
        t=-p.x
        return flank(t,p.z)+.36+.28*min(1,max(0,(t-26)/6))+max(0,24.85-t)*2+max(0,p.z+3.95)*max(0,28-t)*.55
    faces=[f for f in bm.faces if 22<-f.calc_center_median().x<44 and -13.6<f.calc_center_median().z<-2 and s*f.calc_center_median().y>5]
    edges={e for f in faces for e in f.edges}
    verts={v for e in edges for v in e.verts}
    for v in verts:v.co.y-=s*offset(v.co)
    cut=bmesh.ops.bisect_plane(bm,geom=faces+list(edges)+list(verts),plane_co=(0,0,0),plane_no=(0,s,0),dist=.0001)
    seam=[e for e in cut['geom_cut'] if isinstance(e,bmesh.types.BMEdge)]
    rim={v for e in seam for v in e.verts}
    for v in verts|rim:v.co.y+=s*offset(v.co)
    assert len(seam)==len(rim)>60
    # The outer blade is a separate shell, including its rolled trailing edge.
    bmesh.ops.split_edges(bm,edges=seam)
    anchor=max((v for v in verts if v.is_valid),key=lambda v:s*v.co.y)
    blade={anchor}
    queue=[anchor]
    for v in queue:
        for edge in v.link_edges:
            other=edge.other_vert(v)
            if other not in blade:
                blade.add(other)
                queue.append(other)
    assert 300<len(blade)<2000,len(blade)
    uv=bm.loops.layers.uv.active
    # The original fold doubles back underneath the fin. Trim past that
    # fold instead of projecting its overlapping triangles onto the body.
    def trim_body():
        discard=[]
        for v in bm.verts:
            if v in blade or s*v.co.y<5:continue
            t,z=-v.co.x,v.co.z
            if not 25.2<t<40:continue
            mid=-7.62-.083*(t-32)
            if v.is_boundary or abs((t-32.45)/7.22)**3+abs((z-mid)/3.98)**3<1:
                discard.append(v)
        bmesh.ops.delete(bm,geom=discard,context='VERTS')
    def cap(is_fin):
        boundary=[e for e in bm.edges if e.is_boundary and e.verts[0].co.x<-20 and (e.verts[0] in blade)==is_fin]
        assert len(boundary)>20,len(boundary)
        start=boundary[0].verts[0]
        ring=[start]
        for v in ring:
            nxt=next(e.other_vert(v) for e in v.link_edges if e.is_boundary and (len(ring)<2 or e.other_vert(v)!=ring[-2]))
            if nxt==start:break
            ring.append(nxt)
        assert len(ring)==len(boundary)
        points=[Vector((-v.co.x,v.co.z)) for v in ring]
        for t in np.arange(25.45,40.4,.53):
            for z in np.arange(-12.12,-3,.46):
                pt=Vector((t,z))
                if min((pt-p).length_squared for p in points)>.09:points.append(pt)
        coords,_,tris,indices,_,_=geometry.delaunay_2d_cdt(points,[],[list(range(len(ring)))],1,1e-6)
        vs={}
        for tri in tris:
            for i in tri:
                if i in vs:continue
                assert indices[i], 'crossed rim'
                j=indices[i][0]
                t,z=coords[i]
                v=ring[j] if j<len(ring) else bm.verts.new((-t,s*offset(Vector((-t,0,z))),z))
                if is_fin:blade.add(v)
                elif j>=len(ring):v.co.y=s*flank(t,z)
                vs[i]=v
            f=bm.faces.new([vs[i] for i in tri])
            for l in f.loops:
                t,z=-l.vert.co.x,l.vert.co.z
                if is_fin:
                    # Reuse the rays from the front of the fin on its underside.
                    u=.247-.009*(t-32)
                    w=.843+.0048*(z+7.4)
                else:
                    # Project the adjacent continuous patch of scales behind the fin.
                    u,w=flank_uv(t,z)
                l[uv].uv=(u,w)
        if not is_fin:
            blend=bm.verts.layers.float['ScaleBlend']
            for v in vs.values():v[blend]=1
            # Match the surrounding curvature at the join.
            interior=list(set(vs.values())-set(ring))
            for _ in range(5):
                bmesh.ops.smooth_vert(bm,verts=interior,factor=.55,
                                      use_axis_x=False,use_axis_y=True,use_axis_z=False)
            # Preserve the anchor, but remove ridges left by the original
            # socket on the belly and along the back of the fold.
            edge_band=set(ring)
            for _ in range(2):
                edge_band.update({e.other_vert(v) for v in edge_band for e in v.link_edges})
            for v in edge_band:
                t,z=-v.co.x,v.co.z
                if t<25.8 or z<-12.9 or z>-2:continue
                strength=min(1,(t-25.8)/2.4,(z+12.9)/1.3,(-z-2)/1.8)
                v.co.y+=.8*strength*(s*flank(t,z)-v.co.y)
        print('CAP',s,is_fin,len(ring),len(tris))
    cap(True)
    trim_body()
    cap(False)
    for v in blade:
        v[part]=1
        t,z=-v.co.x,v.co.z
        base=flank(t,z)
        clearance=.55*min(1,max(0,(t-26.6)/4.5))
        v.co.y=s*(base+.49*(s*v.co.y-base)-.41*max(0,1-(t-25.3)/2.3)+clearance)

def mouth_lining(bm,border,ends,inners,part,lip_center,lip_slope):
    # Recess a strip behind each lip. The two dental bands move with
    # their respective jaws, with a flexible surface behind them.
    rng=np.random.default_rng(347)
    rows={}
    bands={-1:[],1:[]}
    for e in border:
        c=e.link_faces[0].calc_center_median()
        sign=1 if c.z>lip_center+lip_slope*c.x else -1
        for v in e.verts:
            if v in rows:continue
            if v in ends:
                rows[v]=[v]*4
                continue
            p=v.co
            inner=inners[tuple(p)]
            row=[v]
            for r in (.069,.182):
                q=p.lerp(inner.co,r)
                q.z=lip_center+lip_slope*q.x+sign*.235*min(1,(9+p.x)*.72)
                seat=bm.verts.new(q)
                seat[part]=2 if sign>0 else 3
                row.append(seat)
            rows[v]=row+[inner]
        a,b=e.verts
        for j in range(3):
            face=[rows[a][j],rows[b][j],rows[b][j+1],rows[a][j+1]]
            bm.faces.new(list(dict.fromkeys(face))).material_index=3
        if a not in ends and b not in ends:
            bands[sign].append((rows[a],rows[b]))
    for sign,edges in bands.items():
        # Follow the curved rim at uniform intervals, independent of mesh density.
        edges.sort(key=lambda ab:sum(r[0].co.y for r in ab))
        count=0
        for row in range(2):
            gap=.08*row
            k=.21+row*.48
            for a,b in edges:
                if a[0].co.y>b[0].co.y:a,b=b,a
                p=a[1].co.lerp(a[2].co,k)
                q=b[1].co.lerp(b[2].co,k)
                length=(q-p).length
                while gap<length:
                    center=p.lerp(q,gap/length)
                    gap+=rng.uniform(.143,.182)
                    if center.x < -6.4: continue
                    height=rng.uniform(.155,.222)*(1-.14*row)
                    radius=rng.uniform(.036,.054)
                    axis=Vector((-.24,-center.y*.028,-sign))
                    base=center-Vector((0,0,-sign*.057))
                    tip=center+axis*height
                    ring=[bm.verts.new(base+Vector((dx,dy,0))*radius)
                          for dx,dy in ((1,0),(0,1),(-1,0),(0,-1))]
                    point=bm.verts.new(tip)
                    for v in ring+[point]:v[part]=4 if sign>0 else 5
                    for j in range(4):
                        bm.faces.new([ring[j-1],ring[j],point]).material_index=3
                    bm.faces.new(ring).material_index=3
                    count+=1
                gap-=length
        print('DENTITION',sign,count)
        assert 130<count<260
