// The game as a state machine. Nothing here blocks or touches hardware:
// main.c calls game_cast() for each wand shape, then game_tick() and
// game_draw() once per frame, then hub75_present().
//
// A menu cast starts the countdown. Between rounds a cast continues the
// match. The final result returns to the menu after MATCH_RESULT_MS.

#ifndef GAMES_H
#define GAMES_H

#include <stdbool.h>
#include <stdint.h>
#include "player.h"

// 3-2-1 countdown before every round, on hardware and in the simulator.
// Combat-only tests use -DGAME_COUNTDOWN=0 to isolate combat timing.
#ifndef GAME_COUNTDOWN
#define GAME_COUNTDOWN 1
#endif

#define COUNTDOWN_MS       3000
#define BOOK_CLOSE_MS       720U
#define MANA_REGEN_MS      1000 // +MANA_REGEN_RATE mana this often
#define RESTART_LOCKOUT_MS 2000 // game-over screen ignores casts this long
#define MATCH_RESULT_MS    5000
#define MATCH_WINS_REQUIRED 2

typedef enum {
    PHASE_MENU,
    PHASE_BOOK_CLOSING,
    PHASE_COUNTDOWN,
    PHASE_PLAYING,
    PHASE_OVER,
} game_phase_t;

// Attacks in flight. Damage lands at the impact time, not at the cast, so a
// shield raised while a fireball is in the air still blocks it.
typedef enum {
    EFFECT_FIREBALL,  // flies from the caster's castle to the other castle
    EFFECT_LIGHTNING, // a cloud gathers over the target, then strikes
    EFFECT_POISON,
    EFFECT_METEOR,
} effect_kind_t;

#define FIREBALL_FLIGHT_MS  700  // cast -> impact
#define FIREBALL_TOTAL_MS   1400 // until the sparks are gone
#define LIGHTNING_STRIKE_MS 450
#define LIGHTNING_TOTAL_MS  1100
#define POISON_FLIGHT_MS    500
#define POISON_TOTAL_MS     1000
#define METEOR_FLIGHT_MS    3500
#define METEOR_TOTAL_MS     4300
#define MAX_EFFECTS         8

typedef struct {
    bool active;
    bool landed;          // damage applied
    uint8_t kind;         // effect_kind_t
    uint8_t caster;       // 0 or 1 (players[] index); the target is the other one
    bool boosted;         // cast with a near-perfect gesture: +10% on impact
    uint32_t start_ms;
    const struct Spell *spell;
} effect_t;

// Things that happened, for sound (audio/game_audio.c). The game only reports
// them; it doesn't know what they trigger.
typedef enum {
    GAME_EVENT_FIREBALL_CAST,
    GAME_EVENT_FIREBALL_HIT,
    GAME_EVENT_LIGHTNING_CAST,
    GAME_EVENT_LIGHTNING_HIT,
    GAME_EVENT_SHIELD_UP,
    GAME_EVENT_BLOCKED, // a shield took the whole hit
    GAME_EVENT_HEAL,
    GAME_EVENT_FIZZLE,
    GAME_EVENT_COUNT_TICK,
    GAME_EVENT_ROUND_START,
    GAME_EVENT_GAME_OVER,
    GAME_EVENT_POISON_CAST,
    GAME_EVENT_POISON_HIT,
    GAME_EVENT_METEOR_CAST,
    GAME_EVENT_METEOR_HIT,
    GAME_EVENT_PERFECT, // a near-perfect gesture cast a boosted spell
    GAME_EVENT_COUNT,
} game_event_t;

typedef struct {
    game_phase_t phase;
    uint8_t wins[2]; // round wins in the current best-of-three match; draws do not count
    uint32_t phase_start_ms;
    uint32_t last_regen_ms;
    uint32_t last_update_ms; // cursor for chronological impacts/status ticks
    struct Player players[2]; // [0] = wand 1 = panel 0, [1] = wand 2 = panel 1
    effect_t effects[MAX_EFFECTS];
    uint32_t events;      // bit per game_event_t since the last game_take_events()
    uint32_t count_ticks; // countdown seconds already reported
} game_t;

// impact and end time of an effect, relative to its start
uint32_t effect_impact_ms(const effect_t *effect);
uint32_t effect_total_ms(const effect_t *effect);

// Open the main menu with a fresh match score.
void game_init(game_t *game, uint32_t now_ms);

// wand `wand_id` (1 or 2) drew `shape`. During play this casts, 10% stronger
// if `perfect` (a near-perfect gesture); on the game-over screen it starts the
// next round between rounds. A menu cast starts a fresh match.
void game_cast(game_t *game, uint8_t wand_id, bns_shape_t shape, bool perfect, uint32_t now_ms);

// Advance countdown, impacts, status effects and mana chronologically; check end of game.
void game_tick(game_t *game, uint32_t now_ms);

// the events since the last call (bit per game_event_t), cleared
uint32_t game_take_events(game_t *game);

// draw every panel's view into the back buffer (then call hub75_present)
void game_draw(const game_t *game, uint32_t now_ms);

#endif // GAMES_H
