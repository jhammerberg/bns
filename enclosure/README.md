Wand enclosure
==============

  wand.scad     handle: two halves and butt cap; part sizes at the top
  obsidian.py   carves the outside, makes collar, shaft, tip and pin; style at the top
  render.py     pictures in Blender (just render)
  build/        STLs and renders, not in git

- Butt to tip: power bank, USB-C link (buttons above), XMC1400, XIAO, IMU at the very end.
- Prints: bottom, top, cap, collar, shaft, tip, pin, 2 x button. Glue only the pin, into the shaft.
- Per wand: 11 brass M2.5 x 4 inserts, 4 M2.5 x 12, 5 M2.5 x 6 button head, 2 M2.5 x 6 set screws.

      joint    inserts in   screws
      lid      bottom (4)   4 x 12, from above
      cap      cap (2)      2 x 6, one above, one below
      collar   collar (2)   2 x 6, one above, one below
      buttons  top (1)      1 x 6, through the strip board
      shaft    collar (1)   set screw, on the pin's flat
      tip      tip (1)      set screw, into the shaft's dimple

- Insert holes: 3.4 mm fits (tested with `fit`). New filament or inserts: print `fit` again.
- IMU wires: 4-pin plug in the handle, behind the collar; must fit the 6.4 mm bore.
- Buttons: protoboard, 4 x 10 holes (10 x 26 x 1.6), 2.7 mm hole drilled dead centre.
  Buttons 6 holes (15.24 mm) apart, wires on the underside, joints under 1.6 mm.
  Measured 6.66 mm tall, 3.24 mm plunger. Other buttons: set btn_h and btn_d, reprint only `button`.
- `just enclosure` fails on collisions, thin walls, loose or inside-out meshes.
- Estimated: USB adapter (15 x 14.6 x 8). Measure it before printing bottom, top and cap;
  collar, shaft, tip and pin never change with the handle.
- Glossy or silk black, 0.12 mm layers, then clear coat. Sand sharp ridges on the grip.
- Brass, nylon or stainless set screw at the tip: no plain steel by the IMU. IMU wires about 270 mm.
- Assembly: docs/wand-assembly.html (just diagram). Wiring: docs/base-wiring.html section 8.
