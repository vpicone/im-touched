"""Camera-rig builder. Spec §2.5.

Approach A (scripted, recommended for N > 12): a Replicator COMP copies a
template Camera COMP N times; this callback writes tx/ty/tz + Look At per copy.

Paste into a Text DAT named `setup_cameras` used as the Replicator's callback.
"""

# me - this DAT
# comp - the replicator that is replicating the COMPs
# template - the template COMP
# master - the master COMP
# newPar - a parameter used to determine the numbering/arrangement


def onReplicate(comp, allOps, newOps, template, master):
    # TODO(spec §2.5):
    #   1. positions = mod('geometry').get_camera_positions(len(newOps), sphere_radius)
    #   2. for i, cam in enumerate(newOps):
    #        cam.par.tx, cam.par.ty, cam.par.tz = positions[i]
    #        cam.par.lookat = '/project1/center_null'
    #        cam.par.lookatupvector = 'y'  # handle polar cameras separately
    #        cam.par.fov = math.degrees(mod('geometry').fov_from_object(...))
    return
