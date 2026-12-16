"""Repack the Poly Haven scans in Design/WoodScans. Run after PackLogHouse.py
for the three houses. Uses NumPy and Pillow. No Blender or game assets are overwritten.
"""
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
RAW = ROOT / 'Design' / 'WoodScans'
OUT = ROOT / 'Saved' / 'ScannedWood'
SIZE = 4096
# Coordinates measured on the original 4k diffuse maps. Discard joints and edge shadows.
TRUNKS = (0, 548, 1180, 1724, 2292, 2896, 3476, 4096)
BOARDS = (160, 472, 788, 1104, 1420, 1736, 2048, 2360, 2676, 2992, 3304, 3624, 3944)


def strips(image, edges, margin, seed):
    """Keep real longitudinal grain. Blend across rows only, including the wrap."""
    result = np.empty_like(image)
    rng = np.random.default_rng(seed)
    starts = np.linspace(0, SIZE, len(edges), dtype=int)
    fade = 48
    weight = np.linspace(0, 1, fade, dtype='f')[:, None, None]
    weight = weight**2 * (3 - 2*weight)
    for i, j in enumerate(rng.permutation(len(edges)-1)):
        lo, hi = starts[i:i+2]
        part = Image.fromarray(image[edges[j]+margin:edges[j+1]-margin])
        part = part.resize((SIZE, hi-lo+fade), Image.Resampling.BICUBIC)
        part = np.roll(np.asarray(part), rng.integers(SIZE), axis=1)
        if i == 0:
            first = part[:fade]
        else:
            result[lo:lo+fade] = result[lo:lo+fade]*(1-weight) + part[:fade]*weight
        if hi == SIZE:
            result[lo+fade:] = part[fade:-fade]
            result[:fade] = part[-fade:]*(1-weight) + first*weight
        else:
            result[lo+fade:hi+fade] = part[fade:]
    return result


def read(name, channel):
    data = Image.open(RAW / f'4k_{name}_{channel}.jpg').convert('RGB')
    assert data.size == (SIZE, SIZE)
    if name == 'weathered_brown_planks':
        return np.asarray(data)
    pixels = np.array(data.transpose(Image.Transpose.ROTATE_90))
    if channel == 'nor_gl':
        pixels[:, :, :2] = np.stack((255-pixels[:, :, 1], pixels[:, :, 0]), axis=2)
    return pixels


def maps(channel):
    # Share registration across colour, roughness and tangent normal maps.
    trunk = strips(read('wood_trunk_wall', channel), TRUNKS, 84, 72)
    board = strips(read('weathered_brown_planks', channel), BOARDS, 38, 97)
    rough = read('rough_wood', channel)
    # Use the fine cracks of the smaller scan at a higher tile frequency.
    grain = np.asarray(Image.fromarray(rough).resize((SIZE//3+1, SIZE//2), Image.Resampling.LANCZOS))
    grain = np.tile(grain, (2,3,1))
    grain = np.asarray(Image.fromarray(grain).resize((SIZE,SIZE)))
    # Set a different balance of silvery exposed fibres and warm timber per set.
    for style, (base, detail, mix, tint) in enumerate((
        (trunk, grain, .41, (106,82,62)),
        (rough, trunk, .36, (109,90,72)),
        (board, grain, .40, (98,76,59)),
        (board, rough, .31, (103,89,74)),
    ), 1):
        result = np.empty_like(base)
        if channel == 'Diffuse':
            mean = base.mean((0,1), dtype=np.float64).astype('f')
            secondary = detail.mean((0,1), dtype=np.float64).astype('f')
        for y in range(0, SIZE, 128):
            idx = slice(y, y+128)
            a, b = base[idx].astype('f'), detail[idx].astype('f')
            if channel == 'Diffuse':
                pixels = tint + (a-mean)*(1.85 if base is trunk else 1.06) + (b-secondary)*mix*1.45
            elif channel == 'Rough':
                pixels = np.clip(a*(1-mix)+b*mix+12, 132, 241)
            else:
                xy = (a[:,:,:2]-127.5)*(.88 if base is trunk else 1.12) + (b[:,:,:2]-127.5)*mix
                xy[:,:,1] *= -1  # GL to DirectX
                xy *= np.minimum(1, 121/np.maximum(1,np.linalg.norm(xy, axis=2, keepdims=True)))
                pixels = np.dstack((xy, np.sqrt(127.5**2-(xy**2).sum(2)))) + 127.5
            result[idx] = np.clip(pixels+.5,0,255).astype('uint8')
        yield style, Image.fromarray(result)


def main():
    folders = [OUT / f'House{i:02}' for i in range(1,4)]
    for folder in folders:
        folder.mkdir(parents=True, exist_ok=True)
        assert (ROOT/'Saved'/folder.name/'Cladding_N.png').exists(), 'Run PackLogHouse.py first'
    colours = {}
    for channel in ('Diffuse','Rough','nor_gl'):
        for style, tile in maps(channel):
            if channel == 'Diffuse':
                colours[style] = tile
                continue
            if channel == 'Rough':
                colours[style].putalpha(tile.getchannel('R'))
                tile = colours.pop(style)
            suffix = 'N' if channel == 'nor_gl' else 'Surface'
            if style <= 3:
                tile.save(folders[style-1]/f'Logs_{suffix}.png', compress_level=1)
            else:
                # Only the first quadrant is bare timber. Preserve paint, stone and roof.
                tile = tile.resize((2016,2016), Image.Resampling.LANCZOS)
                tile = Image.fromarray(np.pad(np.asarray(tile),((16,16),(16,16),(0,0)), mode='wrap'))
                for folder in folders:
                    filename = f'Cladding_{suffix}.png'
                    atlas = Image.open(ROOT/'Saved'/folder.name/filename)
                    atlas.paste(tile,(0,0))
                    atlas.save(folder/filename, compress_level=1)
            print('Packed', style, suffix, flush=True)


if __name__ == '__main__':
    main()
