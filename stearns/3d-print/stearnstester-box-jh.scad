// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Copilot Fusion Standard).
// License: see LICENSE in the flipchiptester root. Created 2026-12-19; change history: git.
//
// stearnstester-box-jh.scad — parametric OpenSCAD rebuild of stearnstester-box-jh-v2.stl
//
// The STL (derived from Vince Slyngstad's SketchUp model TesterBox0w.skp, modified
// by JH) was reverse engineered 2026-12-19 by slicing the mesh at every Z band and
// fitting lines/arcs/circles to the cross sections. All dimensions below are the
// measured values in mm (the SketchUp heritage shows in the 1/8"-multiples:
// floor 3.17, posts 12.70, rim 25.40, corner radius 2.54, 6.35 squares).
//
// Open-top tray, 152.4 x 152.4 x 25.4 mm, which houses the Stearns tester PCB
// (on two 16 mm posts along the box centre line) and a Raspberry Pi Zero W
// (holes 58 x 23 mm; four standoffs near the +X wall, connector opening in that wall).
// The -X wall has a 59 mm wide slot open to the rim and a 4.5 mm round hole;
// four corner bosses with M3 clearance holes take a lid.
//
// Coordinate frame: origin = outer -X/-Y corner of the box, Z = 0 at the bottom.
// Set `stl_frame = true` to shift the model into the coordinate frame of the
// original STL (for diffs against it, see verify_box_scad.py).
//
// Known deviations from the STL (all < 0.1 mm, intentional idealisations):
//  - the STL is 152.400 x 152.412 mm; the model uses 152.40 square;
//  - the M3 hole in the +Y board post is concentric with the post here; in the
//    STL it sits 0.09 mm off-centre (boolean artefact of the original editor);
//  - the four Pi holes are clean 2.5 mm circles; in the STL they are ragged
//    boolean polygons of the same size;
//  - hole polygons use $fn = 24 (the STL mixes 20- and 24-gons).
// Verified 2026-12-19 against stearnstester-box-jh-v2.stl: volume 113 017 vs
// 113 096 mm3 (-0.07 %), per-slice symmetric difference < 7 mm2 at every Z.
// Difference v1 (stearnstester-box-jh.stl) -> v2: the rim slot `slot_*` was added
// and the round side hole moved from y = 132.8 to 139.76 (box frame).

stl_frame = false;              // true: place the model exactly where the STL is
stl_origin = [-79.40, -83.00, 0];

// ---- overall box ----------------------------------------------------------
box_l   = 152.40;               // X (6")
box_w   = 152.40;               // Y
box_h   = 25.40;                // Z, rim height (1")
floor_t = 3.17;                 // floor thickness (1/8")
wall_t  = 2.286;                // wall thickness (0.09")
corner_r = 2.54;                // outer corner radius (0.1")

// ---- corner screw bosses (lid mounting) -----------------------------------
boss_inset  = 3.81;             // boss centre from outer edge (both axes)
boss_r      = 2.54;             // boss radius (rounded only toward the interior)
boss_hole_r = 1.52;             // 3.05 mm = M3 clearance; hole stops on the floor

// ---- tester PCB posts -------------------------------------------------------
post_pos  = [[box_l/2, 25.40], [box_l/2, 127.10]];   // on the X centre line
post_r    = 8.00;
post_h    = 24.50;              // top of the round post (PCB rests here)
post_nub  = 6.35;               // square nub on top, up to the rim (1/4")
post_hole_r = 1.52;             // M3 clearance, down to the floor

// ---- Raspberry Pi Zero W mount ----------------------------------------------
pi_hole_r  = 1.25;              // 2.5 mm holes, down to the floor
pi_hole_dx = 22.94;             // nominal Pi Zero pattern is 23.0 x 58.0
pi_hole_dy = 58.00;
pi_hole0   = [124.00, box_w/2 - pi_hole_dy/2];        // -X/-Y hole; pattern centred on Y
pi_post_top = 12.70;            // standoff height (1/2" above the bottom)
pi_post_sq  = 6.35;             // square standoffs at the two inner holes
pi_wall_standoff_r = 3.17;      // half-round standoffs merged into the +X wall
pi_shelf_x  = [115.10, 127.10]; // low shelves beside the inner standoffs
pi_shelf_dy = 8.90;             // shelf half-length around the hole Y
pi_shelf_top = 11.00;
// Rectangular cut between the two inner standoffs, from 0.37 mm below the floor
// top through everything above (clips shelves and standoffs at y = 49.8 / 102.8).
pi_cut_x = [108.60, 128.60];
pi_cut_y = [49.80, 102.80];
pi_cut_z = 2.80;
// Connector opening in the +X wall (spans exactly between the wall standoffs).
pi_wall_cut_y = [50.38, 102.03];
pi_wall_cut_z = [6.37, 15.49];

// ---- cable slot in the -X wall, open to the rim ----------------------------
slot_y = [26.10, 85.10];
slot_z = 16.00;

// ---- round hole through the -X wall (near the +Y end) ----------------------
side_hole_y = 139.76;
side_hole_z = 7.25;             // centre height above the bottom
side_hole_r = 2.25;             // 4.5 mm

// ---- rendering --------------------------------------------------------------
arc_fn  = 24;                   // segments for corners and holes (as in the STL)
fine_fn = 128;                  // PCB posts and the side hole are fine polygons in the STL
eps = 0.01;                     // overlap to avoid coincident faces

// =============================================================================

module rounded_rect(size, r) {
    hull() for (x = [r, size[0]-r], y = [r, size[1]-r])
        translate([x, y]) circle(r = r, $fn = arc_fn);
}

// Boss in the -X/-Y corner, 2D: square toward the walls, round toward the interior.
module corner_boss_2d() {
    c = [boss_inset, boss_inset];
    translate(c) circle(r = boss_r, $fn = arc_fn);
    translate([c[0] - boss_r, c[1] - boss_r]) square([2*boss_r, boss_r]);   // toward -Y wall
    translate([c[0] - boss_r, c[1] - boss_r]) square([boss_r, 2*boss_r]);   // toward -X wall
}

// Place children at the four corners (mirroring the -X/-Y corner geometry).
module at_corners() {
    for (mx = [0, 1], my = [0, 1])
        translate([mx*box_l, my*box_w, 0]) mirror([mx, 0, 0]) mirror([0, my, 0]) children();
}

function pi_holes() = [for (i = [0, 1], j = [0, 1])
    [pi_hole0[0] + i*pi_hole_dx, pi_hole0[1] + j*pi_hole_dy]];

module tray_body() {
    difference() {
        linear_extrude(box_h) rounded_rect([box_l, box_w], corner_r);
        translate([wall_t, wall_t, floor_t])
            cube([box_l - 2*wall_t, box_w - 2*wall_t, box_h]);
    }
}

module corner_bosses() {
    at_corners() linear_extrude(box_h) corner_boss_2d();
}

module pcb_posts() {
    for (p = post_pos) translate([p[0], p[1], floor_t - eps]) {
        cylinder(r = post_r, h = post_h - floor_t + eps, $fn = fine_fn);
        translate([-post_nub/2, -post_nub/2, 0]) cube([post_nub, post_nub, box_h - floor_t + eps]);
    }
}

module pi_standoffs() {
    for (h = pi_holes()) {
        if (h[0] < pi_hole0[0] + pi_hole_dx/2)  // inner pair: square posts + shelves
            translate([0, 0, floor_t - eps]) {
                translate([h[0] - pi_post_sq/2, h[1] - pi_post_sq/2, 0])
                    cube([pi_post_sq, pi_post_sq, pi_post_top - floor_t + eps]);
                translate([pi_shelf_x[0], h[1] - pi_shelf_dy, 0])
                    cube([pi_shelf_x[1] - pi_shelf_x[0], 2*pi_shelf_dy, pi_shelf_top - floor_t + eps]);
            }
        else                                    // wall pair: half-round, merged into the wall
            translate([0, 0, floor_t - eps]) {
                translate([h[0], h[1], 0])
                    cylinder(r = pi_wall_standoff_r, h = pi_post_top - floor_t + eps, $fn = arc_fn);
                translate([h[0], h[1] - pi_wall_standoff_r, 0])
                    cube([box_l - wall_t - h[0] + eps, 2*pi_wall_standoff_r, pi_post_top - floor_t + eps]);
            }
    }
}

module holes() {
    // corner bosses
    at_corners() translate([boss_inset, boss_inset, floor_t])
        cylinder(r = boss_hole_r, h = box_h, $fn = arc_fn);
    // PCB posts
    for (p = post_pos) translate([p[0], p[1], floor_t])
        cylinder(r = post_hole_r, h = box_h, $fn = arc_fn);
    // Pi standoffs
    for (h = pi_holes()) translate([h[0], h[1], floor_t])
        cylinder(r = pi_hole_r, h = box_h, $fn = arc_fn);
}

module cutouts() {
    // rectangular cut between the inner Pi standoffs
    translate([pi_cut_x[0], pi_cut_y[0], pi_cut_z])
        cube([pi_cut_x[1] - pi_cut_x[0], pi_cut_y[1] - pi_cut_y[0], box_h]);
    // connector opening in the +X wall
    translate([box_l - wall_t - eps, pi_wall_cut_y[0], pi_wall_cut_z[0]])
        cube([wall_t + 2*eps, pi_wall_cut_y[1] - pi_wall_cut_y[0], pi_wall_cut_z[1] - pi_wall_cut_z[0]]);
    // slot in the -X wall, open to the rim
    translate([-eps, slot_y[0], slot_z])
        cube([wall_t + 2*eps, slot_y[1] - slot_y[0], box_h]);
    // round hole through the -X wall
    translate([-eps, side_hole_y, side_hole_z]) rotate([0, 90, 0])
        cylinder(r = side_hole_r, h = wall_t + 2*eps, $fn = fine_fn);
}

module tester_box() {
    difference() {
        union() {
            tray_body();
            corner_bosses();
            pcb_posts();
            pi_standoffs();
        }
        holes();
        cutouts();
    }
}

translate(stl_frame ? stl_origin : [0, 0, 0]) tester_box();
