// The Simpsons TV - enclosure for the ESP32-4848S040 (Guition 4" 480x480 board).
//
// Frame: x = right as seen from the front, y = depth (front face at y = 0),
// z = up. x = 0 is the middle of the screen, z = 0 the bottom of the cabinet.
// All sizes in mm.

part = "assembly"; // [assembly, exploded, body, screen_frame, knob, grille, back, antenna_box, box_window, box_buttons, antenna_left, antenna_right, antenna_balls, legs, coupon]

/* [Board - check against yours] */
board = 86;            // square stock shell, width and height
board_t = 12;          // glass to the back of the stock rear cover
// Port centres measured from the bottom edge of the board, with the ports on
// the LEFT as seen from the front.
usb_up = 50.5;
button_up = 42;
tf_up = 22.5;
port_depth = 7;        // port centres behind the glass

/* [Screen] */
window = [71.5, 54.5]; // visible CRT window, 4:3
window_curve = 350;    // radius of the bulged CRT edges
screen_offset = [0, 0]; // [right, up] if the picture is off-centre

/* [Speaker - on the back cover] */
speaker_d = 28;

/* [Fit] */
fit = 0.4;             // clearance around the board, per side
play = 0.15;           // clearance for inserts, per side
pilot_d = 2.6;         // for M3 x 10 countersunk self-tapping screws

/* [Hidden] */
$fn = 64;
wall = 2;
left = 46;             // cabinet edge left of the screen centre
right = 70;            // cabinet edge right of it (knob side)
H = 92;
D = 48;
plate_t = 2.5;
shell_d = D - plate_t;
zc = H / 2;            // screen centre
glass_y = 6;
board_z0 = zc - board / 2;
frame = [85, 68];      // blue screen surround, visible size
flange = [87.6, 74];
knob_x = 56;
knob_z = [zc + 22, zc + 5];
knob_d = 13.5;
grille = [11, 27];
grille_z = zc - 23.5;
boss = [[right - 5, 6], [right - 5, H - 6], [5 - left, 6], [5 - left, H - 6]];
left_boss_y = 30;      // the left bosses start behind the board
peg_z = [board_z0 + 10, board_z0 + board - 10]; // clear of the screw bosses
leg_at = [[-35, 9], [-35, D - 9], [right - 11, 9], [right - 11, D - 9]];
leg_h = 10;
box = [62, 30, 13];    // antenna box
box_x = -4;
box_y = 8;
box_window_x = -17;
box_button_x = [12, 21];
dome = [12, 10];       // radius, height
ant_d = 3.2;
ball_d = 11;
ant_left = [[-6, 8.5], [-18, 15], [-13, 28], [-25, 40], [-31, 55]];
ant_right = [[6, 8.5], [11, 17], [22, 14], [25, 25], [37, 29], [41, 35]];

purple = [0.70, 0.55, 0.80];
dark_blue = [0.12, 0.14, 0.62];
light_blue = [0.24, 0.52, 0.88];

// ---------------------------------------------------------------- helpers

// Extrudes a front-view (x, z) profile from depth y0 to y1.
module ext(y0, y1) translate([0, y1, 0]) rotate([90, 0, 0]) linear_extrude(y1 - y0) children();
module at(z, x = 0) translate([x, z]) children();
module rrect(w, h, r) offset(r) square([w - 2 * r, h - 2 * r], center = true);
module outline(inset = 0) translate([-left + inset, inset])
    translate([(left + right) / 2 - inset, H / 2 - inset])
        rrect(left + right - 2 * inset, H - 2 * inset, max(5 - inset, 1.5));

// Rectangle with the slightly bulged edges of a picture tube.
module crt(w, h, r = 4) offset(r) offset(-r) intersection() {
    R = window_curve;
    translate([0, h / 2 - R]) circle(R, $fn = 720);
    translate([0, R - h / 2]) circle(R, $fn = 720);
    translate([w / 2 - R, 0]) circle(R, $fn = 720);
    translate([R - w / 2, 0]) circle(R, $fn = 720);
}

// ---------------------------------------------------------------- cabinet

// Where a boss joins the two walls of its corner.
function boss_corner(b) = [b[0] > 0 ? right - 2.2 : 2.2 - left, b[1] > H / 2 ? H - 2.2 : 2.2];

module boss_2d(b, grow = 0) hull() {
    at(b[1], b[0]) circle(d = 7 + 2 * grow);
    translate(boss_corner(b)) square(1 + 2 * grow, center = true);
}

// The right bosses run from the front wall. The left ones must leave room for
// the board, so they grow out of the corner on a 45 degree ramp.
module boss_blank(b, grow = 0)
    if (b[0] > 0) ext(wall - 0.1, shell_d + grow) boss_2d(b, grow);
    else {
        ext(left_boss_y, shell_d + grow) boss_2d(b, grow);
        hull() {
            ext(left_boss_y, left_boss_y + 0.01) boss_2d(b, grow);
            ext(left_boss_y - 9, left_boss_y - 8.99) translate(boss_corner(b))
                square(1, center = true);
        }
    }

// Pads that centre the board vertically; they start on the front wall so they
// print without support.
module locators() {
    for (x = [-25, 25]) {
        translate([x - 2, wall - 0.1, wall - 0.1]) cube([4, 12, board_z0 - fit - wall + 0.1]);
        translate([x - 2, wall - 0.1, board_z0 + board + fit])
            cube([4, 12, H - wall - board_z0 - board - fit + 0.1]);
    }
}

module port_hole(up, along, deep)
    translate([-left - 2, glass_y + port_depth, board_z0 + up]) rotate([0, 90, 0])
        linear_extrude(wall + 4) rrect(along, deep, 1.5);

module ports() {
    port_hole(usb_up, 13, 8);  // USB-C, sized for the cable's moulded plug
    port_hole(tf_up, 15, 5);   // microSD
    translate([-left - 2, glass_y + port_depth, board_z0 + button_up]) rotate([0, 90, 0])
        cylinder(d = 3.5, h = wall + 4);
    // Finger scoop to reach the microSD card
    translate([-left - 3.8, glass_y + port_depth, board_z0 + tf_up]) scale([1, 1, 1.3]) sphere(d = 10);
}

module grille_slots(y0, y1) for (i = [-1, 0, 1])
    ext(y0, y1) at(grille_z, knob_x + i * 3.2) rrect(1.6, grille[1] - 6, 0.7);

module body() {
    difference() {
        union() {
            difference() {
                hull() {
                    ext(0, 0.01) outline(1.5);
                    ext(1.5, shell_d) outline();
                }
                ext(wall, shell_d + 1) outline(wall);
            }
            for (b = boss) boss_blank(b);
            locators();
        }
        // screen surround
        ext(-1, wall + 0.01) at(zc) rrect(frame[0] + 2 * play, frame[1] + 2 * play, 7);
        // knobs
        for (z = knob_z) {
            ext(-1, 0.6) at(z, knob_x) circle(d = knob_d + 2.4);
            ext(-1, wall + 1) at(z, knob_x) circle(d = 5 + 2 * play);
        }
        // speaker grille
        ext(-1, 1.2) at(grille_z, knob_x) rrect(grille[0] + 2 * play, grille[1] + 2 * play, 1.5);
        grille_slots(0, wall + 1);
        ports();
        for (b = boss) {
            ext(shell_d - 10, shell_d + 1) at(b[1], b[0]) circle(d = pilot_d);
            translate([b[0], shell_d - 1, b[1]]) rotate([-90, 0, 0])
                cylinder(d1 = pilot_d, d2 = 3.2, h = 1.01);
        }
        // seat for the antenna box and holes for the legs
        translate([box_x - box[0] / 2 - play, box_y - play, H - 0.6])
            cube([box[0] + 2 * play, box[1] + 2 * play, 2]);
        for (p = leg_at) translate([p[0], p[1], -1]) cylinder(d = 4 + 2 * play, h = wall + 2);
    }
}

// ----------------------------------------------------- blue screen surround

// Goes in from behind: the front wall holds the wider rear part, and the rear
// face sits against the board.
module screen_frame() {
    difference() {
        union() {
            ext(-0.8, wall + 0.01) at(zc) rrect(frame[0], frame[1], 7);
            ext(wall, glass_y) at(zc) rrect(flange[0], flange[1], 3);
        }
        // tube-shaped recess
        hull() {
            ext(-2, -0.8) at(zc) crt(frame[0] - 5, frame[1] - 5, 8);
            ext(-0.8, -0.79) at(zc) crt(frame[0] - 5, frame[1] - 5, 8);
            ext(glass_y - 1.2, glass_y - 1.19) at(zc + screen_offset[1], screen_offset[0])
                crt(window[0], window[1]);
        }
        ext(glass_y - 1.3, glass_y + 1) at(zc + screen_offset[1], screen_offset[0])
            crt(window[0], window[1]);
    }
}

// ---------------------------------------------------------- knobs and grille

module knob_shape() difference() {
    hull() {
        ext(-4.4, -4.39) circle(d = knob_d - 1.6);
        ext(-3.6, 0.6) circle(d = knob_d);
    }
    ext(-5, -3.2) rotate(-20) rrect(2, knob_d - 3, 0.9);
}

module knob() {
    knob_shape();
    ext(0.5, 3) circle(d = 5);
}

module knobs() for (z = knob_z) translate([knob_x, 0, z]) knob();

module grille_insert() difference() {
    ext(-1.2, 1.2) at(grille_z, knob_x) rrect(grille[0], grille[1], 1.5);
    grille_slots(-2, 2);
}

// -------------------------------------------------------------- back cover

module speaker_slots() for (i = [-3 : 3])
    let (half = sqrt(max(0, pow(speaker_d / 2 - 2, 2) - pow(i * 3.5, 2))))
        ext(shell_d - 1, D + 1) at(zc - 8 + i * 3.5, 6) rrect(2 * half, 1.8, 0.8);

// Stops the board sliding away from its ports: a finger beside its right edge,
// carried by a web from the standoff.
module board_stop(z) {
    edge = board / 2 + fit;
    back_y = glass_y + board_t + 0.2;
    translate([36.5, back_y, z - 1]) cube([edge + 1 - 36.5, shell_d - back_y + 0.01, 2]);
    translate([0, 0, z - 2]) linear_extrude(4) polygon([
        [edge, back_y + 1], [edge, back_y - 4], [edge + 1, back_y - 5],
        [edge + 1.5, back_y - 5], [edge + 1.5, back_y + 1]]);
}

module back() {
    difference() {
        union() {
            ext(shell_d, D) outline();
            difference() { // locating lip
                ext(shell_d - 1.5, shell_d + 0.01) difference() {
                    outline(wall + 0.25);
                    outline(wall + 1.45);
                }
                for (b = boss) boss_blank(b, 0.4);
            }
            // pegs that hold the stock rear cover (0.2 mm left for foam tape)
            for (x = [-36.5, 36.5], z = peg_z)
                ext(glass_y + board_t + 0.2, shell_d + 0.01) at(z, x) circle(d = 7);
            for (z = peg_z) board_stop(z);
            // speaker seat
            ext(shell_d - 5, shell_d + 0.01) at(zc - 8, 6) difference() {
                circle(d = speaker_d + 3.4);
                circle(d = speaker_d + 0.4);
                square([8, speaker_d + 8], center = true); // wire gap
            }
        }
        for (b = boss) translate([b[0], 0, b[1]]) {
            translate([0, shell_d - 3, 0]) rotate([-90, 0, 0]) cylinder(d = 3.4, h = 10);
            translate([0, D - 1.7, 0]) rotate([-90, 0, 0]) cylinder(d1 = 3.4, d2 = 6.4, h = 1.71);
        }
        speaker_slots();
        for (x = [-30 : 6 : 30]) ext(shell_d - 1, D + 1) at(H - 18, x) rrect(2.4, 14, 1);
    }
}

// ------------------------------------------------------- antenna box on top

module ant_hole(path) {
    d = path[1] - path[0];
    translate([box_x + path[0][0], box_y + box[1] / 2, H - 0.6 + box[2] + path[0][1]])
        rotate([0, -atan2(d[1], d[0]), 0])
            translate([-6.6, -(ant_d + 0.25) / 2, -(ant_d + 0.25) / 2])
                cube([9, ant_d + 0.25, ant_d + 0.25]);
}

module antenna_box() {
    z0 = H - 0.6;
    difference() {
        union() {
            translate([box_x, box_y + box[1] / 2, z0]) linear_extrude(box[2])
                rrect(box[0], box[1], 2);
            translate([box_x, box_y + box[1] / 2, z0 + box[2]]) intersection() {
                scale([1, 1, dome[1] / dome[0]]) sphere(r = dome[0]);
                translate([-dome[0], -dome[0], 0]) cube([2 * dome[0], 2 * dome[0], dome[1] + 1]);
            }
        }
        ext(box_y - 1, box_y + 0.8) at(z0 + box[2] / 2, box_x + box_window_x) rrect(20.3, 6.8, 1);
        for (x = box_button_x) ext(box_y - 1, box_y + 0.8) at(z0 + box[2] / 2, box_x + x)
            circle(d = 5 + 2 * play);
        ant_hole(ant_left);
        ant_hole(ant_right);
    }
}

module box_window() ext(box_y - 0.8, box_y + 0.8)
    at(H - 0.6 + box[2] / 2, box_x + box_window_x) rrect(20, 6.5, 1);

module box_buttons() for (x = box_button_x)
    ext(box_y - 1.2, box_y + 0.8) at(H - 0.6 + box[2] / 2, box_x + x) circle(d = 5);

// ----------------------------------------------------------------- antennas

// Flat zig-zag wire in the (x, z) plane of the box top, centred on y = 0.
module wire_2d(path) {
    for (i = [0 : len(path) - 2]) hull() for (p = [path[i], path[i + 1]])
        translate(p) circle(d = ant_d, $fn = 24);
    // square tab that plugs into the dome
    d = path[1] - path[0];
    translate(path[0]) rotate(atan2(d[1], d[0])) translate([-6, -ant_d / 2]) square([6.5, ant_d]);
}

module antenna(path) ext(-ant_d / 2, ant_d / 2) wire_2d(path);

// Flattened underneath, with a socket for the wire tip.
module ball(path) {
    n = len(path);
    d = path[n - 1] - path[n - 2];
    tip = path[n - 1];
    translate([tip[0], 0, tip[1]]) rotate([0, 90 - atan2(d[1], d[0]), 0]) ball_shape();
}

module ball_shape() difference() {
    intersection() {
        sphere(d = ball_d);
        translate([-ball_d, -ball_d, -ball_d * 0.4]) cube(2 * ball_d);
    }
    translate([-(ant_d + 0.2) / 2, -(ant_d + 0.2) / 2, -ball_d])
        cube([ant_d + 0.2, ant_d + 0.2, ball_d + ant_d / 2 + 0.2]);
}

module antennas() translate([box_x, box_y + box[1] / 2, H - 0.6 + box[2]]) {
    antenna(ant_left);
    antenna(ant_right);
    ball(ant_left);
    ball(ant_right);
}

// --------------------------------------------------------------------- legs

module leg() {
    translate([0, 0, -leg_h]) cylinder(d1 = 6, d2 = 9.5, h = leg_h);
    translate([0, 0, -0.01]) cylinder(d = 4, h = 1.8);
}

module legs() for (p = leg_at) translate([p[0], p[1], 0]) leg();

// ------------------------------------------------------------ preview helpers

module board_dummy() {
    color([0.75, 0.75, 0.77]) ext(glass_y + 0.02, glass_y + board_t) at(zc) rrect(board, board, 4);
    color([0.36, 0.73, 0.93]) ext(glass_y - 0.1, glass_y + 0.02) at(zc) square([72, 68], center = true);
    color("white") for (c = [[-24, 17, 1], [21, 20, 0.8], [26, -13, 1], [-19, -17, 0.9], [2, 22, 0.6]])
        ext(glass_y - 0.15, glass_y - 0.1) translate([c[0], zc + c[1]]) scale(c[2]) {
            circle(4); translate([5, -1]) circle(3.2); translate([-5, -1.5]) circle(2.8);
        }
    color([1, 0.83, 0.1]) for (l = [["SIMPSONS", 0, 9], ["TV", -13, 11]])
        ext(glass_y - 0.3, glass_y - 0.15) at(zc + l[1])
            text(l[0], size = l[2], font = "Arial:style=Bold", halign = "center", valign = "center");
}

module assembly(gap = 0) {
    translate([0, gap * 0, 0]) color(purple) body();
    translate([0, gap * 2.6, 0]) color(dark_blue) screen_frame();
    translate([0, -gap, 0]) color(light_blue) {
        knobs();
        grille_insert();
    }
    translate([0, gap * 4.2, 0]) board_dummy();
    translate([0, gap * 5.8, 0]) color(purple) back();
    translate([0, 0, gap]) color(dark_blue) antenna_box();
    translate([0, -gap, gap]) color(light_blue) {
        box_window();
        box_buttons();
    }
    translate([0, 0, gap * 1.8]) color(dark_blue) antennas();
    translate([0, 0, -gap * 0.6]) color(dark_blue) legs();
}

// ------------------------------------------------- output (print oriented)

module front_down(y_min) translate([0, 0, -y_min]) rotate([90, 0, 0]) children();

if (part == "assembly") assembly();
else if (part == "exploded") assembly(30);
else if (part == "body") rotate([90, 0, 0]) body();
else if (part == "screen_frame") // rear face down
    translate([0, 0, glass_y]) rotate([-90, 0, 0]) screen_frame();
else if (part == "knob") // face down; print two
    translate([0, 0, 4.4]) rotate([90, 0, 0]) knob();
else if (part == "grille") translate([-knob_x, grille_z, 1.2]) rotate([90, 0, 0]) grille_insert();
else if (part == "back") translate([0, 0, D]) rotate([-90, 0, 0]) back();
else if (part == "antenna_box") translate([-box_x, 0, -(H - 0.6)]) antenna_box();
else if (part == "box_window")
    translate([-box_x - box_window_x, -(H - 0.6 + box[2] / 2), box_y + 0.8]) rotate([-90, 0, 0])
        box_window();
else if (part == "box_buttons")
    translate([-box_x - box_button_x[0], -(H - 0.6 + box[2] / 2), box_y + 0.8]) rotate([-90, 0, 0])
        box_buttons();
else if (part == "antenna_left") translate([0, 0, ant_d / 2]) linear_extrude(ant_d, center = true)
    wire_2d(ant_left);
else if (part == "antenna_right") translate([0, 0, ant_d / 2]) linear_extrude(ant_d, center = true)
    wire_2d(ant_right);
else if (part == "antenna_balls") for (x = [0, ball_d + 4])
    translate([x, 0, ball_d * 0.4]) ball_shape();
else if (part == "legs") for (i = [0 : 3]) translate([i * 14, 0, leg_h]) leg();
else if (part == "coupon") // left edge of the cabinet, to check board and ports
    rotate([90, 0, 0]) intersection() {
        body();
        translate([-left - 1, -1, -1]) cube([20, 22, H + 2]);
    }
