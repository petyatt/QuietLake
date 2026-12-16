"""Run python Tools/PrepareCampGround.py before the editor's ApplyCampBank.py.

Read Content/Maps/LakeGround.bin and stage the proposed QLG1 grid under Saved.
Only the original dry bank can be reshaped. An already finished bank passes
through unchanged, including any subsequent work elsewhere on the level.
"""
from hashlib import sha256
from math import cos, hypot, radians, sin
from pathlib import Path
from struct import Struct
import sys


ROOT = Path(__file__).resolve().parents[1]
HEADER = Struct('<4sii5f')
WIDTH, HEIGHT = 1387, 1135
X0, Y0, STEP = -62000., -58000., 100.
Z_SCALE, Z_OFFSET, WATER = .78125, -25600., -25.
DX, DY = cos(radians(105)), sin(radians(105))

# Fingerprint only the window used for shoreline detection and sculpting.
COLS, ROWS = range(415, 466), range(660, 700)
ORIGINAL = '04a0f0075fd71923992a44f5332f212f73b227dcdffdc298ad4b898ab797cf4f'
FINISHED = '8af1bbcbc2bfd3413108f7f906440f441bc7b961aebb32a957de72ecc5308a78'


def bank_hash(grid):
    digest = sha256()
    for j in ROWS:
        start = j * WIDTH + COLS.start
        digest.update(grid[start:start + len(COLS)])
    return digest.hexdigest()


def shoreline(height):
    # Intersect local grid edges with the water plane, then take the crossing
    # closest to the Camp seed in LakeMap. All dimensions here are world cm.
    points = []
    for i in range(434, 447):
        for j in range(669, 685):
            z = height(i, j)
            for u, v in ((1, 0), (0, 1)):
                other = height(i + u, j + v)
                if (z >= 0) == (other >= 0):
                    continue
                fraction = z / (z - other)
                x = X0 + STEP * (i + u * fraction)
                y = Y0 + STEP * (j + v * fraction)
                points.append(((x + 18000) ** 2 + (y - 9700) ** 2, x, y))
    return min(points)[1:]


def smooth(a, b, x):
    t = min(1., max(0., (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def profile(x, y):
    # Inland distance, elevation above water. Ease into local pads under props.
    knots = [(-50, 2), (0, 5), (91, 13), (145, 24), (249, 36), (317, 41),
             (400, 43), (529, 63), (790, 66), (1180, 92), (1630, 109)]
    z = next((a + (b - a) * (x - u) / (v - u)
              for (u, a), (v, b) in zip(knots, knots[1:]) if x <= v), 110.)
    z += min(1., abs(y) / 680) * 1.85 * sin(y / 134 + x / 145)
    for px, py, flat, radius, level in ((644, -217, 157, 240, 65),
                                        (268, -253, 94, 148, 37),
                                        (341, 440, 88, 149, 43)):
        z += (level - z) * (1 - smooth(flat, radius, hypot(x - px, y - py)))
    return z


def prepare(source):
    expected = (b'QLG1', WIDTH, HEIGHT, X0, Y0, STEP, Z_SCALE, Z_OFFSET)
    if (sys.byteorder != 'little' or len(source) != HEADER.size + 2 * WIDTH * HEIGHT
            or HEADER.unpack_from(source) != expected):
        raise ValueError('Expected the little-endian QLG1 Lake grid')
    data = bytearray(source)
    grid = memoryview(data)[HEADER.size:].cast('H')
    current = bank_hash(grid)
    if current == FINISHED:
        return source
    if current != ORIGINAL:
        raise ValueError('Camp has other sculpt edits. Recheck them before reshaping this bank.')

    def height(i, j):
        return grid[j * WIDTH + i] * Z_SCALE + Z_OFFSET - WATER

    ax, ay = shoreline(height)
    for j in ROWS:
        for i in COLS:
            old = height(i, j)
            if old <= 0:
                continue
            u, v = X0 + STEP * i - ax, Y0 + STEP * j - ay
            x, y = u * DX + v * DY, -u * DY + v * DX
            alpha = ((1 - smooth(580, 1060, abs(y))) * (1 - smooth(935, 1490, x))
                     * smooth(-110, -46, x))
            if alpha <= 0:
                continue
            target = max(2., profile(x - 26, y + 6))
            value = round((old + (target - old) * alpha + WATER - Z_OFFSET) / Z_SCALE)
            if value * Z_SCALE + Z_OFFSET <= WATER or hypot(x, y) >= 1900:
                raise ValueError(f'Unsafe height at ({i}, {j})')
            grid[j * WIDTH + i] = value
    if bank_hash(grid) != FINISHED:
        raise ValueError('Generated bank differs from the verified Camp terrain')
    return bytes(data)


def main():
    source = (ROOT / 'Content/Maps/LakeGround.bin').read_bytes()
    target = prepare(source)
    output = ROOT / 'Saved/Camp01/Work/CampGround.bin'
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_bytes() != target:
        output.write_bytes(target)
    print('Camp already sculpted.' if target == source else 'Camp sculpt prepared.', output)


if __name__ == '__main__':
    main()
