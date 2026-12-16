# Village timber

4K CC0 source maps from [Poly Haven](https://polyhaven.com/license), downloaded for Quiet Lake.
The three maps in each set are Diffuse, Rough and nor_gl.

* [Wood Trunk Wall](https://polyhaven.com/a/wood_trunk_wall) by Amal Kumar
* [Rough Wood](https://polyhaven.com/a/rough_wood) by Rob Tuytel
* [Weathered Brown Planks](https://polyhaven.com/a/weathered_brown_planks) photographed by Dimitrios Savva and processed by Rico Cilliers

To rebuild, first follow Tools/VillageAssets.md for the three base houses through
PackLogHouse.py. The cladding atlases from Saved/House01, House02 and House03
are required for the untouched paint, stone and roof quadrants. Run
`python Tools/PackScannedWood.py` with NumPy and Pillow. Then use a dedicated
Unreal Editor process on /Engine/Maps/Entry with
`-ExecutePythonScript=C:/Fish/Tools/ImportLogHouse.py -ScannedWood -RenderOffscreen -unattended`.
The editor exits at the end. Expect 14 SCANNED_HOUSE messages and LOG_HOUSE_READY.

The importer assigns new Logs and Cladding materials to SM_LogHouse01 through
SM_LogHouse14, keeping the original detail slots, UVs, LODs and collision.
The shop retains its original materials. Subsequent imports of individual houses
and the six yard meshes pick up existing scanned materials automatically.

## Fences and outbuildings

After building the house scans, run a dedicated editor on /Engine/Maps/Entry with
`-ExecutePythonScript=C:/Fish/Tools/ApplyYardScans.py -RenderOffscreen -unattended`.
Expect YARD_SCANS_READY. Repeat this after rebuilding the legacy materials with
ImportVillageAssets.py. The six yard meshes use the timber atlas, and the cut logs
combine scanned fibres with the original ring pattern. The four older sheds and
the two shop fence meshes retain their original UVs and receive an additional
layer of scanned wood in instance space. LakeTimberFences.cpp selects the two
weathered scans for the other fences. No separate scan textures are required.

Use `-game -VillagePreview -YardWoodPreview` on Lake for the review shots.
`-TimberFencePreview` and `-VillageLawnPreview` each run their own collision checks
when combined with `-game -VillagePreview`.
