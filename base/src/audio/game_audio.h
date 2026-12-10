// Which sound each game event plays. The only file that knows both the game
// and the audio side.

#ifndef GAME_AUDIO_H
#define GAME_AUDIO_H

#include <stdint.h>
#include <stdbool.h>

// play the sounds for a set of events (game_take_events())
void game_audio_play(uint32_t events);

void game_audio_set_menu_music(bool enabled);

#endif // GAME_AUDIO_H
