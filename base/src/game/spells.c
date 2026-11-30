#include "spells.h"

const struct Spell SPELLS[] = {
    {
        .type = ATTACK,
        .manaCost = 20,
        .healthEffect = -10,
        .shieldHealth = 0,
        .shape = BNS_SHAPE_TRIANGLE,
        .symbol = &SPRITE_FIRE
    },
    {
        .type = ATTACK,
        .manaCost = 35,
        .healthEffect = -20,
        .shieldHealth = 0,
        .shape = BNS_SHAPE_ZIGZAG,
        .symbol = &SPRITE_LIGHTNING
    },
    {
        .type = SHIELD,
        .manaCost = 20,
        .healthEffect = 0,
        .shieldHealth = 20,
        .shape = BNS_SHAPE_CIRCLE,
        .symbol = &SPRITE_SHIELD
    },
    {
        .type = HEAL,
        .manaCost = 30,
        .healthEffect = 20,
        .shieldHealth = 0,
        .shape = BNS_SHAPE_V,
        .symbol = &SPRITE_HEAL
    },
    { ATTACK, 30, 0, 0, BNS_SHAPE_S, &SPRITE_POISON },
    { ATTACK, 50, -35, 0, BNS_SHAPE_HOURGLASS, &SPRITE_METEOR }
};

const size_t NUM_SPELLS = sizeof(SPELLS) / sizeof(SPELLS[0]);

const struct Spell *spellForShape(bns_shape_t shape) {
    for (size_t i = 0; i < NUM_SPELLS; i++) {
        if (SPELLS[i].shape == shape) {
            return &SPELLS[i];
        }
    }
    return NULL;
}
