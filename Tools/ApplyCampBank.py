"""Run in a fresh, rendering UE editor with /Game/Maps/Lake -ExecutePythonScript=.../Tools/ApplyCampBank.py.

Saved/Camp01/Work/CampGround.bin is a candidate QLG1 grid with only dry Camp
vertices changed. The editor checks the actual Landscape against both binaries.
This never runs the PCG generators and never replaces an actor.
"""
from math import cos, sin, radians
from pathlib import Path
import struct

import unreal as u


MAP = '/Game/Maps/Lake'
GROUND = Path(u.Paths.project_content_dir(), 'Maps/LakeGround.bin').resolve()
PATCH = Path(u.Paths.project_saved_dir(), 'Camp01/Work/CampGround.bin').resolve()
HEADER = struct.Struct('<4sii5f')
# The updated landing in world cm. X runs inland, Y right as seen from the lake.
AX, AY = -18000., 9750.
DX, DY = cos(radians(105)), sin(radians(105))


def adjust_plants(original, target):
    _, width, _, x0, y0, step, zscale, zoffset = HEADER.unpack_from(original)
    before = memoryview(original)[HEADER.size:].cast('H')
    after = memoryview(target)[HEADER.size:].cast('H')

    def elevation(grid, px, py):
        a, b = (px - x0) / step, (py - y0) / step
        i, j = int(a), int(b)
        p, q = a - i, b - j
        k = j * width + i
        low = grid[k] * (1 - p) + grid[k + 1] * p
        high = grid[k + width] * (1 - p) + grid[k + width + 1] * p
        return zoffset + zscale * (low * (1 - q) + high * q)

    actors = u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
    edits = 0
    for actor in actors:
        bank = actor.actor_has_tag('QuietLake_BankFlora')
        if not bank and not actor.actor_has_tag('QuietLake_VillageMeadow'):
            continue
        touched = False
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            name = group.get_editor_property('static_mesh').get_name()
            remove, move = [], []
            count = group.get_instance_count()
            for idx in range(count):
                transform = group.get_instance_transform(idx, world_space=True)
                p = transform.translation
                east, south = p.x - AX, p.y - AY
                if abs(east) > 2700 or abs(south) > 2700:
                    continue
                x, y = DX * east + DY * south, DX * south - DY * east
                # The new live bank owns the immediate verge, water lilies and reeds.
                # Retain meadow cover except along the worn approach and fishing pad.
                if bank and -570 <= x <= 1150 and abs(y) <= 730:
                    remove.append(idx)
                    continue
                if not bank and 0 <= x <= 1150 and (
                    abs(y - .1 * x) < (80 if x < 420 else 40)
                    or (x - 267) ** 2 + (y - 21) ** 2 < 154 ** 2
                ):
                    remove.append(idx)
                    continue
                if name.startswith('SM_Lily'):
                    continue
                dz = elevation(after, p.x, p.y) - elevation(before, p.x, p.y)
                if abs(dz) > .001:
                    transform.translation = u.Vector(p.x, p.y, p.z + dz)
                    move.append((idx, transform))
            if not (remove or move):
                continue
            if not touched:
                actor.modify()
                touched = True
            group.modify()
            # Update survivors first. Removing instances can renumber the remainder.
            for idx, transform in move:
                if not group.update_instance_transform(idx, transform, True, False, True):
                    raise RuntimeError(f'Could not move {name} instance {idx}')
            if remove and not group.remove_instances(remove):
                raise RuntimeError('Could not remove old ' + name)
            if group.get_instance_count() != count - len(remove):
                raise RuntimeError('Incorrect instance count for ' + name)
            edits += len(remove) + len(move)
            u.log(f'CAMP_BANK {actor.get_actor_label()} {name} removed={len(remove)} moved={len(move)}')
    u.log(f'CAMP_BANK affected plant instances={edits}')
    return edits


def apply():
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if not world or world.get_path_name().split('.')[0] != MAP:
        world = u.EditorLoadingAndSavingUtils.load_map(MAP)
    if not world or world.get_path_name().split('.')[0] != MAP:
        raise RuntimeError('Cannot open Lake')
    u.SystemLibrary.execute_console_command(world, 'landscape.BatchedMerge.MaxResolutionPerRenderBatch 2048')
    original, target = GROUND.read_bytes(), PATCH.read_bytes()
    lib = u.LakeLevelLibrary
    changed = lib.apply_camp_bank()
    if changed < 0:
        raise RuntimeError('CAMP_BANK landscape check failed. Map was not saved.')
    plants = adjust_plants(original, target)
    if not changed and not plants:
        u.log('CAMP_BANK already applied, no changes')
        return
    try:
        if changed:
            cells = lib.bake_ground()
            if cells * 2 + HEADER.size != len(target) or GROUND.read_bytes() != target:
                raise RuntimeError('CAMP_BANK baked grid does not match requested terrain')
        if not u.EditorLoadingAndSavingUtils.save_map(world, MAP):
            raise RuntimeError('CAMP_BANK failed to save Lake')
    except Exception:
        if changed:
            GROUND.write_bytes(original)
        raise
    u.log(f'CAMP_BANK saved and verified {changed} vertices, {plants} plant instances')


if __name__ == '__main__':
    apply()
