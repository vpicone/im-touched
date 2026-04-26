// Icosahedron stem-hub sphere
// 12 radial holes, each pointing toward a vertex of a regular icosahedron.
// Insert 10 mm stems; they will point outward to form the icosahedron vertices.

// ---- What to render ----
part = "both";   // "sphere", "stem", or "both" (preview side-by-side)

// ---- Parameters (mm) ----
sphere_diameter     = 50;    // overall sphere diameter
stem_diameter       = 10;    // stem diameter
stem_clearance      = 0.3;   // extra hole diameter for friction fit (printer-dependent)
hole_depth          = 12;    // how deep each hole goes from the surface
stem_exposed_length = 100;   // how far the stem sticks out past the surface
stem_tip_chamfer    = 0.6;   // small chamfer at insertion end to ease press-fit
resolution          = 128;   // $fn for sphere; raise for smoother print

// ---- Derived ----
sphere_r = sphere_diameter / 2;
hole_r   = (stem_diameter + stem_clearance) / 2;
phi      = (1 + sqrt(5)) / 2;

// 12 icosahedron vertex directions (will be normalized)
vertices = [
    [ 0,  1,  phi], [ 0,  1, -phi], [ 0, -1,  phi], [ 0, -1, -phi],
    [ 1,  phi,  0], [ 1, -phi,  0], [-1,  phi,  0], [-1, -phi,  0],
    [ phi,  0,  1], [ phi,  0, -1], [-phi,  0,  1], [-phi,  0, -1]
];

function normalize(v) = v / norm(v);

// Cylinder aligned with an arbitrary direction, extending from
// (sphere_r - hole_depth) out through the surface.
module radial_hole(direction) {
    dir = normalize(direction);
    axis = cross([0, 0, 1], dir);
    ang  = acos(dir[2]);
    // overshoot the surface by 0.5 mm so the boolean cuts cleanly
    rotate(a = ang, v = axis)
        translate([0, 0, sphere_r - hole_depth])
            cylinder(h = hole_depth + 0.5, r = hole_r, $fn = 48);
}

module hub() {
    difference() {
        sphere(r = sphere_r, $fn = resolution);
        for (v = vertices) radial_hole(v);
    }
}

module stem() {
    stem_r  = stem_diameter / 2;
    total_h = hole_depth + stem_exposed_length;
    // Cylinder with a small chamfer on the insertion end for easy press-fit.
    rotate_extrude($fn = 64)
        polygon(points = [
            [0, 0],
            [stem_r - stem_tip_chamfer, 0],
            [stem_r, stem_tip_chamfer],
            [stem_r, total_h],
            [0, total_h]
        ]);
}

if (part == "sphere")     hub();
else if (part == "stem")  stem();
else {
    hub();
    translate([sphere_r + 20, 0, 0]) stem();
}
