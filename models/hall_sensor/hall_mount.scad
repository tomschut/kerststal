// Holder for the snowman's home sensor (A3144 hall switch, TO-92), looking UP at a magnet under
// the snowman. Fixed height: the sensor's printed face is sensor_h above the floor.
// The A3144 lies flat, printed face UP, flush with the top; its legs go out the back into a
// channel that runs down to the floor. Magnet: south pole DOWN (the A3144 only reacts to south
// facing its printed face). Glue or screw the foot down.

sensor_h = 15;          // height of the sensor face above the floor

/* [Foot] */
foot_w = 34; foot_d = 26; foot_t = 2.4;

/* [Block] */
blk = [12, 14];         // X, Y of the block that carries the sensor

/* [Sensor A3144 TO-92] */
s_w = 4.3; s_l = 5.5; s_t = 3.2;   // body width (flat face), length (without legs), thickness
leg_w = 3.8; leg_d = 2.2;           // channel for the legs / wires

$fn = 32;
e = 0.01;

module holder()
{
    difference() {
        union() {
            translate([-foot_w / 2, -foot_d / 2, 0]) cube([foot_w, foot_d, foot_t]);
            translate([-blk[0] / 2, -blk[1] / 2, 0]) cube([blk[0], blk[1], sensor_h]);
        }
        // sensor pocket, printed face up, flush with the top; legs point to +Y
        translate([-s_w / 2, -blk[1] / 2 + 1.6, sensor_h - s_t]) cube([s_w, s_l, s_t + e]);
        // legs: from the pocket out of the +Y side of the block
        translate([-leg_w / 2, -blk[1] / 2 + 1.6 + s_l - e, sensor_h - s_t - 0.4])
            cube([leg_w, blk[1], s_t + 0.4 + e]);
        // wire channel down the +Y face, out over the foot
        translate([-leg_w / 2, blk[1] / 2 - leg_d, foot_t]) cube([leg_w, leg_d + e, sensor_h]);
        translate([-leg_w / 2, blk[1] / 2 - leg_d, foot_t - 1.2]) cube([leg_w, foot_d, 1.2 + e]);
        // countersunk screw holes, in case you'd rather screw than glue it
        for (x = [-1, 1]) translate([x * (foot_w / 2 - 4.5), 0, -e]) {
            cylinder(d = 3.4, h = foot_t + 2 * e);
            translate([0, 0, foot_t - 1.6]) cylinder(d1 = 3.4, d2 = 6.6, h = 1.6 + 2 * e);
        }
    }
}

holder();
