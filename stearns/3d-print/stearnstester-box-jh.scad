// (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Copilot Fusion Standard).
// License: see LICENSE in the flipchips-tester-hw root. Created 2026-12-19; change history: git.
//
// stearnstester-box-jh.scad - lower half case for the Stearns tester PCB v2
//
// Reverse engineered from
//   https://so-much-stuff.com/pdp8/trunk/3D/FCTester/TesterBox0w-mm.stl
//   (Vince Slyngstad's box; SketchUp source TesterBox0w.skp in the same folder)
// via JH's modified print stearnstester-box-jh.stl (same folder as this file).
// Vince's box contributes walls, corner bosses, Pi Zero standoffs and the port
// cutout; JH added the two centre struts, the Pi shelves and floor recess, the
// IDC rim slot and the round side hole.
//
// The board ../pcb-v2/Stearns-v2.kicad_pcb (152.4 x 152.4 mm) lies component
// side up on the rim and is screwed onto the four corner bosses (H1..H4) and
// the two centre struts (H5, H6). Rim, bosses and struts all end at `pcb_z`.
// Two controller variants, both supported by the same print by default:
//   a) RPi Zero W inside, mounted upside down under the tester PCB; its USB
//      and HDMI ports face the full-height cutout in the +X wall. `pi_z` sets
//      the Pi height; standoffs, shelves and the port cutout follow it.
//   b) external RPi 4; the cable plugs into J3, an angled 2x20 IDC header on
//      the PCB solder side, through the rim slot in the -X wall.
//
// Coordinate frame: origin = outer -X/-Y corner, Z = 0 at the bottom, viewed
// from above. PCB -> box: X = x_kicad - 18.415, Y = 186.69 - y_kicad (KiCad's
// y axis points down); see pcb2box().
//
// Deliberate changes against stearnstester-box-jh.stl (2026-12-20):
//  - centre struts: round body top 24.50 + square 6.35 nub -> body top
//    pcb_z - washer_h with a round washer d 8.0; the old body was 0.9 mm below
//    the PCB while solder pads sit 4.85 mm (H6) / 5.53 mm (H5) from the hole;
//  - struts get a 45-degree foot against breaking at the floor layer joint;
//  - +Y strut at y 127.00 from the PCB (STL: 127.10);
//  - IDC slot sized from J3's body in the PCB file plus clearance
//    (STL slot 26.10..85.10 cut 0.18 mm into the header body);
//  - box 152.40 square (STL: 152.400 x 152.412), clean hole polygons.
// verify_box_scad.py compares against the STL; the items above show up there.

stl_frame = false;              // true: place the model where the STL is (verification)
stl_origin = [-79.40, -83.00, 0];

// ---- variants -----------------------------------------------------------------
with_rpi_zero = true;           // a) Pi Zero standoffs, shelves, floor recess, +X port cutout
with_rpi4_idc = true;           // b) rim slot in the -X wall for J3

// ---- overall box --------------------------------------------------------------
box_l    = 152.40;              // X, = PCB outline (6")
box_w    = 152.40;              // Y
box_h    = 25.40;               // rim height (1")
pcb_z    = box_h;               // PCB underside: rim, corner bosses, strut washers end here
floor_t  = 3.17;                // (1/8")
wall_t   = 2.286;               // (0.09")
corner_r = 2.54;                // outer corner radius, = PCB outline corners

// ---- PCB coordinates (Stearns-v2.kicad_pcb) -------------------------------------
pcb_x0 = 18.415;                // outline left edge (KiCad x)
pcb_y1 = 186.69;                // outline bottom edge (KiCad y)
function pcb2box(p) = [p[0] - pcb_x0, pcb_y1 - p[1]];

// ---- corner bosses: H1..H4 (3.5 mm holes, 3.81 mm from both edges) ---------------
boss_inset  = 3.81;
boss_r      = 2.54;             // round toward the interior, square into the walls
screw_hole_r = 1.52;            // 3.05 mm pilot for the screws through the 3.5 mm PCB holes

// ---- centre struts: H5, H6 --------------------------------------------------------
strut_holes = [[94.62, 59.69], [94.62, 161.29]];   // KiCad coordinates
strut_r    = 8.00;              // sturdy body
strut_foot = 2.00;              // 45-degree foot at the floor joint
washer_r   = 4.00;              // nearest solder pad edge 4.85 mm (H6: R3) -> 0.85 mm margin
washer_h   = 3.00;              // clearance for lead stubs and solder fillets

// ---- variant b: J3 = angled IDC 2x20 on the solder side ---------------------------
j3_body_y  = [102.09, 160.77];  // KiCad y range of J3's body (B.Fab)
idc_body_h = 9.00;              // body height below the PCB
idc_clear  = 0.40;              // clearance around the body, in Y and Z

// ---- variant a: Raspberry Pi Zero W, upside down ----------------------------------
pi_z = 12.70;                   // height of the Pi board = standoff tops above the box bottom
pi_board_t = 1.60;              // Pi PCB thickness (space check only)
pi_hole_r  = 1.25;              // 2.5 mm holes, down to the floor
pi_hole_dx = 22.94;             // Pi Zero hole pattern 23 x 58
pi_hole_dy = 58.00;
pi_hole0   = [124.00, box_w/2 - pi_hole_dy/2];     // -X/-Y hole
pi_post_sq = 6.35;              // square standoffs at the two inner holes
pi_wall_standoff_r = 3.17;      // half-round standoffs merged into the +X wall
pi_shelf_x  = [115.10, 127.10]; // shelves beside the inner standoffs
pi_shelf_dy = 8.90;             // shelf half length around the hole Y
pi_shelf_dz = -1.70;            // shelf top relative to pi_z
// Floor recess between the inner standoffs (0.37 mm deep); also clips the
// shelves and standoffs at y = 49.8 / 102.8.
pi_cut_x = [108.60, 128.60];
pi_cut_y = [49.80, 102.80];
pi_cut_z = 2.80;
// Port cutout in the +X wall (spans exactly between the wall standoffs).
pi_port_y  = [50.38, 102.03];
pi_port_dz = [-6.33, 2.79];     // relative to pi_z

// ---- round hole through the -X wall --------------------------------------------
side_hole_y = 139.76;
side_hole_z = 7.25;
side_hole_r = 2.25;             // 4.5 mm

// ---- rendering --------------------------------------------------------------------
arc_fn  = 24;
fine_fn = 128;
eps = 0.01;

// ---- derived values and sanity checks ----------------------------------------------
strut_pos = [for (h = strut_holes) pcb2box(h)];
j3_box_y  = [pcb_y1 - j3_body_y[1], pcb_y1 - j3_body_y[0]];
slot_y    = [j3_box_y[0] - idc_clear, j3_box_y[1] + idc_clear];
slot_z    = pcb_z - idc_body_h - idc_clear;
pi_port_z = [pi_z + pi_port_dz[0], pi_z + pi_port_dz[1]];

assert(washer_r < 4.85, "washer reaches the solder pads around H6");
assert(pi_port_z[0] > floor_t, "pi_z too low: port cutout reaches the floor");
assert(pi_z + pi_board_t + washer_h <= pcb_z, "pi_z too high: Pi touches the tester PCB solder side");
echo(strut_pos = strut_pos, slot_y = slot_y, slot_z = slot_z, pi_port_z = pi_port_z);

// ====================================================================================

module rounded_rect(size, r) {
    hull() for (x = [r, size[0]-r], y = [r, size[1]-r])
        translate([x, y]) circle(r = r, $fn = arc_fn);
}

// Boss in the -X/-Y corner, 2D: square toward the walls, round toward the interior.
module corner_boss_2d() {
    c = [boss_inset, boss_inset];
    translate(c) circle(r = boss_r, $fn = arc_fn);
    translate([c[0] - boss_r, c[1] - boss_r]) square([2*boss_r, boss_r]);
    translate([c[0] - boss_r, c[1] - boss_r]) square([boss_r, 2*boss_r]);
}

module at_corners() {
    for (mx = [0, 1], my = [0, 1])
        translate([mx*box_l, my*box_w, 0]) mirror([mx, 0, 0]) mirror([0, my, 0]) children();
}

function pi_holes() = [for (i = [0, 1], j = [0, 1])
    [pi_hole0[0] + i*pi_hole_dx, pi_hole0[1] + j*pi_hole_dy]];

module tray_body() {
    difference() {
        linear_extrude(pcb_z) rounded_rect([box_l, box_w], corner_r);
        translate([wall_t, wall_t, floor_t])
            cube([box_l - 2*wall_t, box_w - 2*wall_t, pcb_z]);
    }
}

module corner_bosses() {
    at_corners() linear_extrude(pcb_z) corner_boss_2d();
}

// Body + foot from the floor, washer up to the PCB underside.
module pcb_struts() {
    for (p = strut_pos) translate([p[0], p[1], floor_t - eps]) {
        cylinder(r1 = strut_r + strut_foot, r2 = strut_r, h = strut_foot + eps, $fn = fine_fn);
        cylinder(r = strut_r, h = pcb_z - washer_h - floor_t + eps, $fn = fine_fn);
        cylinder(r = washer_r, h = pcb_z - floor_t + eps, $fn = fine_fn);
    }
}

module pi_standoffs() {
    for (h = pi_holes()) translate([0, 0, floor_t - eps]) {
        if (h[0] < pi_hole0[0] + pi_hole_dx/2) {           // inner pair
            translate([h[0] - pi_post_sq/2, h[1] - pi_post_sq/2, 0])
                cube([pi_post_sq, pi_post_sq, pi_z - floor_t + eps]);
            translate([pi_shelf_x[0], h[1] - pi_shelf_dy, 0])
                cube([pi_shelf_x[1] - pi_shelf_x[0], 2*pi_shelf_dy, pi_z + pi_shelf_dz - floor_t + eps]);
        } else {                                            // wall pair
            translate([h[0], h[1], 0])
                cylinder(r = pi_wall_standoff_r, h = pi_z - floor_t + eps, $fn = arc_fn);
            translate([h[0], h[1] - pi_wall_standoff_r, 0])
                cube([box_l - wall_t - h[0] + eps, 2*pi_wall_standoff_r, pi_z - floor_t + eps]);
        }
    }
}

module holes() {
    at_corners() translate([boss_inset, boss_inset, floor_t])
        cylinder(r = screw_hole_r, h = pcb_z, $fn = arc_fn);
    for (p = strut_pos) translate([p[0], p[1], floor_t])
        cylinder(r = screw_hole_r, h = pcb_z, $fn = arc_fn);
    if (with_rpi_zero)
        for (h = pi_holes()) translate([h[0], h[1], floor_t])
            cylinder(r = pi_hole_r, h = pcb_z, $fn = arc_fn);
}

module cutouts() {
    if (with_rpi_zero) {
        translate([pi_cut_x[0], pi_cut_y[0], pi_cut_z])
            cube([pi_cut_x[1] - pi_cut_x[0], pi_cut_y[1] - pi_cut_y[0], pcb_z]);
        translate([box_l - wall_t - eps, pi_port_y[0], pi_port_z[0]])
            cube([wall_t + 2*eps, pi_port_y[1] - pi_port_y[0], pi_port_z[1] - pi_port_z[0]]);
    }
    if (with_rpi4_idc)
        translate([-eps, slot_y[0], slot_z])
            cube([wall_t + 2*eps, slot_y[1] - slot_y[0], pcb_z]);
    translate([-eps, side_hole_y, side_hole_z]) rotate([0, 90, 0])
        cylinder(r = side_hole_r, h = wall_t + 2*eps, $fn = fine_fn);
}

module tester_box() {
    difference() {
        union() {
            tray_body();
            corner_bosses();
            pcb_struts();
            if (with_rpi_zero) pi_standoffs();
        }
        holes();
        cutouts();
    }
}

translate(stl_frame ? stl_origin : [0, 0, 0]) tester_box();
