// Firebrat case: LilyGO T-Display-S3 + Adafruit MLX90640 breakout + a small LiPo.
// OpenSCAD 2021.01 or later. Parametric: measure your parts and change the numbers below.
//
// Layout, from the back (z = 0) to the front:
//   back wall, with the sensor window
//   one layer: the battery (USB end) beside the MLX90640 board (far end), sensor facing out the back
//   the T-Display-S3, display up, resting on two side rails
//   the lid: a frame whose skirt holds the board's edges down; the whole front of the board is open
//
// Render one part at a time:  openscad -D 'part="body"' -o body.stl firebrat_case.scad
// part = "body" | "lid" | "all" (both, laid out to print) | "assembled" (preview only)
part = "all";

/* [Print] */
wall  = 2.0;    // side and back walls
lid_t = 1.6;    // lid plate
clr   = 0.4;    // clearance around each part
fit   = 0.25;   // lid skirt to body gap (per side); lower for a tighter press fit
r_out = 3.0;    // outside corner radius

/* [T-Display-S3] (from LilyGO's dimensions/t-display-s3-full.stp) */
board_l     = 62.0;   // along the USB axis
board_w     = 26.3;
board_pcb   = 1.2;
board_above = 3.5;    // display glass and front parts, above the PCB
board_below = 4.6;    // USB-C, battery and I2C connectors, below the PCB
usb_w       = 9.6;    // USB-C opening (the plug overmold needs the recess below)
usb_h       = 3.8;
usb_recess  = [12.5, 7.0, 1.2];  // outside counterbore for the cable's overmold

/* [MLX90640 breakout] (Adafruit 4407 / 4469: 25.7 x 17.7 mm; check the hole spacing on yours) */
mlx_l        = 25.7;
mlx_w        = 17.7;
mlx_pcb      = 1.6;
mlx_top      = 3.0;            // STEMMA QT connectors on the side away from the sensor
mlx_holes    = [20.3, 12.7];   // M2.5 mounting-hole spacing (long, short). MEASURE
mlx_pilot    = 2.2;            // self-tapping M2.5 into the standoffs
can_d        = 9.2;            // TO-39 sensor can
can_h        = 4.6;            // can height above the breakout's PCB
sensor_off   = [0, 0];         // sensor centre relative to the board centre (long, short)
fov_half     = 40;             // window flare half-angle: 40 for the 55 deg sensor, 62 for 110 deg

/* [Battery] (an 800 mAh flat LiPo is typically about 45 x 30 x 8; MEASURE yours) */
batt = [45, 30, 8];            // length (along the case), width, thickness

$fn = 48;

// ---- derived ----
gap      = 1.6;                                   // divider between battery and sensor
mlx_so   = can_h - 0.4;                           // standoff height: the can top sits just inside the back wall
layer_h  = max(batt[2], mlx_so + mlx_pcb + mlx_top);
in_l     = max(board_l, batt[0] + gap + mlx_w) + 2 * clr;
in_w     = max(board_w, batt[1], mlx_l) + 2 * clr;
pcb_z    = wall + layer_h + 0.8 + board_below;    // underside of the T-Display-S3 PCB
top_z    = pcb_z + board_pcb + board_above;       // front of the display glass
skirt_d  = 1.5;                                   // lid skirt depth below the rim
body_h   = top_z + skirt_d;
out_l    = in_l + 2 * wall;
side_gap = (in_w - board_w) / 2;                  // space beside the board, each side
rail_w   = side_gap + 1.0;                        // rails reach 1 mm under the board's edge
usb_zc   = pcb_z - 1.6;                           // USB-C centre: the port hangs below the PCB
lip      = 1.0;                                   // how far the lid's window frame overlaps the board
out_w    = in_w + 2 * wall;
mlx_c    = [wall + in_l - clr - mlx_w / 2, wall + in_w / 2];      // MLX centre (x, y)
sens_c   = [mlx_c[0] + sensor_off[1], mlx_c[1] + sensor_off[0]];

echo(str("Firebrat case outside: ", out_l, " x ", out_w, " x ", body_h + lid_t, " mm"));

module rbox(l, w, h, r) {
    hull() for (x = [r, l - r], y = [r, w - r]) translate([x, y, 0]) cylinder(r = r, h = h);
}

module body() {
    difference() {
        rbox(out_l, out_w, body_h, r_out);
        // cavity
        translate([wall, wall, wall]) rbox(in_l, in_w, body_h, max(0.5, r_out - wall));
        // USB-C at the x = 0 end, centred on the board, below its PCB
        translate([-1, out_w / 2 - usb_w / 2, usb_zc - usb_h / 2]) cube([wall + 2, usb_w, usb_h]);
        translate([-0.01, out_w / 2 - usb_recess[0] / 2, usb_zc - usb_recess[1] / 2])
            cube([usb_recess[2], usb_recess[0], usb_recess[1]]);
        // sensor window: a flared hole in the back wall
        translate([sens_c[0], sens_c[1], -0.01])
            cylinder(d1 = can_d + 0.6 + 2 * wall * tan(fov_half), d2 = can_d + 0.6, h = wall + 0.02);
    }
    // side rails the board rests on (45 deg underside, so they print without support),
    // and guides beside it up to the glass, so it sits centred under the lid's window
    for (side = [0, 1]) {
        y0 = side == 0 ? wall : wall + in_w;
        s  = side == 0 ? 1 : -1;
        translate([wall, y0, pcb_z])
            rotate([90, 0, 90]) linear_extrude(in_l)
                polygon([[0, 0], [s * rail_w, 0], [0, -rail_w]]);
        if (side_gap > 0.6)
            translate([wall, side == 0 ? wall : wall + in_w - (side_gap - 0.2), pcb_z])
                cube([in_l, side_gap - 0.2, top_z - pcb_z]);
    }
    // end filler, so a board shorter than the cavity stays against the USB opening
    if (in_l - clr - board_l > 0.8)
        translate([wall + clr + board_l + 0.3, wall, pcb_z]) cube([in_l - clr - board_l - 0.3, in_w, top_z - pcb_z]);
    // divider between battery and sensor (half height: cables pass over it)
    translate([wall + in_l - 2 * clr - mlx_w - gap + 0.2, wall, wall]) cube([1.2, in_w, layer_h * 0.5]);
    // MLX90640 standoffs, the board turned so its long side runs across the case
    for (dx = [-1, 1], dy = [-1, 1])
        translate([mlx_c[0] + dx * mlx_holes[1] / 2, mlx_c[1] + dy * mlx_holes[0] / 2, wall])
            difference() {
                cylinder(d = 4.6, h = mlx_so);
                translate([0, 0, 0.6]) cylinder(d = mlx_pilot, h = mlx_so);
            }
}

module lid() {
    // the window is the board less a 1 mm frame, so the frame holds the board down
    win_l = board_l - 2 * lip;
    win_w = board_w - 2 * lip;
    difference() {
        union() {
            rbox(out_l, out_w, lid_t, r_out);
            // skirt: fits inside the rim and presses on the board's edges
            translate([wall + fit, wall + fit, lid_t])
                rbox(in_l - 2 * fit, in_w - 2 * fit, skirt_d, max(0.5, r_out - wall));
        }
        translate([wall + clr + lip, (out_w - win_w) / 2, -1])
            rbox(win_l, win_w, lid_t + skirt_d + 2, 0.8);
    }
}

if (part == "body") body();
else if (part == "lid") lid();
else if (part == "all") { body(); translate([0, out_w + 6, 0]) lid(); }
else if (part == "assembled") {
    body();
    color("orange", 0.6) translate([0, out_w, body_h + lid_t]) rotate([180, 0, 0]) lid();
}
