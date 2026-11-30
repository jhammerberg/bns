BNS
===

Two-player wand duel. Wands (ESP32-C6 + BNO055) send directions over
ESP-NOW to a receiver ESP32-C6, which forwards them over UART to the
XMC4700 base driving two HUB75 panels.

  base/       XMC4700 Relax Kit game + display (C, ModusToolbox)
  wand/       XMC1400 2Go starter firmware (C, ModusToolbox)
  esp/OLD-wand/   legacy XIAO ESP32-C6 wand + gesture recognition (C, ESP-IDF)
  esp/receiver/  XIAO ESP32-C6 at the base (C, ESP-IDF)
  common/     protocol.h, shared by base and esp
  sim/        virtual 64x64 / 128x64 panels running the real base firmware
  art/        .sprite sources (animations), compiled by tools/gen_sprites.py
  sounds/     sound effects (WAV), compiled by tools/gen_sounds.py
  tools/      asset generators
  docs/       wiring diagram, bug log, display/animation/audio notes
  reference/  datasheets

Game rules, spell costs, wand gestures and simulator keys: docs/game.md.

Build:

- sim:  just watch [2]   live in terminal, rebuilds on save; sim/out/frame.png
        make shot SECONDS=2               headless run, then exit
- art:  just sprites   regenerate base/src/assets/anim_assets.{c,h} (watch does it too)
- sounds: just sounds  regenerate sound_assets.{c,h}; just synth re-makes the WAVs
- test: just test

- base: `cd base && make getlibs && make build`
- wand: `cd wand && make getlibs && make build`
- For either ModusToolbox project, run `make program` to flash or
  `make vscode` to generate a VS Code workspace. Set `CY_TOOLS_PATHS`
  if ModusToolbox is installed outside the default locations.
- For `wand/`, you can save custom paths in `wand/local.mk` (ignored by Git).
  Set `CY_TOOLS_PATHS` to the `tools_X.Y` directory and, if GCC is installed
  separately, set `CY_COMPILER_PATH` to its installation directory (the parent of `bin`).
- esp:  . ~/esp/esp-idf/export.sh (ESP-IDF v6.1.1), then
  cd esp/wand && idf.py build flash monitor
  Wand 2: idf.py menuconfig -> BNS wand -> Wand ID = 2.
