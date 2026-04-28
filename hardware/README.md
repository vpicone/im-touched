# Hardware — printable parts

Source: [icosahedron-sphere.scad](icosahedron-sphere.scad). Open in OpenSCAD,
set the `part` variable at the top, and export the corresponding STL.

| File                              | Source `part`  | What it is |
|-----------------------------------|----------------|------------|
| `icosahedron-sphere.stl`          | `sphere`       | Central hub: 50 mm sphere with 12 radial holes pointing at icosahedron vertices, plus a 13th hole at -Y for the long mounting stem. |
| `icosahedron-long-stem.stl`       | `long_stem`    | 232 mm chamfered rod that links hub to base. Both ends press-fit. |
| `icosahedron-base.stl`            | `base`         | Quarter-elliptical pedestal that holds the long stem upright on a tabletop. Prints without supports. |
| `icosahedron-sphere-plus-rod.stl` | (older)        | Earlier monolithic sphere+rod combo, superseded by the split parts above. Keep for reference / delete once you're sure you don't want it. |

The 12 screen stems print individually; render with `part = "stem"`.

## Tunables

All printer-friendly knobs are at the top of the .scad — sphere diameter,
stem fit clearance, hole depth, base proportions, etc. The current defaults
target a 50 mm hub with 10 mm stems on a 256³ mm bed.
