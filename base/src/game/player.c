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

#define HEAL_PULSES   4 // HEAL_PULSE health every 750 ms
#define HEAL_PULSE    5
#define POISON_TICKS  6 // POISON_TICK damage every second
#define POISON_TICK   4

int spell_boost(int amount, bool boosted) {
    return boosted ? amount + (amount + 5) / 10 : amount;
}

cast_result_t castSpell(struct Player *p, struct Spell spell, bool boosted, uint32_t now) {
    if (p->stunned) return CAST_STUNNED;
    if (p->mana < spell.manaCost) return CAST_NO_MANA;
    if (spell.type == SHIELD && p->shieldActive) return CAST_SHIELD_UP;
    p->mana -= spell.manaCost;
    if (spell.type == SHIELD) {
        p->shieldActive = true;
        p->shieldHealth = spell_boost(spell.shieldHealth, boosted);
        p->shieldUntil = now + 3000U;
    } else if (spell.type == HEAL) {
        p->poisonTicks = 0;
        p->healTicks = HEAL_PULSES; // recasts refresh
        // the boost's extra health comes as +1 on the first pulses
        p->healBonus = (uint8_t)(spell_boost(HEAL_PULSES * HEAL_PULSE, boosted) - HEAL_PULSES * HEAL_PULSE);
        p->healNext = now + 750U;
    }
    return CAST_OK;
}

void receiveSpell(struct Player *p, struct Spell spell, bool boosted, uint32_t now) {
    if (spell.type != ATTACK) return;
    if (spell.shape == BNS_SHAPE_S) {
        // Poison persists on the castle; shields absorb its individual ticks.
        if (!p->poisonTicks) p->poisonNext = now + 1000U;
        p->poisonTicks = POISON_TICKS;
        p->poisonBonus = (uint8_t)(spell_boost(POISON_TICKS * POISON_TICK, boosted) - POISON_TICKS * POISON_TICK);
        return;
    }
    const int hit = damage(p, spell_boost(-spell.healthEffect, boosted), now);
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
    if (p->poisonTicks && due(now, p->poisonNext)) {
        --p->poisonTicks;
        p->poisonNext += 1000U;
        const int bonus = p->poisonBonus != 0;
        p->poisonBonus -= (uint8_t)bonus;
        damage(p, POISON_TICK + bonus, now);
    }
    if (p->healTicks && due(now, p->healNext)) {
        --p->healTicks;
        p->healNext += 750U;
        const int bonus = p->healBonus != 0;
        p->healBonus -= (uint8_t)bonus;
        if (p->health > 0) {
            p->health += HEAL_PULSE + bonus;
            if (p->health > MAX_HEALTH) p->health = MAX_HEALTH;
        }
    }
    player_track_health(p, now);
}

cast_result_t castShape(struct Player *p, bns_shape_t shape, bool boosted, uint32_t now,
                        const struct Spell **spell_out) {
    const struct Spell *spell = spellForShape(shape);
    *spell_out = spell;
    if (spell == NULL) return CAST_NO_SPELL;
    const cast_result_t result = castSpell(p, *spell, boosted, now);
    if (result == CAST_OK && boosted) p->perfectMs = now;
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
