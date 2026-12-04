# ESP32 justfile module recipes
mod esp

[unix]
set shell := ["sh", "-cu"]

# Windows compat
[windows]
set shell := ["powershell.exe", "-NoLogo", "-NoProfile", "-NonInteractive", "-Command"]

# Default: list all available commands
[private]
default:
    @just --list

# Simulator with auto-rebuild on save. `just watch 2` for two chained panels.
watch panels="1":
    make -C sim watch PANELS={{panels}}

# Demo: real wands -> receiver XIAO (USB) -> simulator. Port is auto-detected
# when exactly one /dev/cu.usbmodem* is plugged in.
demo panels="2" port="":
    #!/bin/sh
    port="{{port}}"
    if [ -z "$port" ]; then
        set -- /dev/cu.usbmodem*
        if [ "$#" -ne 1 ] || [ ! -e "$1" ]; then
            echo "found: $*"; echo "pass the receiver's port: just demo {{panels}} /dev/cu.usbmodemXXXX"; exit 1
        fi
        port="$1"
    fi
    echo "receiver on $port"
    make -C sim build/bns-sim-{{panels}}p PANELS={{panels}} -s
    cd sim && ./build/bns-sim-{{panels}}p --serial "$port"

# Build a make target (XMC project, `wand` or `base`)
build target:
    echo "building: {{target}}..."
    cd {{target}} && make build -j8
    echo "built: {{target}}."

# Flash a make target (XMC project, `wand` or `base`)
flash target: (build target)
    echo "flashing: {{target}}..."
    cd {{target}} && make program -j8
    echo "flashed: {{target}}."

# Flash the feature showcase (base/src/showcase.c): every spell and round
# transition in a loop, no wands needed. `just flash base` puts the game back.
showcase:
    cd base && make build -j8 DEFINES="HUB75_PANELS=2 BNS_SHOWCASE=1"
    cd base && make program -j8 DEFINES="HUB75_PANELS=2 BNS_SHOWCASE=1"

# Regenerate base/src/assets/anim_assets.c from art/*.sprite
sprites:
    python3 tools/gen_sprites.py

# Regenerate base/src/assets/sound_assets.c from sounds/*.wav
sounds:
    python3 tools/gen_sounds.py

# Re-synthesize the original sound effects (overwrites sounds/*.wav)
synth:
    python3 tools/synth_sounds.py
    python3 tools/gen_sounds.py

# Laptop tests: display encoder, animation timing, audio mixer
test:
    make -C sim test
