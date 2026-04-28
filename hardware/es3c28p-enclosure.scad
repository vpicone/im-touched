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
standoffHeight       = 5.0;      // clears 4.70 mm SMD on the back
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
// Internal Z budget: max(PCB stack, battery height) =
//   max(5 + 1.6 + 4.30 + 1.0, 11 + 0.5) = max(11.9, 11.5) = 11.9
// Split so the seam lands at PCB top:
//   baseWallHeight = standoffHeight + pcbThickness = 6.6
//   lidWallHeight  = 11.9 - 6.6 = 5.3

wallThickness        = 2.4;
basePlaneThickness   = 2.0;
lidPlaneThickness    = 2.0;
baseWallHeight       = 6.6;
lidWallHeight        = 5.3;
ridgeHeight          = 5.0;      // >= 1.8 * wallThickness for snap joins
ridgeSlack           = 0.2;
ridgeGap             = 0.4;
roundRadius          = 3.5;
boxType              = 5;        // chamfered top/bottom, rounded vertical

// Padding past the PCB.  Right side holds the battery: batteryW (25.5)
// + 2 * batterySlack (1.0) + batteryWallT (1.6) = 29.1.
paddingFront         = 3.0;
paddingBack          = 3.0;
paddingLeft          = 3.0;
paddingRight         = 29.1;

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

// Power toggle on the RIGHT face.
//   X position: pcbLength - 18 = 68 (near the USB-C end)
//   Z position: wall midline = -standoffHeight + internalZ/2
//             = -5 + 11.9/2 = 0.95 (just above the PCB)
cutoutsRight = [
    [68.0, 0.95, 6.2, 6.2, 3.1, yappCircle, 0, 0,
     yappCenter, yappCoordPCB],
];

// Snap joins along the long walls — symmetric pair.
snapJoins = [
    [pcbLength * 0.30, 8, yappLeft,  yappCenter, yappSymmetric],
    [pcbLength * 0.30, 8, yappRight, yappCenter, yappSymmetric],
];

// ===================================================================
// Battery pocket walls (drawn via hookBaseInside)
// ===================================================================
// Hook origin = box(0,0,0): outside back-left-bottom of the whole shell.
// Inside floor sits at z = basePlaneThickness.  PCB origin in box coords
// is (wallThickness + paddingBack, wallThickness + paddingLeft, ...) =
// (5.4, 5.4, ...).  Battery occupies the +Y zone past the PCB.

batteryW       = 25.5;   // along Y
batteryL       = 42.0;   // along X
batteryD       = 11.0;   // along Z
batterySlack   = 1.0;
batteryWallT   = 1.6;
batteryEndCapT = 1.6;

module hookBaseInside()
{
    floorZ    = basePlaneThickness;
    pcbX0     = wallThickness + paddingBack;     // 5.4
    pcbY0     = wallThickness + paddingLeft;     // 5.4
    batteryYa = pcbY0 + pcbWidth + batterySlack;
    batteryXa = pcbX0 + (pcbLength - batteryL) / 2;
    batteryXb = batteryXa + batteryL;

    // Long separator wall between PCB area and battery pocket.
    translate([batteryXa - 4, batteryYa - batteryWallT, floorZ])
        cube([batteryL + 8, batteryWallT, batteryD]);

    // End-caps so the battery can't slide along X.
    translate([batteryXa - batteryEndCapT,
               batteryYa - batteryWallT, floorZ])
        cube([batteryEndCapT,
              batteryW + 2*batteryWallT, batteryD]);
    translate([batteryXb,
               batteryYa - batteryWallT, floorZ])
        cube([batteryEndCapT,
              batteryW + 2*batteryWallT, batteryD]);
}

YAPPgenerate();
