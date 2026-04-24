"""Camera-position generators for the virtual sphere. Spec §2.2, §2.3.

Paste into a Text DAT named `geometry`. Other DATs import via
`mod('geometry').get_camera_positions(N)` / `mod('geometry').camera_basis(p)`.
"""

import math


def fibonacci_sphere(n, radius=1.0):
    """Near-even distribution of n points on a sphere. Returns [(x,y,z), ...]."""
    # TODO(spec §2.2): golden-angle placement.
    return []


def icosahedron_vertices(radius=1.0):
    """12 vertices of a regular icosahedron, on a sphere of given radius."""
    # TODO(spec §2.2)
    return []


def dodecahedron_vertices(radius=1.0):
    """20 vertices of a regular dodecahedron, on a sphere of given radius."""
    # TODO(spec §2.2)
    return []


def get_camera_positions(n, radius=1.0):
    """Dispatch by N: icosahedron for 12, dodecahedron for 20, else Fibonacci."""
    if n == 12:
        return icosahedron_vertices(radius)
    if n == 20:
        return dodecahedron_vertices(radius)
    return fibonacci_sphere(n, radius)


def camera_basis(position):
    """Return (forward, right, up) for a camera at `position` looking at origin.

    Spec §2.3: world-Y up-reference, switch to world-Z when |fy| > 0.95
    to handle polar cameras.
    """
    # TODO(spec §2.3)
    return (0, 0, -1), (1, 0, 0), (0, 1, 0)


def fov_from_object(object_radius, sphere_radius, fill_factor=0.7):
    """Horizontal FOV (radians). Spec §2.4."""
    # TODO(spec §2.4): 2 * atan((object_radius / fill_factor) / sphere_radius)
    return 0.0
