// Icosahedron stem-hub sphere
// 12 radial holes, each pointing toward a vertex of a regular icosahedron.
// Insert 10 mm stems; they will point outward to form the icosahedron vertices.

// ---- Parameters (mm) ----
sphere_diameter = 50;    // overall sphere diameter
stem_diameter   = 10;    // stem diameter
stem_clearance  = 0.3;   // extra diameter for friction fit (printer-dependent)
hole_depth      = 12;    // how deep each hole goes from the surface
resolution      = 128;   // $fn for sphere; raise for smoother print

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

difference() {
    sphere(r = sphere_r, $fn = resolution);
    for (v = vertices) radial_hole(v);
}
