// ES3C28P + Li-Po enclosure (YAPP_Box v3)
//
// Snap-fit case for the LCDWIKI ES3C28P 2.8" ESP32-S3 display module
// with a 42 x 25.5 x 11 mm Li-Po battery beside the PCB and a panel-
// mount power switch on the right wall.
//
// SETUP
//   1) git clone https://github.com/mrWheel/YAPP_Box
//   2) Drop YAPPgenerator_v3.scad next to this file (or set OPENSCADPATH).
//   3) Open in OpenSCAD: F5 to preview, F6 to render, then File > Export STL.
//      To export shells separately, toggle printBaseShell / printLidShell
//      and re-export.
//
// COORDINATE SYSTEM (YAPP convention)
//   X = pcbLength (BACK -> FRONT).  USB-C is at the FRONT (X = pcbLength).
//   Y = pcbWidth  (LEFT -> RIGHT).  Battery sits on the RIGHT.
//   PCB origin (0,0,0) = back-left-bottom of the PCB.  For side-wall
//   cutouts, p(0) is the in-wall horizontal position and p(1) is Z above
//   the PCB-bottom plane.
//
// SWITCH
//   Sub-mini SPDT panel toggle, M6 threaded bushing (e.g. MTS-102, NKK
//   M2012).  Cutout is a single Ø6.2 mm hole; the switch's own nut + lock
//   washer handle anti-rotation.  For a 1/4-40 toggle (C&K 7101) bump
//   switchHoleD to 6.5.

include <YAPPgenerator_v3.scad>

// ---- Render selectors ----
printBaseShell  = true;
printLidShell   = true;
showSideBySide  = true;
showPCB         = true;
showOrientation = true;

// ---- ES3C28P board (mm, from spec V1.0 §3.4 / §5.1) ----
pcbLength            = 86.0;     // long axis (X)
pcbWidth             = 50.0;     // short axis (Y)
pcbThickness         = 1.6;
standoffHeight       = 12.0;     // raised so the 11 mm Li-Po slots in
                                 // *under* the PCB.  In zones without
                                 // SMD components, full 12 mm of vertical
                                 // space is available.  In zones with
                                 // 4.70 mm SMDs, only the floor-to-7.3 mm
                                 // band is free — keep the battery out
                                 // of those XY regions.
standoffDiameter     = 5.6;      // matches the 5.60 mm pad on the spec
standoffPinDiameter  = 2.7;      // M3 self-tap
standoffHoleSlack    = 0.2;

// LCD active area, viewed through the lid.  Spec: 43.20 (W) x 57.60 (H).
// The LCD stack is 4.30 mm above the PCB.

// ---- Box geometry ----
// All YAPP-overridden values resolved to literals up-front; OpenSCAD's
// include evaluator gets confused when these are computed from chains
// of custom variables.
//
// Internal Z budget = standoffHeight (12) + pcbThickness (1.6) +
//                     lcdAboveBoard (4.30) + 1 mm clear above LCD
//                   = 18.9 mm.
// Battery (11 mm) sits inside the standoff height under the PCB,
// so it does NOT add to the budget.
// Split so the seam lands at PCB top:
//   baseWallHeight = standoffHeight + pcbThickness = 13.6
//   lidWallHeight  = 18.9 - 13.6 = 5.3

wallThickness        = 2.4;
basePlaneThickness   = 2.0;
lidPlaneThickness    = 2.0;
baseWallHeight       = 13.6;
lidWallHeight        = 5.3;
ridgeHeight          = 5.0;      // >= 1.8 * wallThickness for snap joins
ridgeSlack           = 0.2;
ridgeGap             = 0.4;
roundRadius          = 3.5;
boxType              = 5;        // chamfered top/bottom, rounded vertical

// Padding past the PCB.  Battery now lives under the PCB, so all four
// sides get the same modest padding.
paddingFront         = 3.0;
paddingBack          = 3.0;
paddingLeft          = 3.0;
paddingRight         = 3.0;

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
//
// fromBack = 8.40 centers the 69.20 mm bezel along the PCB long axis,
// leaving ~1.6 mm clearance to each pair of standoff pads (which sit
// at PCB X = 4 and X = 82, ø5.6 mm pads occupying X = 1.2-6.8 and
// X = 79.2-84.8).  Y-span = 50 spans the full PCB width edge-to-edge.
// If your physical board has the LCD biased toward one short edge
// (the spec's 11.12 / 17.28 numbers suggest a slight asymmetry),
// nudge fromBack accordingly.
cutoutsLid = [
    [8.40, 0.0, 69.20, 50.0, 0, yappRectangle],
];

// USB-C on the FRONT face.  yappCoordPCB on front:
//   p(0)=Y position  p(1)=Z above PCB-bottom  p(2)=Y span  p(3)=Z span
// Connector center: Y = pcbWidth/2 = 25, Z = pcbThickness + 1.65 = 3.25.
cutoutsFront = [
    [25.0, 3.25, 9.5, 4.0, 0, yappRectangle, 0, 0,
     yappCenter, yappCoordPCB],
];

cutoutsRight = [];

// Power toggle on the BACK face — opposite the USB-C port on the FRONT,
// so the power switch and charging cable end up on opposite ends of
// the box instead of jostling each other.
//   Y position: pcbWidth/2 = 25 (centered on the wall horizontally)
//   Z position: wall midline = -standoffHeight + internalZ/2
//             = -12 + 18.9/2 = -2.55 (mid-cavity, between PCB bottom
//             at Z=0 and base floor at Z=-12)
cutoutsBack = [
    [25.0, -2.55, 6.2, 6.2, 3.1, yappCircle, 0, 0,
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
// Hook origin = box(0,0,0): outside back-left-bottom of the whole shell.
// Inside floor at z = basePlaneThickness.  PCB sits at z = basePlaneThickness
// + standoffHeight (= 2 + 12 = 14 mm above the outside bottom).  Battery
// rests on the inside floor, oriented with its long axis along PCB X.
//
// Position is centered Y, biased toward the BACK end of the PCB (X=0)
// to stay clear of the USB-C / button / charger cluster on the FRONT end.
// **Verify against your physical board before printing** — if any back-side
// SMD intrudes into the 42 x 25.5 mm footprint below, shift batteryFromBack
// further toward the back, or switch back to the side-bay layout.
//
// Pocket walls are deliberately short (5 mm) so they sit well below the
// 7.30 mm SMD-clearance band even if the footprint clips a component zone.

batteryW         = 25.5;   // along Y
batteryL         = 42.0;   // along X
batteryD         = 11.0;   // along Z
batterySlack     = 1.0;
batteryWallT     = 1.6;
batteryWallH     = 5.0;    // pocket wall height (< SMD clearance)
batteryFromBack  = 8.0;    // X offset of battery's BACK edge from PCB X=0;
                           //   leaves 8.0 - 6.8 = 1.2 mm clear of the back
                           //   standoff pads.  Increase if SMDs intrude.

module hookBaseInside()
{
    floorZ    = basePlaneThickness;
    pcbX0     = wallThickness + paddingBack;       // 5.4
    pcbY0     = wallThickness + paddingLeft;       // 5.4

    // Battery footprint in box coords (centered Y, offset X).
    bxa = pcbX0 + batteryFromBack;
    bxb = bxa + batteryL;
    bya = pcbY0 + (pcbWidth - batteryW) / 2;
    byb = bya + batteryW;

    // Four walls forming an open-top pocket.
    // BACK wall (along Y, on -X side of pocket)
    translate([bxa - batteryWallT, bya - batteryWallT, floorZ])
        cube([batteryWallT, batteryW + 2*batteryWallT, batteryWallH]);
    // FRONT wall (+X side)
    translate([bxb, bya - batteryWallT, floorZ])
        cube([batteryWallT, batteryW + 2*batteryWallT, batteryWallH]);
    // LEFT wall (-Y side)
    translate([bxa, bya - batteryWallT, floorZ])
        cube([batteryL, batteryWallT, batteryWallH]);
    // RIGHT wall (+Y side)
    translate([bxa, byb, floorZ])
        cube([batteryL, batteryWallT, batteryWallH]);
}

YAPPgenerate();
