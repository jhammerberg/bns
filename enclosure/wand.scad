// BNS wand handle: two halves and butt cap, plain. obsidian.py carves their
// outside and makes the collar and shard (IMU in the collar).
// Units mm. X runs butt (0) -> tip.
//   just enclosure      (builds STLs into build/ and checks for collisions)
// parts: bottom, top, cap, assembly, open, check, halves
part = "assembly";

// ---- MEASURED 2026-11-30 (along the wand, across, height with pins) --------
bank = [101.24, 22.3, 22.3];
xmc  = [52.08, 14.11, 13.04];  // KIT_XMC14_2GO, USB toward the bank
xiao = [22.54, 17.73, 14.79];  // antenna toward the tip
imu  = [20.58, 12.29, 11.19];  // in the tip
// ---- ESTIMATED: USB-A to USB-C adapter (Pastall), from its photo: body 15 x 14.6 x 8
link      = [18, 16, 9.6];      // space kept: bank face -> XMC face, widest, tallest (or port off centre)
// The XMC floats: foam takes up the slack in front of, beside, under and over it
slack     = [4.5, 1.6, 1.6];   // along (it can sit this much nearer the bank), each side, upward
// ---- MEASURED: 6 x 6 mm breadboard buttons. Only the printed caps depend on the height
btn_h     = 6.66;              // base -> top of the plunger
btn_d     = 3.24;              // plunger
btn_sq    = 6.2;               // body (6.0 measured), and room
btn_tall  = 3.6;               // body height (usual for 6 x 6, not measured)
legs      = [5.6, 8.2];        // along, across: bent into holes 5.08 x 7.62 apart
// protoboard: 4 x 11 holes of 2.54 mm, cut through the end columns (10 x 26 mm), 1.6 thick, one 2.7 mm hole in the middle
btn_board = 10.0; btn_thick = 1.6;
btn_under = 1.6;               // solder joints and wires below it
// ---- THREADED INSERTS: standard brass M2.5 x 4 everywhere, melted or pressed in.
//      Print `fit` first and use the hole that suits yours (outside diameter minus ~0.2)
ins_hole = 3.4;                // MEASURED 2026-11-30: middle hole of `fit` was right
ins_len  = 4.0;
ins_wall = 1.5;                // least plastic around an insert
clear    = 2.9;                // M2.5 clearance
head     = 5.0;                // head recess
seat     = 2.2;                // plastic under a head
// ---- FIT --------------------------------------------------------------------
fit = 0.5; wall = 4.4; boss = ins_hole + 2*ins_wall; gap = 8; btn_pitch = 6*2.54; cap_hole = 6.4; cap_d = 5.8; flange = 8.2; btn_up = 2.8; thumb_dish = 0.3; rail = 2.5; cap_in = 8; spigot = 10;   // how far the cap and the shaft reach in
$fn = 48;

in_w = max(bank[1], xiao[1] + 2) + 2*fit;
in_h = max(bank[2], xiao[2]) + 2*fit;
out_w = in_w + 2*wall; out_h = in_h + 2*wall;
floor_z = -in_h/2;
x_bank = cap_in;                                // the cap's spigot sits behind the bank
x_link = x_bank + bank[0] + 0.5;
x_xmc  = x_link + link[0];
x_xiao = x_xmc + xmc[0] + fit + gap;
x_end  = x_xiao + xiao[0] + gap + spigot;
x_btn  = x_link + 7;                          // thumb: just in front of the hand on the bank
btn_len = btn_pitch + 11;
btn_mid = x_btn + btn_pitch/2;
ceil_z = in_h/2 + btn_up;                       // inside of the lid above the buttons
face_z = link[2]/2 + 0.3 + btn_under + btn_thick;  // top face of the strip board
cup    = max(0, min(2.4, btn_h - btn_tall - 0.6));   // the cap slips this far down over the plunger
cap_z  = face_z + btn_h - cup;                  // bottom of the cap
cap_t  = ceil_z - cap_z - 0.2;                  // its flange
assert(cap_t >= 0.8, "buttons too tall for the lid");
assert(cap_z >= face_z + btn_tall + 0.5, "cap would rest on the button's body");
assert(face_z + btn_tall < ceil_z - 0.2, "button body hits the lid");
// no posts beside the adapter (it is too wide): a tongue and the end screws hold the lid there
posts  = [x_xiao - gap/2, x_xiao + xiao[0] + gap/2 + 0.4];
post_y = in_w/2 - boss/2 + 0.2;
echo(sizes = [out_w, out_h, in_w, in_h, x_end, spigot, imu[0], imu[1], imu[2], clear, wall, cap_in, x_btn, btn_pitch, cap_hole, btn_up, btn_board, ins_hole, ins_len, ins_wall, head]);
echo(more = [x_link, link[0], link[1], link[2], x_xmc, x_xiao, face_z, ceil_z, flange, cap_d, cap_t, btn_h, thumb_dish, btn_len, boss]);
echo(posts = posts, post_y = post_y);
echo(outside = [x_end, out_w, out_h], usb_offset = floor_z + xmc[2] - 1.6);

module section(w, h, c) polygon([[-w/2+c,-h/2],[w/2-c,-h/2],[w/2,-h/2+c],[w/2,h/2-c],
                                 [w/2-c,h/2],[-w/2+c,h/2],[-w/2,h/2-c],[-w/2,-h/2+c]]);
module along(x0, x1) translate([x0,0,0]) rotate([90,0,90]) linear_extrude(x1-x0) children();
module box(x, y, z, l, w, h) translate([x, y - w/2, z]) cube([l, w, h]);
module inside(c = 0.6) along(0.5, x_end - 0.5) section(out_w - 2*c, out_h - 2*c, 3.6);

module body() difference() {
  union() {
    difference() { along(0, x_end) section(out_w, out_h, 4); along(-1, x_end + 1) section(in_w, in_h, 0.8); }
    intersection() {
      inside();
      union() {
        for (x = posts, s = [-1, 1]) translate([x, s*post_y, -out_h/2]) cylinder(d = boss, h = out_h);
        translate([btn_mid, 0, face_z]) cylinder(d = boss, h = in_h/2 + 2 - face_z);                         // strip board screws up to this
        for (s = [-1, 1]) box(btn_mid - btn_len/2, s*(btn_board/2 - 0.4), face_z, btn_len, 0.8, in_h/2 + 1 - face_z);
      }
    }
  }
  for (k = [0, 1]) translate([x_btn + k*btn_pitch, 0, 0]) {
    cylinder(d = cap_hole, h = out_h);
    translate([0, 0, in_h/2 - 1]) cylinder(d = flange + 0.8, h = 1 + btn_up);                        // the cap's flange moves here
  }
  translate([btn_mid, 0, face_z - 1]) cylinder(d = ins_hole, h = ins_len + 2.2);                      // strip board's insert
  // cap and collar: one screw from above, one from below
  for (x = [cap_in/2, x_end - spigot/2], s = [0, 180]) translate([x, 0, 0]) rotate([s, 0, 0]) {
    cylinder(d = clear, h = out_h);
    translate([0, 0, in_h/2 + seat]) cylinder(d = head, h = out_h);
  }
  for (x = posts, s = [-1, 1]) translate([x, s*post_y, 0]) {
    translate([0, 0, -ins_len - 1.5]) cylinder(d = ins_hole, h = ins_len + 1.6);   // insert, set from the split face
    translate([0, 0, -0.1]) cylinder(d = clear, h = out_h);
    translate([0, 0, 7.5]) cylinder(d = head, h = 20);                              // M2.5 x 12
  }
}
// tongue along the bank, so the halves can't slip or gap where there are no screws
module tongue(c) for (s = [-1, 1]) box(14, s*(in_w/2 + 1.2), -0.5, x_xmc + 24, 1.2 + 2*c, 2.0 + c);
module half(top) intersection() { body(); translate([-5, -60, top ? 0 : -120]) cube([x_end + 10, 120, 120]); }

// pocket walls around a board standing on its pins
module pocket(x, p, h) {
  // low sides: they locate the pins, and leave room for wires soldered to them
  for (s = [-1, 1]) box(x - 0.2, s*(p[1]/2 + fit + 0.6), floor_z - 0.5, p[0] + 0.6, 1.2, rail + 0.5);
  for (xx = [x - fit - 1.2, x + p[0] + fit]) difference() {
    box(xx, 0, floor_z - 0.5, 1.2, p[1] + 2*fit + 2.4, h);
    box(xx - 1, 0, floor_z, 4, p[1]*0.6, 40);      // wires
  }
}
module trays() intersection() {
  inside(1);
  union() {
    pocket(x_xiao, xiao, 6);
    for (s = [-1, 1]) box(x_xmc + 6, s*(xmc[1]/2 + fit + slack[1] + 0.6), floor_z - 0.5, xmc[0] - 6, 1.2, rail + 0.5);
    for (s = [-1, 1]) box(x_xmc + xmc[0] + fit, s*(xmc[1]/2 - 3), floor_z - 0.5, 1.2, 5, 11.9);   // takes the plug's push
    for (s = [-1, 1]) box(x_link - 0.2, s*(in_w/2 - 0.9), floor_z - 0.5, 1.5, 2.2, in_h/2);           // bank stop
  }
}
module ribs() intersection() {
  inside(1);
  union() {
    box(x_xiao + xiao[0]*0.3, 0, floor_z + xiao[2] + 0.5, 2, 8, in_h);
    box(x_xmc + xmc[0] - 8, 0, floor_z + xmc[2] + 0.5 + slack[2], 2, 8, in_h);
  }
}
module bottom() { half(false); trays(); tongue(0); }
module top() difference() { union() { half(true); ribs(); } tongue(0.2); }
module cap() difference() {
  union() { along(-wall, 0) section(out_w, out_h, 4); along(-0.1, cap_in - 0.3) section(in_w - 0.5, in_h - 0.5, 0.8); }
  along(0, cap_in + 1) section(in_w - 12, in_h - 0.5 - 2*(ins_len + 1.2), 0.8);
  for (s = [0, 180]) translate([cap_in/2, 0, 0]) rotate([s, 0, 0]) cylinder(d = ins_hole, h = out_h);
}
// rides on a button and pokes through the lid (print two)
module btn_cap() difference() {
  union() { translate([0, 0, cap_z]) cylinder(d = flange, h = cap_t); translate([0, 0, cap_z]) cylinder(d = cap_d, h = out_h/2 - thumb_dish + 1.2 - cap_z); }
  translate([0, 0, cap_z - 0.01]) cylinder(d = btn_d + 0.4, h = cup + 0.01);
}
// insert test: 3.0 to 3.8 mm holes, smallest at the notch
module fit_block() difference() {
  cube([50, 9, 7]);
  for (k = [0:4]) translate([7 + 9*k, 4.5, 1.2]) cylinder(d = 3.0 + 0.2*k, h = 10);
  translate([-1, 3.5, 5]) cube([3, 2, 3]);
}
module parts() {
  e = 0.02;
  box(x_bank, 0, -bank[2]/2, bank[0], bank[1], bank[2]);
  box(x_link, 0, -link[2]/2, link[0], link[1], link[2]);
  for (dx = [0, -slack[0]], dy = [-slack[1], 0, slack[1]], dz = [0, slack[2]]) translate([dx, dy, dz]) box(x_xmc, 0, floor_z + e, xmc[0], xmc[1], xmc[2]);
  box(x_xiao, 0, floor_z + e, xiao[0], xiao[1], xiao[2]);
  strip();
}
// strip board with two real buttons, its joints and its screw's head
module strip() {
  e = 0.03;
  difference() { box(btn_mid - btn_len/2 + 0.2, 0, face_z - btn_thick, btn_len - 0.4, btn_board, btn_thick - e); translate([btn_mid, 0, 0]) cylinder(d = 2.7, h = 30); }
  for (k = [0, 1]) translate([x_btn + k*btn_pitch, 0, face_z]) {
    translate([-btn_sq/2, -btn_sq/2, 0]) cube([btn_sq, btn_sq, btn_tall]);
    cylinder(d = btn_d, h = btn_h - e);
    translate([-legs[0]/2, -legs[1]/2, 0]) cube([legs[0], legs[1], 2]);
    translate([-4, -3.8, -btn_thick - btn_under]) cube([8, 7.6, btn_under + 0.2]);
  }
  translate([btn_mid, 0, face_z - btn_thick - 1.55]) cylinder(d = 4.7, h = 1.5);
}
module rest() { box(x_link, 0, -link[2]/2, link[0], link[1], link[2]); box(x_bank, 0, -bank[2]/2, bank[0], bank[1], bank[2]); for (dx = [0, -slack[0]], dy = [-slack[1], slack[1]], dz = [0, slack[2]]) translate([dx, dy, dz]) box(x_xmc, 0, floor_z, xmc[0], xmc[1], xmc[2]); }
module caps() for (k = [0, 1]) translate([x_btn + k*btn_pitch, 0, 0]) btn_cap();
module buttons_vs_rest() { intersection() { strip(); rest(); } intersection() { caps(); union() { bottom(); top(); strip(); rest(); } } }
if (part == "bottom") translate([0, 0, out_h/2]) bottom();
if (part == "top") translate([0, 0, out_h/2]) rotate([180, 0, 0]) top();
if (part == "cap") rotate([0, -90, 0]) translate([wall, 0, 0]) cap();
if (part == "check") { intersection() { union() { bottom(); top(); cap(); } parts(); } buttons_vs_rest(); }   // must be empty
if (part == "bottom_raw") bottom();          // in place, for obsidian.py
if (part == "top_raw") top();
if (part == "cap_raw") cap();
if (part == "button") rotate([0, 0, 0]) translate([0, 0, out_h/2 - thumb_dish + 1.2]) rotate([180, 0, 0]) btn_cap();
if (part == "caps_raw") caps();
if (part == "fit") fit_block();
if (part == "parts_raw") parts();
if (part == "halves") intersection() { bottom(); top(); }
if (part == "assembly") { color("sienna") bottom(); %top(); color("peru") cap(); color("seagreen") parts(); }
if (part == "open") { color("sienna") bottom(); color("seagreen") parts(); translate([-12, 0, 0]) color("peru") cap(); translate([0, 50, 0]) rotate([180, 0, 0]) color("peru") top(); }
