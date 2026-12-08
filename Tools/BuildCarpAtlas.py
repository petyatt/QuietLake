"""Build the crucian atlas images from the plan written by Tools/PrepareCarpFish.py.

    "C:\\Users\\PT\\.dsh\\dsh-runtimes\\dsh-primary-runtime\\dependencies\\python\\python.exe" C:/Fish/Tools/BuildCarpAtlas.py

The plan maps every part's original UV layout into a rectangle of a 4096 atlas. The mapping is a uniform
scale plus an offset (no rotation), so the original textures can be copied into the atlas pixel by pixel:
the tangent frame is not changed, and the tangent-space normal maps stay valid. This replaces the Cycles
re-bake, which lost the texture detail of the normal maps and produced holes on the thin fins.
"""
import json
import os

import numpy as np
from PIL import Image

ROOT = 'C:/Fish'
PLAN = os.path.join(ROOT, 'Tools', 'GeneratedFish', 'Meshy', 'CrucianAtlasPlan.json')
OUT = os.path.join(ROOT, 'Tools', 'GeneratedFish', 'Meshy', 'CrucianTextures')
MARGIN = 8

plan = json.load(open(PLAN, encoding='utf-8'))
atlas = int(plan['atlas'])
assert atlas > 0

base = np.zeros((atlas, atlas, 3), np.uint8)
normal = np.zeros((atlas, atlas, 3), np.uint8)
normal[..., 0] = 128
normal[..., 1] = 128
normal[..., 2] = 255
rough = np.zeros((atlas, atlas, 3), np.uint8)
rough[...] = 200
base_mask = np.zeros((atlas, atlas), bool)
normal_mask = np.zeros((atlas, atlas), bool)
rough_mask = np.zeros((atlas, atlas), bool)


def load(path):
    if not path or not os.path.exists(path):
        return None
    image = Image.open(path).convert('RGB')
    return np.asarray(image)


def paste(part, kind, target, mask):
    """Copy one source map of the part into its atlas rectangle."""
    path = part.get(kind) or ''
    source = load(path)
    if source is None:
        return 0
    h_source, w_source = source.shape[:2]
    x, y, w, h = part['rect']       # rectangle in atlas UV pixels, y from the bottom
    scale, du, dv = part['scale'], part['du'], part['dv']

    # Destination pixels of the whole rectangle, in atlas UV space (v up like Blender/UE).
    xs = np.arange(x, x + w)
    ys = np.arange(y, y + h)
    u = (xs + 0.5) / atlas
    v = (ys + 0.5) / atlas
    uu, vv = np.meshgrid(u, v)

    src_u = (uu - du) / scale
    src_v = (vv - dv) / scale
    inside = (src_u >= 0.0) & (src_u <= 1.0) & (src_v >= 0.0) & (src_v <= 1.0)
    if not inside.any():
        print('ATLAS empty part', part['slot'], kind, path)
        return 0

    # V=0 is the bottom row of the image, PIL rows go top down.
    src_x = np.clip((src_u * w_source).astype(np.int32), 0, w_source - 1)
    src_y = np.clip((src_v * h_source).astype(np.int32), 0, h_source - 1)
    rows = h_source - 1 - src_y

    values = source[rows, src_x]
    block = target[y:y + h, x:x + w]
    block[inside] = values[inside]
    mask_block = mask[y:y + h, x:x + w]
    mask_block[inside] = True
    return int(inside.sum())


def dilate(target, mask, rounds=MARGIN):
    """Grow the islands into the empty space so mipmaps and seams do not show the background."""
    for _ in range(rounds):
        empty = ~mask
        if not empty.any():
            return
        grown = mask.copy()
        values = target.copy()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            shifted_mask = np.roll(mask, (dy, dx), axis=(0, 1))
            shifted_values = np.roll(target, (dy, dx), axis=(0, 1))
            take = empty & shifted_mask
            values[take] = shifted_values[take]
            grown |= take
        target[...] = values
        mask[...] = grown


filled = {'base': 0, 'normal': 0, 'rough': 0}
for part in plan['parts']:
    filled['base'] += paste(part, 'base', base, base_mask)
    filled['normal'] += paste(part, 'normal', normal, normal_mask)
    filled['rough'] += paste(part, 'rough', rough, rough_mask)

for kind, image, mask in (('base', base, base_mask), ('normal', normal, normal_mask), ('rough', rough, rough_mask)):
    dilate(image, mask)
    covered = 100.0 * mask.sum() / float(atlas * atlas)
    print('ATLAS %s covered %.1f%% (%d pixels)' % (kind, covered, int(mask.sum())))

files = {
    'base': os.path.join(OUT, 'Crucian-texture.png'),
    'normal': os.path.join(OUT, 'Crucian_normal.png'),
    'rough': os.path.join(OUT, 'Crucian_roughness.png'),
}
for kind, image in (('base', base), ('normal', normal), ('rough', rough)):
    # The atlas was built bottom-up; PNG rows go top down.
    Image.fromarray(np.flipud(image), 'RGB').save(files[kind], optimize=True)
    print('ATLAS saved', files[kind], filled[kind], 'pixels copied')
print('CARP_ATLAS_READY')
