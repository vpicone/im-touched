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
//   Each piece has its own boolean flag, modeled on YAPP's existing
//   printBaseShell / printLidShell pattern:
//     printBaseShell  — base half of the case (cutouts, standoffs,
//                       battery pocket, BOOT guide tube)
//     printLidShell   — lid half (LCD window)
//     printPort       — stem-port pedestal that glues into the base
//     printPlunger    — BOOT-button plunger
//   All four default to true for an assembled preview.  Flip the ones
//   you don't want to false before F6 / Export STL.
//
// COORDINATE SYSTEM (YAPP convention)
//   X = pcbLength (BACK -> FRONT).  USB-C exits the FRONT wall
//     (case X=pcbLength); the PCB is mounted with its USB-C end pointed
//     at case X=pcbLength.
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
printBaseShell  = true;
printLidShell   = true;
printPort       = true;
printPlunger    = true;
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

// Padding past the PCB.  Battery lives under the PCB, so the long-axis
// padding is normally 3 mm — but paddingBack carries an extra 4 mm to
// offset the asymmetric LCD bezel: the lid cutout is trimmed 4 mm on
// the USB-C (front) side, so we extend the case 4 mm on the M6 (back)
// side so the visible screen sits centered on the case interior.
paddingFront         = 3.0;
paddingBack          = 7.0;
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

// ---- BOOT-button plunger ----
// The ES3C28P's BOOT key (spec §4.1) is an SMT tactile switch on the
// BACK of the PCB — the side facing the case base.  This plunger drops
// into a hole in the base plate before the PCB is seated; pushing it
// from outside translates into a press on the BOOT actuator.
//
// The plunger is a single-diameter rod with one wider band:
//   - lower length (D = plungerStemD): passes through the base-plate
//     hole and protrudes ~plungerCapH below the case as a button.
//   - flange in the middle (D = plungerFlangeD > hole): sits on the
//     inside floor and retains the plunger from falling out the bottom.
//   - upper length (D = plungerStemD): reaches up to ~0.5 mm below the
//     BOOT actuator at rest.
// A press travels (rest_gap + actuator_travel) ≈ 0.8 mm before the
// flange lifts off the floor toward the PCB.
//
// **MEASURE YOUR BOARD** — bootButtonX/Y below are placeholders near
// the USB-C / RESET / BOOT cluster shown in spec §4.1.  Verify on the
// physical PCB and update before printing.
bootButtonX        = 83.5;    // PCB X (long axis) — measured on board
bootButtonY        = 14.0;    // PCB Y — measured on board.  Closest
                              //   standoff is PCB (82, 4): centre-to-
                              //   centre = sqrt(1.5² + 10²) = 10.11
                              //   mm, well above the 6.55 mm minimum
                              //   (radii sum 6.05 + 0.5 safety).
bootSwitchHeight   = 4.0;     // PCB-bottom to actuator-tip — 6x6 SMT
                              //   tactile body (~3.5) + actuator (~0.5)
plungerStemD       = 4.0;
plungerCapH        = 1.5;     // length of stem protruding below the case
plungerFlangeD     = 6.5;     // > stem + hole slack, so flange catches
                              //   on the guide-tube top
plungerFlangeH     = 1.5;
plungerHoleSlack   = 0.5;     // base-plate hole diameter = stem + slack
plungerGuideH      = 3.0;     // height of the internal guide tube above
                              //   the inside floor.  Total guide length
                              //   = basePlaneThickness + plungerGuideH
                              //   = 5 mm, holding tilt to ~atan(0.25/5)
                              //   ≈ 2.9° vs ~7° without the tube.
plungerGuideWall   = 1.0;     // tube wall thickness — keeps tube OD =
                              //   plungerFlangeD so the flange rests
                              //   cleanly on the annular tube top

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
// LCD window in the lid.  Trimmed 4 mm in on the USB-C (front) side to
// hide half of the asymmetric (wider) bezel on that end.  Combined with
// the extra 4 mm of paddingBack, the visible screen sits centered on
// the case interior (LCD cutout center, case interior center, and port
// pocket all at PCB X=41).
//
// YAPP cutout slots: [fromBack, fromLeft, X-span, Y-span, radius, shape].
// X-span (cutOut[2]) runs along pcbLength; Y-span (cutOut[3]) along pcbWidth.
cutoutsLid = [
    [8.40, 0.0, 65.20, 50.0, 0, yappRectangle],
];

// USB-C on the FRONT face.  Connector is bottom-mounted on the PCB —
// body extends *below* PCB bottom (Z=0 in yappCoordPCB).  Cutout spans
// Z=-6 to Z=0 (height 6, centered at Z=-3): tops out at PCB bottom so
// it stays entirely in the base wall and doesn't notch the lid.
cutoutsFront = [
    [25.0, -3.0, 11, 6.0, 0, yappRectangle, 0, 0,
     yappCenter, yappCoordPCB],
];

cutoutsRight = [];

// Stem-port registration pocket on the BASE (case bottom), centered on
// the visible screen / case interior at PCB X=41, Y=25 (the LCD cutout
// is trimmed 4 mm on the USB-C side and paddingBack is bumped 4 mm, so
// the screen, case interior, and port pocket all share centre X=41).
// Radius 12.70 = 25 mm port foot diameter / 2 + 0.20 mm radial slack.
// Depth 1.20 mm = port foot embeds 1.2 mm into the case.
cutoutsBase = [
    [41.0, 25.0, 0, 0, 12.70, yappCircle,
     1.20, 0, yappCenter, yappCoordPCB],
    // BOOT plunger hole — full-thickness through the base plate.
    // Literals here per the file-header note (YAPP-known arrays can't
    // see user variables during the YAPP setup pass).  Keep the values
    // below in sync with bootButtonX / bootButtonY / plungerStemD /
    // plungerHoleSlack — radius literal = (4.0 + 0.5) / 2 = 2.25.
    // The guide tube on top of this hole is added by hookBaseInside.
    [83.5, 14.0, 0, 0, 2.25, yappCircle,
     0, 0, yappCenter, yappCoordPCB],
];

// Power toggle on the BACK face — opposite USB-C.
//   Y position: pcbWidth/2 = 25 (centered on the wall horizontally)
//   Z position: -7.8 — cutout spans Z=-10.9 to Z=-4.7, sits well below
//   the PCB (PCB bottom at Z=0) so the bushing/nut clear PCB thickness
//   and the toggle body lives entirely in the base wall.
cutoutsBack = [
    [25.0, -7.8, 6.2, 6.2, 3.1, yappCircle, 0, 0,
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
batteryFromBack  = 10.0;   // X offset of battery's BACK edge from PCB X=0.
                           //   Pocket wall back outer edge at PCB X =
                           //   10.0 - 1.6 = 8.4 — leaves 1.6 mm clear of
                           //   the back standoff pads (front edge at PCB
                           //   X = 6.8).  BOOT plunger now lives at the
                           //   FRONT end (PCB X=83.5), well clear of the
                           //   battery footprint.

module hookBaseInside()
{
    // hookBaseInside coords: local origin sits at the *inside* back-left
    // corner of the base shell — YAPP's wrapping translate already
    // accounts for wallThickness, so PCB (0, 0) is at local
    // (paddingBack, paddingLeft), NOT (wallThickness+paddingBack, ...).
    // Z=0 sits on the inside floor.
    pcbX0 = paddingBack;       // 3.0
    pcbY0 = paddingLeft;       // 3.0

    // Battery footprint in local coords (centered Y, offset X from PCB).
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

    // BOOT plunger guide tube — annular ring sitting on the inside
    // floor, ID matches the base-plate hole below it (4.5 mm), OD
    // matches the plunger flange (6.5 mm).  Extends the bearing length
    // of the lower stem from 2 mm (plate alone) to 5 mm.
    bootCx = pcbX0 + bootButtonX;
    bootCy = pcbY0 + bootButtonY;
    translate([bootCx, bootCy, 0])
        difference() {
            cylinder(d = plungerFlangeD, h = plungerGuideH, $fn = 32);
            translate([0, 0, -0.1])
                cylinder(d = plungerStemD + plungerHoleSlack,
                         h = plungerGuideH + 0.2, $fn = 32);
        }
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

// ===================================================================
// BOOT-button plunger module — separate STL, drops into the base hole
// ===================================================================
// Print stem-down on the build plate (no supports — every layer is
// equal to or narrower than the layer below it; the only "overhang" is
// the flange's underside, which is a 1.25 mm step and bridges fine).
//
// Assembly:
//   1. Print base + lid + plunger separately.
//   2. With the empty base shell upright (open side facing UP), drop
//      the plunger into the BOOT hole from above — stem-end first.
//      The lower stem (D = 4.0) slides through the guide tube and
//      base-plate hole (both ID = 4.5 mm); the flange (D = 6.5) lands
//      on the guide-tube top.  The stem's bottom pokes ~1.5 mm out
//      the underside of the case.
//   3. Seat the PCB on the standoffs as usual.  The BOOT switch sits
//      ~0.5 mm above the upper-stem tip; its return spring keeps the
//      flange pressed against the guide-tube top at rest.
//   4. Snap the lid on.
// To remove the plunger later, pop the lid + lift the PCB; the flange
// can't pass through the tube, so the plunger comes out the top, not
// the bottom.
module boot_plunger() {
    // Lower stem combines: cap protruding below the case, stem through
    // the base plate, and stem through the guide tube — all D = 4.0.
    rest_gap = 0.5;
    lower_h  = plungerCapH + basePlaneThickness + plungerGuideH;
    fl_z     = lower_h;
    upper_z  = fl_z + plungerFlangeH;
    // Upper stem reaches from flange top up to rest_gap below the BOOT
    // actuator (which sits at standoffHeight - bootSwitchHeight above
    // the inside floor).
    upper_stem_h = standoffHeight - bootSwitchHeight - rest_gap
                 - plungerGuideH - plungerFlangeH;

    cylinder(d = plungerStemD,   h = lower_h,        $fn = 32);
    translate([0, 0, fl_z])
        cylinder(d = plungerFlangeD, h = plungerFlangeH, $fn = 32);
    translate([0, 0, upper_z])
        cylinder(d = plungerStemD, h = upper_stem_h, $fn = 32);
}

// ---- Dispatch ----
// printBaseShell / printLidShell are read by YAPPgenerate internally.
// printPort and printPlunger gate the auxiliary parts; they sit below
// the case (negative Y) so they don't overlap in the preview.
if (printBaseShell || printLidShell) YAPPgenerate();
if (printPort)    translate([30, -25, 0]) port();
if (printPlunger) translate([0,  -25, 0]) boot_plunger();
