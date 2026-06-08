# Video-sphere installation layout (Three.js)

An interactive 3D reference for mounting the 12 ES3C28P screens on the
icosahedron hub. It reproduces the geometry in
[../video_sphere_spec.md](../video_sphere_spec.md) §2.2/§2.3 and the physical
proportions of [../hardware/icosahedron-sphere.scad](../hardware/icosahedron-sphere.scad),
and matches the device IDs / HSV colors / up-arrows shown in
[../docs/sphere_layout.png](../docs/sphere_layout.png).

## Run

ES-module imports need an HTTP origin, so serve the folder (don't open the
file directly):

```sh
cd viz
python3 -m http.server 8000
# then open http://localhost:8000
```

(Three.js loads from the unpkg CDN via an import map, so the page needs
network access on first load.)

## What it shows

- 12 screens at the icosahedron vertices, displays facing the center, each
  with its calibration tile (HSV hue = `id/12·360`), a big ID digit, and the
  world-space **up arrow** from the spec's `camera_basis()` convention.
- The central hub, 12 radial stems, and the south-pole long stem + base
  pedestal from the SCAD.
- Icosahedron edges, world axes (X red / Y green / Z blue), and optional
  per-camera FOV frustums (spec §2.4, 81°).

## Controls

- **Drag** orbit · **scroll** zoom · **click a screen** for its mounting data
  (position, inward normal, up vector, static IP `192.168.4.{101+id}`, atlas cell).
- Left panel: toggle layers and jump to the six named views from the docs
  (Front +Z, Back −Z, Top +Y, Bottom −Y, Right +X, Left −X).
- Bottom legend: click an ID chip to select that screen.
