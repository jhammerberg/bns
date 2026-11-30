# Baud & Sorcery (BNS)
A two-player magic dueling game like Clash Royale using motion tracking wands.

 - Group: 20
 - Members:
    - Julian Carrier (`Mo0nbase`)
    - Jack Hammerberg (`jhammerberg`)
    - Ryan Dunlap (`radunlap`)
    - Tyler Aldave (`taldave`)

## Summary

Baud & Sorcery (BNS) is a two-player magic dueling game like Clash Royale using motion tracking wands. The wands use an 'XMC1400 2Go' board along with an XIAO ESP32-C6 and BNO055 to track motion and communicate with the base station using ESP-NOW (`Wireless_UART` implementation). The base station is a full-featured XMC4700 Relax Kit running the BNS base firmware and receiving messages using it's own ESP32-C6 and rendering graphics to two RGB matrix displays using HUB75.

## Organization

```bash
bns/
├── art/            # .sprite sources (animations), compiled by tools/gen_sprites.py
├── base/           # XMC4700 base station firmware
├── common/         # Shared code files
├── docs/           # Wiring diagram, bug log, display/animation/audio notes
├── esp/            # All ESP32 related code (C, ESP-IDF)
├── justfile/       # A command runner for building and flashing the BNS firmware
├── README.md/      # This file!
├── reference/      # Datasheets
├── sim/            # Virtual 64x64 / 128x64 panels running the real base firmware
├── sounds/         # Sound effects (WAV), compiled by tools/gen_sounds.py
├── tools/          # Asset generators
└── wand/           # XMC1400 wand firmware
```

## Requirements

### Just command runner
[Just](https://github.com/casey/just) is a command runner that simplifies build and flash tasks.

There's a billion ways to install this depending on your OS and package manager, but if you have `uv` you can do:
```bash
uv tool install rust-just
```

### Infineon toolbox (use the VS code extension and setup)
Details...

### Arduino-CLI
1. Must have curl and shell installed (for Windows) use Git for Windows and [Git Bash](https://gitforwindows.org/)
2. Install the [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/):
```bash
mkdir -p ~/local/bin && curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR=~/local/bin sh
```
3. If you use bash:
```bash
echo 'export PATH="~/local/bin:$PATH"' >> ~/.bashrc
```
4. If you use fish:
```bash
fish_add_path -U ~/local/bin
```
5. Confirm it works with:
```bash
arduino-cli version
```
6. Run the just recipe to install the required libraries.
```bash
just esp setup
```

## Usage

Run `just` to list all available commands.

Justfile takes care of basic build and flash tasks for XMC projects. `<target>` is the name of the directory (`base` or `wand`).
```bash
just build <target>
just flash <target>
```

ESP targets use `just esp <command>`:
```bash
arduino-cli board list
just esp build
just esp flash /dev/ttyACM0
just esp monitor /dev/ttyACM0
```
