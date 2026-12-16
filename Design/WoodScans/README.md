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
The shop and yard meshes retain their original materials. Subsequent imports of
individual houses pick up existing scanned materials automatically.
