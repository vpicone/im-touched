# Hardware — printable parts

Source: [icosahedron-sphere.scad](icosahedron-sphere.scad). Open in OpenSCAD,
set the `part` variable at the top, and export the corresponding STL.

| File                          | Source `part`  | What it is |
|-------------------------------|----------------|------------|
| `icosahedron-sphere.stl`      | `sphere`       | Central hub: 50 mm sphere with 12 radial holes pointing at icosahedron vertices, plus a 13th hole at -Y for the long mounting stem. |
| `icosahedron-long-stem.stl`   | `long_stem`    | 232 mm chamfered rod that links hub to base. Both ends press-fit. |
| `icosahedron-base.stl`        | `base`         | Quarter-elliptical pedestal that holds the long stem upright on a tabletop. Prints without supports. |
| `icosahedron-base.3mf`        | (slicer)       | Bambu/Prusa slicer project for `icosahedron-base.stl`. |

Superseded versions live in [archive/](archive/) (kept for reference).

The 12 screen stems print individually; render with `part = "stem"`.

## Tunables

All printer-friendly knobs are at the top of the .scad — sphere diameter,
stem fit clearance, hole depth, base proportions, etc. The current defaults
target a 50 mm hub with 10 mm stems on a 256³ mm bed.

## ES3C28P controller enclosure

Source: [es3c28p-enclosure.scad](es3c28p-enclosure.scad). Snap-fit YAPP_Box
case for the LCDWIKI ES3C28P 2.8" ESP32-S3 module + a 42 × 25.5 × 11.2 mm
Li-Po (mounted under the PCB on tall standoffs) + a panel-mount toggle
on the back wall (opposite USB-C).

| File                            | Source `part`  | What it is |
|---------------------------------|----------------|------------|
| `es3c28p-enclosure-case.stl`    | `case`         | Snap-fit base + lid shell pair for the ES3C28P module. |
| `es3c28p-enclosure-port.stl`    | `port`         | Stem-port pedestal that glues into the indent on the case bottom. |
| `es3c28p-enclosure-case.3mf`    | (slicer)       | Bambu/Prusa slicer project for the case. |

Setup:

1. `git clone https://github.com/mrWheel/YAPP_Box`
2. Copy `YAPP_Box/YAPPgenerator_v3.scad` next to `es3c28p-enclosure.scad`
   (or add the YAPP_Box dir to `OPENSCADPATH`).
3. Open `es3c28p-enclosure.scad` in OpenSCAD. Set the `part` variable at
   the top to `"case"` (both shells), `"base"`, `"lid"`, or `"port"` and
   F6 → Export STL for each.

All dimensions are at the top of the .scad. The board's 11.12 mm vs
17.28 mm screen-to-PCB-edge margins are an educated guess about which
side the USB-C is on — check your physical board and flip `lcdFromBack`
if the screen renders the wrong way round.

Stem port: rendered from the same file via `part = "port"` — a small
pedestal (25 mm foot, 18 mm tall) that mirrors the `base()` geometry
from [icosahedron-sphere.scad](icosahedron-sphere.scad) and receives a
10 mm stem on top. The case bottom has a matching Ø25.4 × 1.2 mm
circular pocket centered on the screen; the port foot drops physically
into the pocket and is fully constrained in XY before any glue is
applied. Glue with CA or epoxy under the foot — the indent's wall and
floor align it during cure so the stem ends up concentric with the
LCD. Print the port foot-down (no supports needed).

Switch: Ø6.2 mm panel hole centered on the back wall (opposite USB-C) for
a sub-mini SPDT toggle with an M6 threaded bushing (e.g. MTS-102 / NKK
M2012). Plenty of margin over the spec's 560 mA peak draw. Bump
`switchHoleD` to 6.5 if you use a 1/4-40 toggle (C&K 7101). Wire it
inline with the battery (+) lead — see conversation notes for the SPDT
three-lug wiring.
