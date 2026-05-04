// Icosahedron stem-hub sphere
// 12 radial holes pointing toward icosahedron vertices, plus an optional
// 13th hole at the south pole (−Y) for a long mounting stem. The base
// part stands the long stem upright on a tabletop.

// ---- What to render ----
part = "sphere";   // "sphere" | "stem" | "long_stem" | "base" | "both"

// ---- Sphere / stem parameters (mm) ----
// sphere_diameter and hole_depth are coupled by the south-pole clearance
// constraint: the south-pole hole (−Y) is only 31.72° away from the
// icosahedron vertices at [±1, −phi, 0], so the inner ends of those
// hole cylinders intersect inside the sphere unless
//     sphere_r − hole_depth ≥ hole_r / sin(31.72°/2) ≈ 18.86 mm.
// Current values give r_inner = 30 − 10 = 20 mm (~0.6 mm wall margin
// between the closest pair of hole walls inside the sphere).
sphere_diameter     = 60;    // overall sphere diameter
stem_diameter       = 10;    // stem diameter (same for screen stems, long
                             // mounting stem, and the base socket)
stem_clearance      = 0.3;   // extra hole diameter for friction fit (printer-dependent)
hole_depth          = 10;    // how deep each hole goes from the surface
stem_exposed_length = 100;   // how far each screen stem sticks out
stem_tip_chamfer    = 0.6;   // small chamfer at insertion ends to ease press-fit
resolution          = 128;   // $fn for the sphere; raise for smoother print

// ---- South-pole mounting stem ----
include_south_pole_hole  = true;   // 13th hole pointing −Y for the mount
long_stem_exposed_length = 220;    // total printed length = hole_depth + this
                                   // = 230 mm, fits a 256x256x256 print bed
                                   // with margin

// ---- Base (long-stem stand) ----
base_diameter         = 150;   // wide flat foot for tabletop stability
base_foot_thickness   = 6;     // thickness of the flat disc
base_top_radius       = 10;    // outer radius at top (4.85 mm wall around socket)
base_total_height     = 80;    // foot bottom → socket top
base_neck_height      = 6;     // short straight section at top for solid socket walls
base_arc_segments     = 48;    // smoothness of the curved taper

// ---- Derived ----
sphere_r = sphere_diameter / 2;
hole_r   = (stem_diameter + stem_clearance) / 2;
phi      = (1 + sqrt(5)) / 2;

// 12 icosahedron vertex directions (will be normalized).
vertices = [
    [ 0,  1,  phi], [ 0,  1, -phi], [ 0, -1,  phi], [ 0, -1, -phi],
    [ 1,  phi,  0], [ 1, -phi,  0], [-1,  phi,  0], [-1, -phi,  0],
    [ phi,  0,  1], [ phi,  0, -1], [-phi,  0,  1], [-phi,  0, -1]
];

south_pole_dir = [0, -1, 0];

function normalize(v) = v / norm(v);

// Cylinder aligned with an arbitrary direction, extending from
// (sphere_r - hole_depth) out through the surface.
module radial_hole(direction) {
    dir  = normalize(direction);
    axis = cross([0, 0, 1], dir);
    ang  = acos(dir[2]);
    rotate(a = ang, v = axis)
        translate([0, 0, sphere_r - hole_depth])
            cylinder(h = hole_depth + 0.5, r = hole_r, $fn = 48);
}

module hub() {
    difference() {
        sphere(r = sphere_r, $fn = resolution);
        for (v = vertices) radial_hole(v);
        if (include_south_pole_hole) radial_hole(south_pole_dir);
    }
}

// Cylindrical stem with `chamfer_top=true` to chamfer both ends — needed
// for the long mounting stem because both ends are press-fit (one into the
// hub, the other into the base).
module stem_with_length(exposed_length, chamfer_top = false) {
    stem_r  = stem_diameter / 2;
    total_h = hole_depth + exposed_length;
    pts = chamfer_top
        ? [[0, 0],
           [stem_r - stem_tip_chamfer, 0],
           [stem_r, stem_tip_chamfer],
           [stem_r, total_h - stem_tip_chamfer],
           [stem_r - stem_tip_chamfer, total_h],
           [0, total_h]]
        : [[0, 0],
           [stem_r - stem_tip_chamfer, 0],
           [stem_r, stem_tip_chamfer],
           [stem_r, total_h],
           [0, total_h]];
    rotate_extrude($fn = 64) polygon(points = pts);
}

module stem()      { stem_with_length(stem_exposed_length); }
module long_stem() { stem_with_length(long_stem_exposed_length, chamfer_top = true); }

// Flat-bottomed pedestal that elegantly tapers to the long-stem socket.
// The taper is a quarter-ellipse with horizontal tangent at the foot
// edge and vertical tangent at the socket neck — every layer above the
// foot is contained by the layer below, so it prints without supports.
module base() {
    R_base    = base_diameter / 2;
    h_flat    = base_foot_thickness;
    r_top     = base_top_radius;
    h_total   = base_total_height;
    h_neck    = base_neck_height;
    h_arc_top = h_total - h_neck;
    a         = R_base - r_top;
    b         = h_arc_top - h_flat;

    arc_pts = [for (i = [0 : base_arc_segments])
        let (t = (i / base_arc_segments) * 90)
        [R_base - a * sin(t), h_arc_top - b * cos(t)]];

    profile = concat(
        [[0, 0], [R_base, 0], [R_base, h_flat]],   // foot
        arc_pts,                                    // tapered side
        [[r_top, h_total]],                         // top of neck
        [[0, h_total]]                              // top center
    );

    difference() {
        rotate_extrude($fn = 96) polygon(profile);
        // Socket — drilled down from the top to receive the long stem.
        translate([0, 0, h_total - hole_depth])
            cylinder(h = hole_depth + 0.5, r = hole_r, $fn = 48);
    }
}

if      (part == "sphere")    hub();
else if (part == "stem")      stem();
else if (part == "long_stem") long_stem();
else if (part == "base")      base();
else {
    hub();
    translate([sphere_r + 20, 0, 0]) stem();
    translate([sphere_r + 60, 0, 0]) long_stem();
    translate([sphere_r + 180, 0, 0]) base();
}
