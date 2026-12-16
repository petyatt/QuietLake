# East lane road sample

The trial is on the Lakeside outer lane near houses 08 and 09 in `/Game/Maps/Lake`. The material fades in from Y 6000 to 7100 cm and out from 11800 to 13100 cm on that lane only. The terrain remains the collision surface.

## Scan sources

The JPEGs are the unmodified 2K maps from Poly Haven, licensed under [CC0](https://polyhaven.com/license). Filenames use the API channel keys.

| Source | Artist | Maps |
| --- | --- | --- |
| [Gravel Road](https://polyhaven.com/a/gravel_road) | Amal Kumar | Diffuse, nor_dx, Rough |
| [Dry Ground Rocks](https://polyhaven.com/a/dry_ground_rocks) | Rob Tuytel | Diffuse, nor_dx |
| [Muddy Tracks](https://polyhaven.com/a/muddy_tracks) | Amal Kumar | Diffuse, nor_dx, Displacement |

## Rebuild

Run UnrealEditor with the project and `/Engine/Maps/Entry -ExecutePythonScript=C:/Fish/Tools/CreateTrackMaterials.py -RoadScanSample`. The script imports missing scans, reuses existing texture assets and rebuilds just `/Game/Village/Lakeside/RoadScans/M_VillageRoadSample`. Reimport changed JPEGs first. The original streets continue to use `M_VillageRoad`.

The procedural strip supplies signed lateral position and half gauge in UV0, distance along the lane and blend weight in UV1, and hollow depth in vertex alpha. The material samples existing grass at the verge and centre. Wetness from `MPC_Weather` controls darkening and the extent of reflective patches in the ruts.

## In-game comparison

Launch `/Game/Maps/Lake -game -VillagePreview -VillageRoadPreview -NoScreenMessages` for dry frames. Add `-VillageRoadRain` for the matching post-rain views. The latter clears the rain at 58 seconds and captures the same cameras at 62 and 66 seconds. Look for `VillageLane[Rain].png` and `VillageRuts[Rain].png` under Saved.
