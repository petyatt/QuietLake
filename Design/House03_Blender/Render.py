import bpy, sys, pathlib
s=bpy.context.scene
D=pathlib.Path(bpy.data.filepath).parent
p=bpy.context.preferences.addons['cycles'].preferences
p.compute_device_type='OPTIX'
p.refresh_devices()
for d in p.devices:d.use=d.type=='OPTIX'
s.cycles.device='GPU'
args=sys.argv[sys.argv.index('--')+1:]
s.render.use_persistent_data=True
for name in args:
    if name=='preview':continue
    index=['Main','Front','Back','Window','Porch','Roof'].index(name)+1
    s.camera=next(c for c in s.objects if c.type=='CAMERA' and c.name.startswith('%02d'%index))
    small='preview' in args
    s.render.resolution_x=1440 if small else (3072 if index==1 else 2400)
    s.render.resolution_y=int(s.render.resolution_x*11/16)
    s.cycles.samples=9 if small else 40
    s.render.filepath=str(D/'Views'/((('Proof_' if small else '')+name)+'.png'))
    print('start',name,flush=True)
    bpy.ops.render.render(write_still=True)
