#include "player.h"
#include "tween.h"

static bool due(uint32_t now, uint32_t deadline) {
    return (int32_t)(now - deadline) >= 0;
}

// Shield absorption happens before health damage; health damage interrupts healing.
static int damage(struct Player *p, int amount, uint32_t now) {
    if (p->shieldActive) {
        const int absorbed = amount < p->shieldHealth ? amount : p->shieldHealth;
        p->shieldHealth -= absorbed;
        amount -= absorbed;
        if (p->shieldHealth == 0) p->shieldActive = false;
    }
    if (amount > p->health) amount = p->health;
    if (amount > 0) {
        p->health -= amount;
        p->healTicks = 0;
        p->hitMs = now;
    }
    return amount;
}

cast_result_t castSpell(struct Player *p, struct Spell spell, uint32_t now) {
    if (p->stunned) return CAST_STUNNED;
    if (p->mana < spell.manaCost) return CAST_NO_MANA;
    if (spell.type == SHIELD && p->shieldActive) return CAST_SHIELD_UP;
    p->mana -= spell.manaCost;
    if (spell.type == SHIELD) {
        p->shieldActive = true;
        p->shieldHealth = spell.shieldHealth;
        p->shieldUntil = now + 3000U;
    } else if (spell.type == HEAL) {
        p->burnTicks = p->poisonTicks = 0;
        p->healTicks = 4; // four 5 HP pulses over three seconds; recasts refresh
        p->healNext = now + 750U;
    }
    return CAST_OK;
}

void receiveSpell(struct Player *p, struct Spell spell, uint32_t now) {
    if (spell.type != ATTACK) return;
    if (spell.shape == BNS_SHAPE_S) {
        // Poison persists on the castle; shields absorb its individual ticks.
        if (!p->poisonTicks) p->poisonNext = now + 1000U;
        p->poisonTicks = 6;
        return;
    }
    const bool shielded = p->shieldActive;
    const int hit = damage(p, -spell.healthEffect, now);
    if (hit && spell.shape == BNS_SHAPE_TRIANGLE && !shielded) {
        if (!p->burnTicks) p->burnNext = now + 1000U;
        p->burnTicks = 3;
    }
    if (hit && spell.shape == BNS_SHAPE_ZIGZAG) {
        p->stunned = true;
        p->stunUntil = now + 1000U;
    }
}

uint32_t player_next_delay(const struct Player *p, uint32_t now) {
    uint32_t delay = UINT32_MAX;
#define NEXT(active, deadline) do { if ((active) && (uint32_t)((deadline) - now) < delay) \
    delay = (deadline) - now; } while (0)
    NEXT(p->shieldActive, p->shieldUntil);
    NEXT(p->stunned, p->stunUntil);
    NEXT(p->burnTicks, p->burnNext);
    NEXT(p->poisonTicks, p->poisonNext);
    NEXT(p->healTicks, p->healNext);
#undef NEXT
    return delay;
}

void player_tick(struct Player *p, uint32_t now) {
    if (p->shieldActive && due(now, p->shieldUntil)) {
        p->shieldActive = false;
        p->shieldHealth = 0;
    }
    if (p->stunned && due(now, p->stunUntil)) p->stunned = false;
    if (p->burnTicks && due(now, p->burnNext)) {
        --p->burnTicks;
        p->burnNext += 1000U;
        damage(p, 2, now);
    }
    if (p->poisonTicks && due(now, p->poisonNext)) {
        --p->poisonTicks;
        p->poisonNext += 1000U;
        damage(p, 4, now);
    }
    if (p->healTicks && due(now, p->healNext)) {
        --p->healTicks;
        p->healNext += 750U;
        if (p->health > 0) {
            p->health += 5;
            if (p->health > MAX_HEALTH) p->health = MAX_HEALTH;
        }
    }
    player_track_health(p, now);
}

cast_result_t castShape(struct Player *p, bns_shape_t shape, uint32_t now,
                        const struct Spell **spell_out) {
    const struct Spell *spell = spellForShape(shape);
    *spell_out = spell;
    if (spell == NULL) return CAST_NO_SPELL;
    const cast_result_t result = castSpell(p, *spell, now);
    p->lastCast = spell;
    p->lastCastMs = now;
    p->lastCastFailed = result != CAST_OK;
    return result;
}

int player_shown_health(const struct Player *p, uint32_t now) {
    const int32_t t = tween_ease_out(tween_progress(now - p->shownMs, HEALTH_GLIDE_MS));
    return (int)tween_lerp(p->shownFrom, p->shownTo, t);
}

void player_track_health(struct Player *p, uint32_t now) {
    if (p->health != p->shownTo) {
        p->shownFrom = player_shown_health(p, now);
        p->shownTo = p->health;
        p->shownMs = now;
    }
}
