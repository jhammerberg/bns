# Virtual HUB75 panels running the real firmware (base/src/main.c).
#   make run              64x64 (1 panel), live in the terminal
#   make run PANELS=2     128x64 (2 chained panels)
#   make shot SECONDS=2   run headless for 2 s, then exit (out/frame.png)
#   make watch            like run, but rebuilds + restarts on every save
# Output: out/frame.png (latest frame), out/audio.wav, out/uart.log (firmware printf)

PANELS  ?= 1
SECONDS ?= 2
SRC_DIR := ../base/src

# all firmware sources except the XMC-only ones: main.c is pulled in via
# firmware_main.c, hub75.c/hub75_dma.c and timer.c are replaced by hub75_sim.c, input.c
# by input_sim.c (keyboard), audio_out.c by audio_sim.c
FW_SRCS := $(filter-out $(SRC_DIR)/main.c $(SRC_DIR)/display/hub75.c $(SRC_DIR)/display/hub75_dma.c \
             $(SRC_DIR)/timer.c $(SRC_DIR)/input.c $(SRC_DIR)/audio/audio_out.c, \
             $(wildcard $(SRC_DIR)/*.c $(SRC_DIR)/*/*.c))
SIM_SRCS := sim.c hub75_sim.c audio_sim.c input_sim.c render.c firmware_main.c
HEADERS  := $(wildcard *.h stubs/*.h $(SRC_DIR)/*.h $(SRC_DIR)/*/*.h ../common/*.h)

CC     ?= cc
CFLAGS ?= -std=gnu11 -O1 -g -Wall
CFLAGS += -pthread -DHUB75_PANELS=$(PANELS) -include stubs/sim_firmware.h \
          -Istubs -I. -I$(SRC_DIR) -I$(SRC_DIR)/anim -I$(SRC_DIR)/audio -I$(SRC_DIR)/assets -I$(SRC_DIR)/display -I$(SRC_DIR)/game -I../common

BIN := build/bns-sim-$(PANELS)p

run: $(BIN)
	@./$(BIN)

shot: $(BIN)
	@./$(BIN) --seconds $(SECONDS)

watch:
	@PANELS=$(PANELS) ./watch.sh

# Scripted run through every game feature (base/src/showcase.c), two panels.
showcase: build/bns-sim-showcase
	@./build/bns-sim-showcase $(if $(filter command line,$(origin SECONDS)),--seconds $(SECONDS))

build/bns-sim-showcase: $(SIM_SRCS) $(FW_SRCS) $(HEADERS) Makefile
	@mkdir -p build
	$(CC) $(subst -DHUB75_PANELS=$(PANELS),-DHUB75_PANELS=2,$(CFLAGS)) -DBNS_SHOWCASE=1 -o $@ $(SIM_SRCS) $(FW_SRCS)

$(BIN): $(SIM_SRCS) $(FW_SRCS) $(HEADERS) Makefile
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $(SIM_SRCS) $(FW_SRCS)

# laptop tests: display encoder, animation timing, audio mixer
test: build/test_encode build/test_anim build/test_mixer build/test_game build/test_countdown
	@./build/test_encode
	@./build/test_anim
	@./build/test_mixer
	@./build/test_game
	@./build/test_countdown

GAME_SRCS := $(wildcard $(SRC_DIR)/game/*.c) $(SRC_DIR)/assets/sprites.c $(SRC_DIR)/assets/anim_assets.c \
             $(SRC_DIR)/display/scene.c $(SRC_DIR)/display/spell_fx.c $(SRC_DIR)/display/hud.c $(SRC_DIR)/display/hub75_fb.c \
             $(SRC_DIR)/display/hub75_text.c $(SRC_DIR)/display/sprite.c $(SRC_DIR)/anim/anim.c $(SRC_DIR)/anim/fx.c
GAME_FLAGS := -std=c11 -O1 -g -Wall -Wextra -DHUB75_PANELS=2 -DGAME_COUNTDOWN=0 \
              -I$(SRC_DIR)/game -I$(SRC_DIR)/assets -I$(SRC_DIR)/display -I$(SRC_DIR)/anim -I../common

build/test_countdown: test_countdown.c $(GAME_SRCS) $(HEADERS) Makefile
	@mkdir -p build
	$(CC) $(filter-out -DGAME_COUNTDOWN=0,$(GAME_FLAGS)) -fsanitize=address,undefined -o $@ test_countdown.c $(GAME_SRCS)

build/test_game: test_game.c $(GAME_SRCS) $(HEADERS)
	@mkdir -p build out
	$(CC) $(GAME_FLAGS) -fsanitize=address,undefined -o $@ test_game.c $(GAME_SRCS)

build/test_mixer: test_mixer.c $(SRC_DIR)/audio/mixer.c $(SRC_DIR)/audio/mixer.h
	@mkdir -p build
	$(CC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -I$(SRC_DIR)/audio -o $@ test_mixer.c $(SRC_DIR)/audio/mixer.c

build/test_anim: test_anim.c $(SRC_DIR)/anim/anim.c $(SRC_DIR)/anim/anim.h
	@mkdir -p build
	$(CC) -std=c11 -O1 -Wall -Wextra -DHUB75_PANELS=2 -I$(SRC_DIR)/anim -I$(SRC_DIR)/display -o $@ test_anim.c $(SRC_DIR)/anim/anim.c $(SRC_DIR)/display/hub75_fb.c

build/test_encode: test_encode.c $(SRC_DIR)/display/hub75_encode.c $(HEADERS)
	@mkdir -p build
	$(CC) -std=c11 -O1 -Wall -Wextra -DHUB75_PANELS=2 -I$(SRC_DIR)/display -o $@ test_encode.c $(SRC_DIR)/display/hub75_encode.c

clean:
	rm -rf build out

.PHONY: run shot watch showcase test clean
