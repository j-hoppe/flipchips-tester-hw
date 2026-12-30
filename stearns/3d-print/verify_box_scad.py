# AI-generated helper (GitHub Copilot, Copilot Fusion Standard); no personal authorship claimed.
# License: see LICENSE in the flipchips-tester-hw root. Created 2026-12-19; change history: git.
"""Verify stearnstester-box-jh.scad against the reference STL it was reverse engineered from.

    python verify_box_scad.py [stearnstester-box-jh.scad] [stearnstester-box-jh.stl] [z ...]

Steps: render the .scad with OpenSCAD (``stl_frame=true`` puts it into the STL's
coordinate frame), then compare volume, bounding box and the symmetric difference
of the 2D cross sections at a set of Z levels (one inside every Z band of the box).
Since the 2026-12-20 redesign, expected deviations (≈ -0.4 % volume) appear at the
centre struts (z 3-5: foot, z 22.4-25.4: washer instead of nub, +Y strut 0.1 mm)
and the -X IDC slot edges; see "Deliberate changes" in the .scad header.
Requires: OpenSCAD on PATH or in "C:\\Program Files\\OpenSCAD", pip: trimesh shapely scipy.
The .scad is copied to a temp dir first — OpenSCAD 2021 cannot open files on the
VMware shared-folder drive.
"""
import os, shutil, subprocess, sys, tempfile, warnings
warnings.filterwarnings("ignore")
import numpy as np, trimesh
from shapely.ops import unary_union

HERE = os.path.dirname(os.path.abspath(__file__))
scad = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "stearnstester-box-jh.scad")
ref = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "stearnstester-box-jh.stl")
zs = [float(z) for z in sys.argv[3:]] or [0.5, 1.5, 2.9, 3.1, 4, 5, 7, 9, 11.5, 12.3, 13, 14, 15.3, 15.8, 17, 20, 24, 24.8, 25.2]

openscad = shutil.which("openscad") or r"C:\Program Files\OpenSCAD\openscad.exe"
tmp = tempfile.mkdtemp(prefix="boxverify_")
scad_local = os.path.join(tmp, "box.scad")
stl_local = os.path.join(tmp, "box.stl")
shutil.copy(scad, scad_local)
subprocess.run([openscad, "-o", stl_local, "-D", "stl_frame=true", scad_local], check=True, capture_output=True)

a, b = trimesh.load(ref), trimesh.load(stl_local)
print("reference: %s  vol %.1f  bbox %s  watertight %s" % (os.path.basename(ref), a.volume, a.bounds.round(2).tolist(), a.is_watertight))
print("scad     : %s  vol %.1f  bbox %s  watertight %s" % (os.path.basename(scad), b.volume, b.bounds.round(2).tolist(), b.is_watertight))
print("volume diff: %.1f mm3 (%.3f %%)" % (b.volume - a.volume, 100*(b.volume-a.volume)/a.volume))

def slice2d(m, z):
    sec = m.section(plane_origin=[0, 0, z], plane_normal=[0, 0, 1])
    if sec is None: return None
    p, _ = sec.to_2D(to_2D=np.eye(4))
    return unary_union(p.polygons_full)

worst = 0
for z in zs:
    pa, pb = slice2d(a, z), slice2d(b, z)
    if pa is None or pb is None:
        print("z=%6.2f  one side empty (ref %s, scad %s)" % (z, pa is not None, pb is not None)); continue
    d = pa.symmetric_difference(pb)
    # "thickness" of the mismatch: the largest erosion the difference survives
    maxw = 0
    if not d.is_empty:
        for w in (0.02, 0.05, 0.1, 0.2, 0.5, 1.0):
            if not d.buffer(-w/2).is_empty: maxw = w
    worst = max(worst, maxw)
    pieces = [g for g in getattr(d, "geoms", [d]) if not g.is_empty]
    big = sorted(pieces, key=lambda g: -g.area)[:3]
    desc = "; ".join("%.2f mm2 @(%.1f,%.1f)" % (g.area, g.centroid.x, g.centroid.y) for g in big)
    print("z=%6.2f  area ref %8.1f  scad %8.1f  symdiff %7.2f mm2  thicker-than %.2f mm | %s" % (z, pa.area, pb.area, d.area, maxw, desc))
print("worst mismatch thickness: >= %.2f mm" % worst)
shutil.rmtree(tmp, ignore_errors=True)
