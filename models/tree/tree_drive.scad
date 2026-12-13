// Tree drive: MG90S (continuous) -> 14T pinion -> 28T gear on a hollow shaft.
// Slip ring: 5x22 mm through-bore, 6 wires. Its body sits in the bracket; a fixed 5 mm rod
// runs from the base through the slip ring, the shaft and up into the tree. The shaft turns on the rod and
// grips the rotor sleeve; rotor wires go up through the shaft around the rod.
// z = 0 is the bottom of the 40 mm cavity; the scene floor starts at z = cavity_h.
//
// Parts (set `part`):
//   "assembly"  everything in place (preview only)
//   "bracket"   fixed: servo posts + slip-ring cup + rod socket
//   "gear"      28T gear + hollow shaft (its neck runs in the board hole)
//   "pinion"    14T gear that sits on the servo's cross horn
//   "plateau"   60 mm disc above the floor, keyed onto the shaft top
part = "assembly";
cutaway = false;   // assembly only: cut away the front half
show_bracket = true;
show_floor = true;

/* [Space] */
cavity_h  = 40;    // height available under the floor
floor_t   = 10;    // scene board thickness
floor_hole_d = 22.5; // existing hole in the board (~slip ring OD): MEASURE
plateau_gap = 1.5; // plateau underside above the floor

/* [Gears] module 1, 2:1 */
gear_m    = 1;
pinion_z  = 14;
gear_z    = 28;
gear_w    = 6;
centre_d  = gear_m * (pinion_z + gear_z) / 2;   // 21 mm: servo clears the 22 mm slip ring
clr       = 0.1;   // tooth backlash per flank

/* [MG90S] */
servo_l   = 22.8;  // body length
servo_w   = 12.2;  // body width
servo_body_h = 29; // bottom to top of the case (excl. spline)
servo_horn_top = 33.6; // measured: bottom to top of the horn
servo_shaft_off = 5.9; // spline centre from the near end of the body
ear_z     = 15.9;  // underside of the mounting ears
ear_span  = 32.2;
ear_hole_pitch = 27.8;
ear_t     = 2.5;

/* [Cross horn] (small cross, as in the plateau) */
horn_arm_l = 19;   // tip to tip
horn_arm_w = 5.5;
horn_hub_d = 7.5;
horn_t     = 2.2;  // pocket depth in the pinion

/* [Slip ring] 5x22 through-bore 6CH -- MEASURE length + sleeve */
sr_body_d  = 22;   // housing OD (listing)
sr_bore    = 5;    // rotor bore (listing)
sr_body_h  = 20;   // housing length: MEASURE
sr_rotor_d = 8;    // rotor sleeve OD sticking out on top: MEASURE
sr_rotor_h = 2;    // how far the sleeve sticks out: MEASURE
sr_wire_d  = 4;    // stator wire bundle (out the bottom/side)
rotor_wire_hole = 2.6; // 2 holes, 3 rotor wires each

/* [Shaft] */
shaft_od  = 12;
shaft_id  = 9;     // wires around the rod
plug_t    = 3;     // solid part of the shaft above the rotor socket

/* [Rod] fixed axle: base -> slip ring bore -> shaft -> up into the tree */
rod_d     = 5;     // = slip ring bore; smooth steel rod
rod_fix_d = 4.9;   // press fit + glue in the base
rod_run_d = 5.3;   // shaft bushings (and the tree's bore) turning on the rod
rod_above = 40;    // how far the rod goes up into the tree above the plateau: SET
neck_od   = floor_hole_d - 2 * 0.3;  // shaft part running in the board hole
neck_id   = 14;    // wires + less plastic
bush_clr  = 0.3;   // radial clearance in support holes
base_t    = 3;
screw_d   = 3.4;   // foot screws (3 mm wood screws), countersunk from the top
screw_csk_d = 6.5;
wall      = 2;

$fn = 64;

// ---------- derived heights ----------
pinion_bot = servo_horn_top - horn_t;           // 31.4
gear_bot   = pinion_bot;
gear_top   = gear_bot + gear_w;                 // 37.4
sr_top     = base_t + sr_body_h;                // housing stands on the closed base
shaft_bot  = sr_top + 0.3;                      // socket over the rotor sleeve starts here
tower_top  = shaft_bot + 1;                     // thrust collar of the shaft rides on this
collar_h   = 2;
floor_bot  = cavity_h;
plateau_bot = cavity_h + floor_t + plateau_gap;
plateau_t  = 3;
rod_top    = plateau_bot + plateau_t + rod_above; // rod length = rod_top (base underside to tip)
shaft_top  = plateau_bot + plateau_t;
servo_x    = centre_d;                          // servo spline position
assert(gear_top < cavity_h - 1, "gears hit the floor");
echo(str("rod length: ", rod_top, " mm"));
assert(tower_top + collar_h < gear_bot - 0.5, "slip ring too long for the 40 mm");
assert(centre_d - servo_w/2 > sr_body_d/2 + wall + 0.5, "servo hits the slip ring tower");

// ---------- involute gear ----------
function inv(a) = tan(a) - a * PI / 180;
module gear2d(z, m = 1, pa = 20, backlash = 0) {
    rp = m * z / 2; rb = rp * cos(pa); ra = rp + m; rf = rp - 1.25 * m;
    // half tooth angle at the pitch circle, minus backlash
    ht = 90 / z - (backlash / rp) * 180 / PI + inv(pa) * 180 / PI;
    steps = 8;
    amax = acos(rb / ra);
    flank = [for (i = [0:steps]) let(a = amax * i / steps, r = rb / cos(a))
             [r, ht - inv(a) * 180 / PI]];
    union() {
        circle(r = rf);
        for (k = [0:z-1]) rotate(k * 360 / z)
            polygon(concat(
                [[0, 0]],
                [for (p = flank) [p[0] * cos(-p[1]), p[0] * sin(-p[1])]],
                [for (i = [len(flank)-1:-1:0]) let(p = flank[i]) [p[0] * cos(p[1]), p[0] * sin(p[1])]]
            ));
    }
}

module key2d(d) intersection() { circle(d = d); translate([-d/2, -d/2]) square([d, d * 0.9]); }

// ---------- parts ----------
module pinion() {
    difference() {
        linear_extrude(gear_w + horn_t) gear2d(pinion_z, gear_m, backlash = clr);
        // cross horn pocket from below
        translate([0, 0, -0.01]) linear_extrude(horn_t + 0.01) offset(0.15) {
            circle(d = horn_hub_d);
            for (r = [0, 90]) rotate(r) hull() {
                translate([ horn_arm_l/2 - horn_arm_w/2, 0]) circle(d = horn_arm_w * 0.7);
                translate([-horn_arm_l/2 + horn_arm_w/2, 0]) circle(d = horn_arm_w * 0.7);
                circle(d = horn_arm_w);
            }
        }
        cylinder(d = 2.4, h = 50, center = true);   // horn screw
        translate([0, 0, horn_t + 1.5]) cylinder(d = 5, h = 50); // screw head
    }
}
module pinion_placed() translate([servo_x, 0, pinion_bot]) pinion();

module gear_shaft() {
    sock_top = shaft_bot + sr_rotor_h + 0.3;
    web_z = plateau_bot - 3.5;
    difference() {
        union() {
            translate([0, 0, gear_bot]) linear_extrude(gear_w) gear2d(gear_z, gear_m, backlash = clr);
            // lower shaft: rotor socket, plug, up to the gear
            translate([0, 0, shaft_bot]) cylinder(d = shaft_od, h = gear_bot - shaft_bot + 0.01);
            // thrust collar riding on the tower top
            translate([0, 0, tower_top]) cylinder(d = shaft_od + 5, h = collar_h);
            // neck: runs in the board hole (= upper support); keyed where the plateau sits
            translate([0, 0, gear_top - 0.01]) cylinder(d = neck_od, h = plateau_bot - gear_top + 0.01);
            translate([0, 0, plateau_bot - 0.01]) linear_extrude(plateau_t + 0.01) key2d(neck_od);
        }
        // socket over the slip ring rotor sleeve (glue it: this turns the rotor)
        translate([0, 0, shaft_bot - 0.01]) cylinder(d = sr_rotor_d + 0.2, h = sock_top - shaft_bot + 0.01);
        // rod bushing through the plug
        cylinder(d = rod_run_d, h = 200, center = true);
        // rotor wires go up through the plug next to the rod
        for (a = [0, 180]) rotate(a) translate([rod_run_d/2 + rotor_wire_hole/2 - 0.3, 0, sock_top - 1])
            cylinder(d = rotor_wire_hole, h = plug_t + 2);
        // wire bore around the rod, wider in the neck; a web near the top keeps the rod centred
        difference() {
            union() {
                translate([0, 0, sock_top + plug_t]) cylinder(d = shaft_id, h = 100);
                translate([0, 0, gear_top + 1]) cylinder(d1 = shaft_id, d2 = neck_id, h = (neck_id - shaft_id) / 2);
                translate([0, 0, gear_top + 1 + (neck_id - shaft_id) / 2]) cylinder(d = neck_id, h = 100);
            }
            translate([0, 0, web_z]) difference() {
                cylinder(d = neck_id + 1, h = 3);
                for (a = [0:120:240]) rotate(a) translate([(rod_run_d/2 + neck_id/2) / 2 + 0.4, 0, -1]) cylinder(d = 3.6, h = 5);
            }
        }
    }
}

module servo_dummy() {
    // spline at (servo_x, 0); body runs along y so its narrow side faces the shaft
    color("dimgray") translate([servo_x, 0, 0]) {
        translate([-servo_w/2, -servo_shaft_off, 0]) cube([servo_w, servo_l, servo_body_h]);
        translate([-servo_w/2, -servo_shaft_off - (ear_span - servo_l)/2, ear_z]) cube([servo_w, ear_span, ear_t]);
        cylinder(d = 4.8, h = servo_horn_top - horn_t);
        translate([0, 0, servo_horn_top - horn_t]) linear_extrude(horn_t) {
            circle(d = horn_hub_d);
            for (r = [0, 90]) rotate(r) square([horn_arm_l, horn_arm_w * 0.7], center = true);
        }
    }
}

module bracket() {
    tower_od = sr_body_d + 2 * wall + 1;
    ear_y = [-servo_shaft_off + servo_l/2 - ear_hole_pitch/2, -servo_shaft_off + servo_l/2 + ear_hole_pitch/2];
    foot_holes = concat(
        [for (a = [135, 225]) [cos(a), sin(a)] * (tower_od/2 + 5)],
        [for (y = [-servo_shaft_off, -servo_shaft_off + servo_l]) [servo_x + servo_w/2 + wall + 4, y]]);
    difference() {
        union() {
            // base plate: hull of tower foot and servo footprint
            hull() {
                cylinder(d = tower_od + 6, h = base_t);
                translate([servo_x - servo_w/2 - wall, -servo_shaft_off - (ear_span - servo_l)/2, 0])
                    cube([servo_w + 2 * wall, ear_span, base_t]);
            }
            // lugs for the foot screws
            for (h = foot_holes) hull() {
                translate(h) cylinder(d = screw_csk_d + 3, h = base_t);
                translate(h * 0.8) cylinder(d = screw_csk_d + 3, h = base_t);
            }
            // tower: slip ring cup; the shaft collar rests on top
            cylinder(d = tower_od, h = tower_top);
            // ear posts
            for (y = ear_y) translate([servo_x - servo_w/2, y - 3, 0]) cube([servo_w, 6, ear_z]);
        }
        // servo body through the base (it stands on the cavity floor)
        translate([servo_x - servo_w/2 - 0.3, -servo_shaft_off - 0.3, -1]) cube([servo_w + 0.6, servo_l + 0.6, 100]);
        // slip ring housing pocket on the closed base (glue or friction fit)
        translate([0, 0, base_t]) cylinder(d = sr_body_d + 0.3, h = sr_body_h + 0.01);
        translate([0, 0, sr_top]) cylinder(d = shaft_od + 2 * bush_clr, h = 100);
        // rod: pressed + glued into the base
        translate([0, 0, -1]) cylinder(d = rod_fix_d, h = base_t + 2);
        // stator wires: slot in the tower wall, low on the far side from the servo
        translate([-tower_od, -(sr_wire_d + 1)/2, base_t]) cube([tower_od, sr_wire_d + 1, sr_wire_d + 2]);
        // M2 self-tap holes for the ears
        for (y = ear_y) translate([servo_x, y, ear_z - 8]) cylinder(d = 1.6, h = 10);
        // foot screws, countersunk
        for (h = foot_holes) translate(h) {
            translate([0, 0, -1]) cylinder(d = screw_d, h = base_t + 2);
            translate([0, 0, base_t - (screw_csk_d - screw_d) / 2]) cylinder(d1 = screw_d, d2 = screw_csk_d, h = (screw_csk_d - screw_d) / 2 + 0.01);
        }
    }
}

module plateau() {
    difference() {
        cylinder(d = 60, h = plateau_t);
        translate([0, 0, -1]) linear_extrude(plateau_t + 2) offset(0.2) key2d(neck_od);
        for (a = [0:90:270]) rotate(a) translate([22.5, 0, -1]) cylinder(d = 3, h = 10);
        translate([-10, 0, -1]) cylinder(d = 2, h = 10);
    }
}

module floor_slab() {
    color("burlywood", 0.35) translate([0, 0, floor_bot]) difference() {
        translate([-45, -45, 0]) cube([90, 90, floor_t]);
        translate([0, 0, -1]) cylinder(d = floor_hole_d, h = floor_t + 2);
    }
}

module assembly() {
    if (show_bracket) color("seagreen") bracket();
    servo_dummy();
    color("orange") pinion_placed();
    color("tomato") gear_shaft();
    // slip ring dummy (drawn solid: the bore confuses the preview)
    color("deepskyblue") translate([0, 0, base_t]) cylinder(d = sr_body_d, h = sr_body_h);
    color("royalblue") translate([0, 0, sr_top - 0.01]) cylinder(d = sr_rotor_d, h = sr_rotor_h);
    color("silver") cylinder(d = rod_d, h = rod_top);
    if (show_floor) floor_slab();
    color("gold") translate([0, 0, plateau_bot]) plateau();
}

if (part == "pinion") pinion();
else if (part == "gear") gear_shaft();
else if (part == "bracket") bracket();
else if (part == "plateau") plateau();
else if (cutaway) difference() { assembly(); translate([-100, -200, -10]) cube([200, 200, 100]); }
else assembly();
