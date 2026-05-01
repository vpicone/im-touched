// ES3C28P + Li-Po enclosure (YAPP_Box v3) + matching stem port
//
// Snap-fit case for the LCDWIKI ES3C28P 2.8" ESP32-S3 display module
// with a 42 x 25.5 x 11.2 mm Li-Po battery mounted UNDER the PCB on tall
// standoffs and a sub-mini SPDT panel toggle on the back wall.  The
// case bottom has a circular indent that mates with the stem-port
// pedestal in this same file — print the port separately and glue it
// into the indent, and the case hangs off an icosahedron-sphere stem
// concentric with the screen.
//
// SETUP
//   1) git clone https://github.com/mrWheel/YAPP_Box
//   2) Drop YAPPgenerator_v3.scad next to this file (or set OPENSCADPATH).
//   3) Open in OpenSCAD: F5 to preview, F6 to render, then File > Export STL.
//
// PARTS
//   Set `part` below to choose what to render:
//     "both" → case shells + stem-port together (default; for preview)
//     "case" → just the YAPP case shells
//     "port" → just the stem-port pedestal
//   To export the case shells one at a time, set printBaseShell or
//   printLidShell to false (they default to both true).
//
// COORDINATE SYSTEM (YAPP convention)
//   X = pcbLength (BACK -> FRONT).  USB-C exits the BACK wall (case X=0);
//     the PCB is mounted with its USB-C end pointed at case X=0.
//   Y = pcbWidth  (LEFT -> RIGHT).
//   PCB origin (0,0,0) = back-left-bottom of the PCB.
//
// SWITCH
//   Sub-mini SPDT panel toggle, M6 threaded bushing (e.g. MTS-102, NKK
//   M2012).  Cutout is a single Ø6.2 mm hole on the BACK wall; the
//   switch's own nut + lock washer handle anti-rotation.  For a 1/4-40
//   toggle (C&K 7101) bump switchHoleD to 6.5.

include <YAPPgenerator_v3.scad>

// ---- What to render ----
// `part` is consumed only at the bottom-of-file dispatch (a top-level
// `if`), which is fine.  YAPP-known flags below MUST stay as literals —
// OpenSCAD's `include` evaluator can't resolve a chain like
// `printBaseShell = (part == ...)` during the YAPP setup pass.
part            = "both";   // "both" | "case" | "port"

printBaseShell  = true;
printLidShell   = true;
showSideBySide  = true;
showPCB         = false;
showOrientation = true;

// ---- ES3C28P board (mm, from spec V1.0 §3.4 / §5.1) ----
pcbLength            = 86.0;     // long axis (X)
pcbWidth             = 50.0;     // short axis (Y)
pcbThickness         = 1.6;
standoffHeight       = 13.5;     // raised so the 11.2 mm Li-Po slots in
                                 // *under* the PCB with ~2.3 mm clearance
                                 // (battery wrappers, kapton, lead bulge).
                                 // In zones without SMD components, full
                                 // 13.5 mm of vertical space is available.
                                 // In zones with 4.70 mm SMDs, only the
                                 // floor-to-8.8 mm band is free — keep
                                 // the battery out of those XY regions.
standoffDiameter     = 5.6;      // matches the 5.60 mm pad on the spec
standoffPinDiameter  = 2.7;      // M3 self-tap
standoffHoleSlack    = 0.5;

// ---- Box geometry ----
// Internal Z budget = standoffHeight (13.5) + pcbThickness (1.6) +
//                     lcdAboveBoard (4.30) + 1 mm clear above LCD
//                   = 20.4 mm.
// Battery (11.2 mm) sits inside the standoff height under the PCB.
// Seam lands at PCB top: baseWallHeight = 15.1, lidWallHeight = 5.3.
wallThickness        = 2.4;
basePlaneThickness   = 2.0;
lidPlaneThickness    = 2.0;
baseWallHeight       = 15.1;
lidWallHeight        = 5.3;
ridgeHeight          = 5.0;      // >= 1.8 * wallThickness for snap joins
ridgeSlack           = 0.35;
ridgeGap             = 0.4;
roundRadius          = 3.5;
boxType              = 5;        // chamfered top/bottom, rounded vertical

// Padding past the PCB.  Battery now lives under the PCB, so all four
// sides get the same modest padding.
paddingFront         = 3.0;
paddingBack          = 3.0;
paddingLeft          = 3.0;
paddingRight         = 3.0;

// ---- Stem port (mounts on the back of the case) ----
// Geometry mirrors base() in icosahedron-sphere.scad — quarter-elliptical
// taper, prints without supports — at a scale that fits the case.
// Stem-fit constants must match icosahedron-sphere.scad.
stem_diameter        = 10;
stem_clearance       = 0.3;
hole_depth           = 12;

port_foot_diameter   = 25;
port_foot_thickness  = 3;        // total foot height; the bottom
                                 // indentDepth (1.2 mm) sits inside the
                                 // case indent, the remaining 1.8 mm is
                                 // a visible collar above the case.
port_top_radius      = 8;
port_total_height    = 18;
port_neck_height     = 3;
port_arc_segments    = 48;

// Registration between port and case.  The port foot drops 1.2 mm into
// a circular pocket on the case bottom, with 0.2 mm radial slack.  The
// indent walls fully constrain XY position — the port is positively
// located before any glue is applied, so misalignment is impossible.
//
// Glue (CA or epoxy) sits in the gap under the foot (slack volume) and
// the bond carries vertical load.  Indent depth 1.2 mm leaves 0.8 mm of
// base plate material below the pocket — thin but supported on all
// sides by the surrounding base.
//
// Indent radius and depth are inlined as literals in cutoutsBase below
// (radius = port_foot_diameter/2 + 0.20 = 12.70; depth = 1.20).

// ===================================================================
// PCB stand-offs at the four mount holes
// 4x M3 holes (ø3.20 / ø5.60 pad), 42 (Y) x 78 (X) spacing,
// inset 4 mm from each PCB edge.
// ===================================================================
pcbStands = [
    [ 4.0,  4.0, yappBoth, yappPin],
    [82.0,  4.0, yappBoth, yappPin],
    [ 4.0, 46.0, yappBoth, yappPin],
    [82.0, 46.0, yappBoth, yappPin],
];

// ===================================================================
// Cutouts
// ===================================================================
// LCD window in the lid.  Sized to the full LCD module (bezel/touch
// panel = 69.20 along PCB long axis x 50 along PCB short axis = full
// PCB width) so the entire screen face is visible.
//
// YAPP cutout slots: [fromBack, fromLeft, X-span, Y-span, radius, shape].
// X-span (cutOut[2]) runs along pcbLength; Y-span (cutOut[3]) along pcbWidth.
cutoutsLid = [
    [8.40, 0.0, 69.20, 50.0, 0, yappRectangle],
];

// Power toggle on the FRONT face — opposite USB-C.
//   Y position: pcbWidth/2 = 25 (centered on the wall horizontally)
//   Z position: -7.8 — cutout spans Z=-10.9 to Z=-4.7, sits well below
//   the PCB (PCB bottom at Z=0) so the bushing/nut clear PCB thickness
//   and the toggle body lives entirely in the base wall.
cutoutsFront = [
    [25.0, -7.8, 6.2, 6.2, 3.1, yappCircle, 0, 0,
     yappCenter, yappCoordPCB],
];

cutoutsRight = [];

// Stem-port registration pocket on the BASE (case bottom), centered on
// the PCB / screen at PCB X=43, Y=25.
// Radius 12.70 = 25 mm port foot diameter / 2 + 0.20 mm radial slack.
// Depth 1.20 mm = port foot embeds 1.2 mm into the case.
cutoutsBase = [
    [43.0, 25.0, 0, 0, 12.70, yappCircle,
     1.20, 0, yappCenter, yappCoordPCB],
];

// USB-C on the BACK face.  Connector is bottom-mounted on the PCB —
// body extends *below* PCB bottom (Z=0 in yappCoordPCB).
cutoutsBack = [
    [25.0, -2.0, 11, 8.0, 0, yappRectangle, 0, 0,
     yappCenter, yappCoordPCB],
];

// Snap joins along the long walls — symmetric pair.
snapJoins = [
    [pcbLength * 0.30, 8, yappLeft,  yappCenter, yappSymmetric],
    [pcbLength * 0.30, 8, yappRight, yappCenter, yappSymmetric],
];

// ===================================================================
// Battery pocket (drawn via hookBaseInside) — UNDER the PCB
// ===================================================================
// Position is centered Y, biased toward the BACK end of the case (X=0).
// **Verify against your physical board before printing** — if any
// underside SMD intrudes into the 42 x 25.5 mm footprint below, shift
// batteryFromBack, or switch back to the side-bay layout.
//
// Pocket walls are deliberately short (5 mm) so they sit well below the
// 7.30 mm SMD-clearance band even if the footprint clips a component
// zone.

batteryW         = 25.5;   // along Y
batteryL         = 42.0;   // along X
batteryD         = 11.2;   // along Z
batterySlack     = 1.0;
batteryWallT     = 1.6;
batteryWallH     = 5.0;    // pocket wall height (< SMD clearance)
batteryFromBack  = 8.0;    // X offset of battery's BACK edge from PCB X=0;
                           //   leaves 8.0 - 6.8 = 1.2 mm clear of the
                           //   back standoff pads.

module hookBaseInside()
{
    // hookBaseInside coords: Z=0 sits on the inside floor.
    pcbX0     = wallThickness + paddingBack;       // 5.4
    pcbY0     = wallThickness + paddingLeft;       // 5.4

    // Battery footprint in box coords (centered Y, offset X).
    bxa = pcbX0 + batteryFromBack;
    bxb = bxa + batteryL;
    bya = pcbY0 + (pcbWidth - batteryW) / 2;
    byb = bya + batteryW;

    // Four walls forming an open-top pocket.
    translate([bxa - batteryWallT, bya - batteryWallT, 0])
        cube([batteryWallT, batteryW + 2*batteryWallT, batteryWallH]);
    translate([bxb, bya - batteryWallT, 0])
        cube([batteryWallT, batteryW + 2*batteryWallT, batteryWallH]);
    translate([bxa, bya - batteryWallT, 0])
        cube([batteryL, batteryWallT, batteryWallH]);
    translate([bxa, byb, 0])
        cube([batteryL, batteryWallT, batteryWallH]);
}

// ===================================================================
// Stem port module — separate STL, glues into the indent on the case
// ===================================================================
// Print FOOT-DOWN on the build plate, no supports needed (each layer is
// the same width as or narrower than the layer below).  The bottom face
// of the foot rests on the indent floor; the cylindrical wall of the
// foot mates with the indent wall and sets XY alignment.
module port()
{
    R_base    = port_foot_diameter / 2;
    h_flat    = port_foot_thickness;
    r_top     = port_top_radius;
    h_total   = port_total_height;
    h_neck    = port_neck_height;
    h_arc_top = h_total - h_neck;
    a         = R_base - r_top;
    b         = h_arc_top - h_flat;
    hole_r    = (stem_diameter + stem_clearance) / 2;

    arc_pts = [for (i = [0 : port_arc_segments])
        let (t = (i / port_arc_segments) * 90)
        [R_base - a * sin(t), h_arc_top - b * cos(t)]];

    profile = concat(
        [[0, 0], [R_base, 0], [R_base, h_flat]],   // foot
        arc_pts,                                    // tapered side
        [[r_top, h_total]],                         // top of neck
        [[0, h_total]]                              // top center
    );

    difference() {
        rotate_extrude($fn = 96) polygon(profile);
        // Stem socket — bored down from the top
        translate([0, 0, h_total - hole_depth])
            cylinder(h = hole_depth + 0.5, r = hole_r, $fn = 48);
    }
}

// ---- Dispatch ----
// Render the case shells and/or the port piece based on `part`.
// In "both" mode, the port sits below the case (negative Y) so the
// two don't overlap in the preview.
if (part == "case" || part == "both") YAPPgenerate();
if (part == "port" || part == "both") translate([30, -25, 0]) port();
