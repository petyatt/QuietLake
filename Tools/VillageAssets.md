# Village surfaces

The Unreal assets are ready to use. Before opening a Blender scene from a
fresh checkout, run `python Surfaces.py` in its `Design/House0N_Blender`
directory with NumPy and Pillow installed. This recreates the 23 external
4K maps in `Textures`. Run `Render.py` in Blender with
`-- Main Front Back Window Porch Roof` to regenerate the views for `Pack.py`.

## First plot • LogHouse01

Run `LogHouse.cmd` to walk from the gate. `LogHouse.cmd shots` saves
`Saved/LogHouse_*.png` and exits. The normal game still starts by the lake.
Only plot zero uses `SM_LogHouse01`. The other House01 lot keeps its original stairs.

The source is `Design/House01_Blender/House01.blend` with its adjacent Textures folder.
The exterior is static. Its origin is under the ridge and the front is +Y in Unreal.
The door, timber details and stairs are geometry. The lace behind the window frames
is baked from the same scene. Twelve convex hulls handle player collision.

1. Open the source in Blender 5.2 in background mode and run
   `--python Tools/BakeLogHouseWindow.py`. Run a fresh background instance on the
   same file with `--python Tools/PrepareLogHouse.py`. Both write to `Saved/House01`.
2. Run `python Tools/PackLogHouse.py` with NumPy and Pillow. Each section samples
   a BC7 colour/roughness texture and a BC5 normal texture. The log and cladding
   pairs are 4096 square, the small detail pair is 2048 square. UV0 uses metre
   tiling, UV1 and UV2 carry tint and tile choice. Do not generate lightmap UVs.
3. In the full editor on the Entry map run `-ExecutePythonScript=C:/Fish/Tools/ImportLogHouse.py`
   with `-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False`.
   Use `-HouseMeshOnly` when the materials are already imported and unchanged.
   Verify the `LOG_HOUSE_READY` message and run `QuietLake.World.LogHouse01`.

## Second plot • LogHouse02

`Veranda.cmd` starts at the second gate. `Veranda.cmd shots` captures the house
to `Saved/Veranda_*.png` and traces all three steps. Only the second lot changes.
The House02 on the other street still uses the original mesh and side entrance.

Follow the first plot workflow with `Design/House02_Blender/House02.blend`.
Blender selects the house from the scene filename. Use
`python Tools/PackLogHouse.py House02` and pass `-VerandaHouse` to the editor
when running ImportLogHouse.py. Check the import log and `QuietLake.World.LogHouse02`.
The FBX origin is at the centre of the combined foundation. Its offset from
the ridge is 108 cm. The lowest stair is 401.5 cm forward and 320.7 cm
right of the centre before scaling. Keep these dimensions in sync with LakeMap.
After a path or footprint change, build the editor first and add
`-RefreshVillageLawn` to the import command to update the ground coverage mask.

## Back lane • LogHouse03

`HipHouse.cmd` starts at the gate on the back lane (plot index 10).
`HipHouse.cmd shots` writes `Saved/HipHouse_*.png` and checks two steps and
the landing. The original House03 wood material preview remains on plot index 2.

Run both Blender export scripts on `Design/House03_Blender/House03.blend`,
then `python Tools/PackLogHouse.py House03`. Select `-HipHouse` when running
ImportLogHouse.py, with `-RefreshVillageLawn` after changing the path or lot.
Verify `QuietLake.World.LogHouse03`. The lowest step is 449.4 cm forward and
244 cm left of the origin before scaling.

## Other village assets

Run the scripts with Blender 5.2 and Unreal Editor 5.8 Python respectively.
Set `QUIETLAKE_VILLAGE_SOURCE` to the original Meshy FBX ZIP directory and optionally
set `QUIETLAKE_VILLAGE_ONLY` to comma-separated asset names.

1. `PrepareVillageAssets.py` prepares geometry, then calls `RebakeVillageAssets.py`
   to project the original albedo, tangent normal and roughness onto the final UVs.
2. `ImportVillageAssets.py` imports each FBX together with its matching maps,
   builds three LODs and configures materials and collision.

Prepared sets live in `Saved/VillageAssets`; staging and source comparisons live in
`Saved/VillageRebaked`. A set is ready only after `completed.json` is written.
`surface_pending` blocks importing a partially published set. Standalone rebaking
does not publish: use `publish_rebaked(name)` or import the staging directory with
`QUIETLAKE_VILLAGE_PREPARED`.

Do not reuse the original maps directly after decimating geometry: the surface
can stay geometrically accurate while UV interpolation visibly distorts wood.
Rebaking checks that UVs fit the texture tile, have usable area and produce a
nonempty albedo. Dense plants use smaller scaled UV gutters if fractional packing
fails. New UVs and tangent normals must always be imported together.

Base colour uses sRGB/BC7; normal maps use normal compression and invert green
for Unreal's tangent convention; roughness uses linear grayscale. Buildings use
4K colour/normal maps. LOD screen sizes are `1`, `0.12`, `0.042`.

For close visual checks run the game with `-VillagePreview -VillageTexturePreview`.
It writes fixed fence, shed, house and roof screenshots to `Saved`. Repeat with
`-ExecCmds="r.ForceLOD 1"` to inspect the first reduced LOD.
