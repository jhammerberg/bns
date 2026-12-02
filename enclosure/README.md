Wand enclosure
==============

  wand.scad     handle: two halves and butt cap; part sizes at the top
  obsidian.py   carves the outside, makes collar, shaft and tip; style at the top
  render.py     pictures in Blender (just render)
  build/        STLs and renders, not in git

- Butt to tip: power bank, USB-C link (buttons above), XMC1400, XIAO, IMU at the very end.
- Prints: bottom, top, cap, collar, shaft, tip, 2 x button. Nothing is glued; the pin is part of the shaft.
- Per wand: 11 brass M2.5 x 4 inserts, hex socket screws: 4 M2.5 x 12, 5 M2.5 x 6,
  2 M2.5 x 8.

      joint    inserts in   screws
      lid      bottom (4)   4 x 12, from above
      cap      cap (2)      2 x 6, one above, one below
      collar   collar (2)   2 x 6, one above, one below
      buttons  top (1)      1 x 6, through the strip board
      shaft    collar (1)   1 x 8, on the pin's flat (head stays 0.6 mm off the stone)
      tip      tip (1)      1 x 8, into the shaft's dimple

- Insert holes: 3.4 mm fits (tested with `fit`). New filament or inserts: print `fit` again.
- IMU wires: 4-pin plug in the handle, behind the collar; must fit the 6.4 mm bore.
- Button board: docs/wand-assembly.html. 4 x 11 holes cut to 10 x 26 x 1.6, 2.7 mm hole in
  column 6; buttons on columns 3 and 9, wires on opposite corners, joints under 1.6 mm.
  Measured 6.66 mm tall, 3.24 mm plunger. Other buttons: set btn_h and btn_d, reprint only `button`.
- `just enclosure` fails on collisions, thin walls, loose or inside-out meshes.
- Bank goes in USB-A port down: its port is 2.7 mm off the middle. Trim the XMC's pins 3 mm (10.5 mm
  or less from pin ends to USB top), foam under it. Adapter, estimated: 13.5 to 18 long, up to 16 wide,
  10 tall. Collar, shaft and tip never change with the handle.
- Print both halves split face down, with supports (they stay inside).
- Print the shaft pin up, supports under its lower shoulder, 4 walls or more.
- Glossy or silk black, 0.12 mm layers, then clear coat. Sand sharp ridges on the grip.
- Brass, nylon or stainless screw at the tip: no plain steel by the IMU. IMU wires about 270 mm.
- Assembly: docs/wand-assembly.html (just diagram). Wiring: docs/base-wiring.html section 8.
