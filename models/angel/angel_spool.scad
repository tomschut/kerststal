// Angel winch spool for a 180° servo (MG90S / MG996R etc.)
// The servo horn sits in a pocket on the underside; the line winds on the core.
// Open in OpenSCAD, tweak the parameters, F6 render, export STL.

/* [Motion] */
travel       = 60;   // mm the angel should move up/down
servo_angle  = 170;  // usable sweep in degrees (keep a little under 180)

/* [Height budget - servo upright, shaft up] */
envelope_h   = 38;   // max height: servo bottom -> top of spool (absolute max)
horn_top_z   = 33.6; // servo case bottom -> top of the mounted horn (raised centre) (measured)
screw_head_h = 1.5;  // how far the horn screw head sticks up above the horn

/* [Servo horn - measure yours!] */
horn_len     = 35.8; // tip-to-tip of the LONG arms (measured)
horn_len2    = 18.7; // tip-to-tip of the SHORT arms (measured)
horn_tip_w   = 4.5;  // arm width at the tips
horn_hub_w   = 7.5;  // arm width near the centre
horn_hub_d   = 7.5;  // diameter of the round centre boss
horn_thick   = 2.1;  // thickness of the arms (measured)
rib_len      = 10;   // raised rib across the centre, along the long arms (measured ~10)
rib_w        = 7.5;  // rib width (not measured; set to the hub width)
rib_h        = 0.8;  // how far the centre (boss + rib) sticks up above the arms (measured)
horn_total_h = 4.7;  // whole horn: shaft cylinder + arms + raised centre (measured)
cross        = true; // true = 4-arm cross horn, false = 2-arm horn
clearance    = 0.25; // fit tolerance in Z
xy_clear     = 0.3;  // fit tolerance of the horn pocket in X/Y (0.25 slightly tight, 0.5 too loose)
sink_depth   = 4.5;  // spool bottom sits this far below the top of the horn

/* [Spool] */
core_h       = 2.5;  // straight part of the winding groove (line wraps < 1 turn, sits on the bottom flange)
flange_extra = 2.0;  // how far the flanges stick out past the core (radius)
wall         = 1.2;  // bottom flange thickness
top_wall     = 0.8;  // flat rim on top of the 45° top flange
screw_access = 6;    // centre hole so you can reach the horn screw
line_hole    = 1.2;  // hole to tie the fishing line
fillet       = 1.0;  // radius of the inside corners of the groove (where the line runs)
edge_round   = 0.5;  // radius of the outside edges (flange rims)

$fn = 96;

core_d   = max(travel * 360 / (servo_angle * PI), max(horn_len, horn_len2) + 2*xy_clear + 4);
flange_d = core_d + 2*flange_extra;
base_h   = wall;     // bottom flange; horn pocket reaches up into the core
// Top flange underside is a 45° cone (no overhang when printed pocket side down), so it's flange_extra tall
spool_h  = base_h + core_h + flange_extra + top_wall;
echo(str("Core diameter = ", core_d, " mm, flange diameter = ", flange_d, " mm, travel = ",
         core_d * PI * servo_angle / 360, " mm, height = ", spool_h, " mm"));
pocket_h = sink_depth - rib_h;                   // arm slots: spool rests on top of the arms
centre_h = pocket_h + rib_h + clearance;         // raised centre gets play on top
stack_h  = horn_top_z - sink_depth + spool_h;
echo(str("Spool bottom above the bottom of the horn's shaft cylinder = ", horn_total_h - sink_depth, " mm"));
assert(sink_depth < horn_total_h, "Spool would sink past the bottom of the horn");
echo(str("Wall between long arm tip and groove = ", (core_d - horn_len)/2 - xy_clear, " mm"));
echo(str("Stack height (servo bottom -> spool top) = ", stack_h, " mm of ", envelope_h, " mm"));
// roof over the arms; the rib slot and screw head may break through the top (centre bore is open anyway)
assert(spool_h - pocket_h >= 1.0, "Too thin above the horn pocket");
assert(stack_h <= envelope_h, "Servo + horn + spool taller than envelope_h");

// rib slot: if it would leave a roof thinner than 0.8 mm, open it through the top instead
rib_slot_h = (spool_h - centre_h < 0.8) ? spool_h + 1 : centre_h;

module arm(a, len) {
    rotate([0,0,a])
    hull() {
        cylinder(d = horn_hub_w + 2*xy_clear, h = pocket_h);
        translate([len/2 - horn_tip_w/2, 0, 0])
            cylinder(d = horn_tip_w + 2*xy_clear, h = pocket_h);
    }
}

module horn_pocket() {
    translate([0,0,-0.01]) {
        cylinder(d = horn_hub_d + 2*xy_clear, h = rib_slot_h); // round centre / shaft cylinder
        for (a = [0,180]) arm(a, horn_len);
        if (cross) for (a = [90,270]) arm(a, horn_len2);
        // deeper slot for the raised rib along the long arms
        translate([-(rib_len + 2*xy_clear)/2, -(rib_w + 2*xy_clear)/2, 0])
            cube([rib_len + 2*xy_clear, rib_w + 2*xy_clear, rib_slot_h]);
    }
}

// Half cross-section (r, z), turned into the spool with rotate_extrude.
// Every corner is rounded so the line can't catch: concave corners by `fillet`, convex by `edge_round`.
module profile() {
    r0 = screw_access/2; rc = core_d/2; rf = flange_d/2;
    offset(r = edge_round) offset(delta = -edge_round)    // round convex corners
    offset(r = -fillet) offset(delta = fillet)            // round concave corners
    polygon([
        [r0, 0], [rf, 0], [rf, base_h],                   // bottom flange (on the bed)
        [rc, base_h], [rc, base_h + core_h],              // winding core
        [rf, base_h + core_h + flange_extra],             // 45° top flange underside: no overhang
        [rf, spool_h], [r0, spool_h]
    ]);
}

line_z  = base_h + core_h/2;   // where the line leaves the core
line_r2 = 10;                  // where the hole comes out on the top face
module line_hole_cut() {
    p1 = [core_d/2 + 1, line_z - (spool_h - line_z) / (core_d/2 - line_r2)]; // start a bit outside the core
    p2 = [line_r2 - 1, spool_h + (spool_h - line_z) / (core_d/2 - line_r2)]; // end a bit above the top
    v = [p2[0]-p1[0], 0, p2[1]-p1[1]];
    L = norm(v); tilt = acos(v[2]/L);
    translate([p1[0], 0, p1[1]]) rotate([0, -tilt, 0]) cylinder(d = line_hole, h = L, $fn = 24);
    // countersinks where the line enters and leaves, so it never bends over a sharp edge
    translate([core_d/2 + 0.01, 0, line_z]) rotate([0,-90,0]) cylinder(d1 = line_hole + 1.2, d2 = line_hole, h = 0.8, $fn = 24);
    translate([line_r2, 0, spool_h + 0.01]) rotate([180,0,0]) cylinder(d1 = line_hole + 1.2, d2 = line_hole, h = 0.8, $fn = 24);
}

// Turned so the line hole points to +Y (back of the bed): the slicer's "back" seam then lands on the hole
rotate([0,0,45])
difference() {
    rotate_extrude() profile();
    horn_pocket();
    translate([0,0,-1]) cylinder(d = screw_access, h = 100);       // screwdriver access + screw head
    // line hole: from the groove diagonally up to the top face (the horn hub fills the centre at groove height).
    // Thread the line in from the groove, knot it on top. At 45° so it runs between the horn arms.
    rotate([0,0,45]) line_hole_cut();
}
