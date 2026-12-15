"""Package the finished house and test all entries."""
import zipfile
from pathlib import Path
from struct import unpack
d=Path(__file__).resolve().parent
out=d.parent/'House02_4K.zip'
shots=[d/'Views'/(name+'.png') for name in ['Main','Front','Back','Porch','Window','Roof']]
maps=list(sorted((d/'Textures').glob('*.png')))
assert len(maps)==23
for image in maps+shots:
    with image.open('rb') as f:
        header=f.read(24)
    assert header[:8]==b'\x89PNG\r\n\x1a\n'
    size=unpack('>II',header[16:24])
    assert size==((4096,4096) if image in maps else (3072,2112) if image==shots[0] else (2400,1650))
paths=[d/'House02.blend',d/'README.md',d/'References'/'01-Veranda.png']+maps+shots+sorted(d.glob('*.py'))
with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_STORED) as z:
    for p in paths:z.write(p,arcname=p.relative_to(d).as_posix())
with zipfile.ZipFile(out) as z:
    assert len(z.infolist())==len(paths) and z.testzip() is None
    print('Verified',out,len(paths),'files',out.stat().st_size,'bytes')
