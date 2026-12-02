#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include <stdint.h>
#include "spells.h"

#define MANA_REGEN_RATE 5
#define MAX_HEALTH 100
#define MAX_MANA 100
#define STARTING_MANA 50 // 5 displayed mana; 10 internal units per displayed unit

typedef enum {
    CAST_OK,
    CAST_NO_SPELL,  // shape has no spell
    CAST_NO_MANA,   // not enough mana
    CAST_SHIELD_UP, // shield already active
    CAST_STUNNED,
} cast_result_t;

struct Player {
    int health;
    int mana;
    bool shieldActive;
    int shieldHealth;
    uint32_t shieldUntil;
    bool stunned;
    uint32_t stunUntil;
    uint8_t poisonTicks, healTicks;
    uint8_t poisonBonus, healBonus; // boosted casts: +1 on this many upcoming ticks
    uint32_t poisonNext, healNext;

    // last spell attempt (NULL: none yet); a fizzle shows a red symbol
    const struct Spell *lastCast;
    uint32_t lastCastMs;  // millis() when it was cast
    bool lastCastFailed;  // true: shape recognised but the spell fizzled

    uint32_t hitMs;       // when damage last landed (castle flashes)
    uint32_t perfectMs;   // when a boosted (near-perfect) cast last succeeded: gold sparks

    // health bar animation: glides from shownFrom to shownTo starting at shownMs
    int shownFrom, shownTo;
    uint32_t shownMs;
};

#define HEALTH_GLIDE_MS 400

// `boosted`: the gesture was near-perfect (BNS_SHAPE_PERFECT), +10% effect.
cast_result_t castSpell(struct Player *player, struct Spell spell, bool boosted, uint32_t now_ms);
void receiveSpell(struct Player *player, struct Spell spell, bool boosted, uint32_t now_ms);
void player_tick(struct Player *player, uint32_t now_ms);
uint32_t player_next_delay(const struct Player *player, uint32_t now_ms);
// A wand drew `shape` at time now_ms: cast the matching spell if affordable.
// Shields and cleansing take effect now; healing pulses over three seconds.
// Attacks are returned in *spell_out to launch (they land later, see game.c). Records the attempt in
// player->lastCast* for the HUD.
cast_result_t castShape(struct Player *player, bns_shape_t shape, bool boosted, uint32_t now_ms,
                        const struct Spell **spell_out);

// +10% of `amount`, rounded half up (10 -> 11, 35 -> 39); unchanged if not boosted
int spell_boost(int amount, bool boosted);

// the health value the bar shows at `now_ms` (glides after every change)
int player_shown_health(const struct Player *player, uint32_t now_ms);

// call once per tick: starts a glide when health has changed
void player_track_health(struct Player *player, uint32_t now_ms);

#endif // PLAYER_H
