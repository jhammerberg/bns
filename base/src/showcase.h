// Feature showcase: a scripted run through every game feature, for checking
// the real panels without wands. Each step shows a title card, sets up the
// players, then casts on a timeline. Loops forever.
//
// Build with BNS_SHOWCASE=1 (`just showcase` flashes it, `make -C sim
// showcase` runs it on the laptop); main.c then takes casts from here
// instead of the receiver.

#ifndef SHOWCASE_H
#define SHOWCASE_H

#include <stdbool.h>
#include <stdint.h>
#include "game.h"

#ifndef BNS_SHOWCASE
#define BNS_SHOWCASE 0
#endif

void showcase_init(uint32_t now_ms);

// Advance the script: may change `game` and cast spells. Call before game_tick().
void showcase_update(game_t *game, uint32_t now_ms);

// Draw the title card instead of the game, if one is up. Returns false
// when the game should be drawn.
bool showcase_draw(uint32_t now_ms);

#endif // SHOWCASE_H
