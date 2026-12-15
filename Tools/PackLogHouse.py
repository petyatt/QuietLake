"""Build the game's albedo/roughness and tangent XY streams from metric PBR tiles.
Run after BakeLogHouseWindow.py with numpy and Pillow. No Blender source is changed.
"""
from pathlib import Path
import numpy as np
import sys
from PIL import Image
root=Path(__file__).resolve().parents[1]
house=sys.argv[1] if len(sys.argv)>1 else 'House01'
assert house in ('House01','House02','House03')
src=root/'Design'/(house+'_Blender')/'Textures'
out=root/'Saved'/house
roof='Slate' if house=='House01' else 'Zinc'
def plane(k,t,n):
    im=Image.open(src/(k+'_'+t+'.png'))
    if im.width!=n:im=im.resize((n,n),Image.Resampling.LANCZOS)
    return np.asarray(im)
for label,keys,size in [('Logs',['Pine'],4096),('Cladding',['Timber','Paint',roof,'Granite'],4096),
                        ('Detail',['Rings','Ochre','Brick','Pane'],2048)]:
    color=Image.new('RGBA',(size,size))
    normal=Image.new('RGB',(size,size))
    edge=size if len(keys)==1 else size//2
    pad=0 if edge==size else 16
    n=edge-pad*2
    for j,k in enumerate(keys):
        if k=='Pane':
            a=np.asarray(Image.open(out/'Pane.png').convert('RGB').resize((n,n)),dtype='f')
            a=np.uint8(np.clip(a*.71+[24,29,31],0,255))
            r=np.full((n,n),51,np.uint8)
            b=np.full((n,n,3),128,np.uint8)
        else:
            a=plane(k,'BaseColor',n)
            shared='Paint' if k=='Ochre' else k
            r=plane(shared,'Roughness',n)
            if k=='Zinc':
                extra=21 if house=='House03' else 45
                r=np.minimum(r.astype('uint16')+extra,255).astype('uint8')
            b=plane(shared,'Normal',n).copy()
            b[:,:,1]=255-b[:,:,1] # OpenGL to DirectX
        p=((j%2)*edge,(j//2)*edge)
        for target,data in [(color,np.dstack((a,r))),(normal,b)]:
            target.paste(Image.fromarray(np.pad(data,((pad,pad),(pad,pad),(0,0)),mode='wrap')),p)
    color.save(out/(label+'_Surface.png'),compress_level=1)
    normal.save(out/(label+'_N.png'),compress_level=1)
    print(label,size,flush=True)
