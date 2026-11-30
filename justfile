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

# Flash xmc-base, xmc-wand, or legacy ESP32 wand/receiver (USB, auto port).
flash target="xmc-base" port="":
    #!/bin/sh
    set -e
    case "{{target}}" in
    xmc-base)
        cd base
        make build -j8
        make program -j8
        ;;
    xmc-wand)
        cd wand
        make build -j8
        make program -j8
        ;;
    wand|receiver)
        port="{{port}}"
        if [ -z "$port" ]; then
            set -- /dev/cu.usbmodem*
            if [ "$#" -ne 1 ] || [ ! -e "$1" ]; then
                echo "found: $*"; echo "pass the port: just flash {{target}} /dev/cu.usbmodemXXXX"; exit 1
            fi
            port="$1"
        fi
        command -v idf.py >/dev/null || . "${IDF_PATH:-$HOME/esp/esp-idf}/export.sh" >/dev/null
        if [ "{{target}}" = wand ]; then
            cd esp/OLD-wand
        else
            cd esp/receiver
        fi
        idf.py -p "$port" build flash
        ;;
    *)
        echo "unknown target {{target}}: use xmc-base, xmc-wand, wand, or receiver"; exit 1
        ;;
    esac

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
