#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2") // drawn every frame
#endif

#include "scene.h"
#include "anim_assets.h"
#include "fx.h"
#include "hud.h"
#include "sprite.h"
#include "spells.h"
#include "spell_fx.h"
#include "tween.h"

// ---- layout (play area rows 12..50) ----
// our castle, up close, standing on the ground at the bottom
#define OWN_X        17 // 30 wide -> centred on x = 32
#define OWN_Y        29 // rows 29..50, above the six-spell HUD
#define OWN_LAUNCH_Y 31
#define OWN_HIT_Y    38
#define OWN_CLOUD_Y  25
// the enemy castle, far away on the hills
#define FAR_X        25 // 15 wide -> centred on x = 32
#define FAR_Y        19 // rows 19..28
#define FAR_LAUNCH_Y 22
#define FAR_HIT_Y    23
#define FAR_CLOUD_Y  15
#define CENTER_X     32

#define HIT_FLASH_MS   150 // castle flashes white when damage lands
#define FIZZLE_MS      500 // failed cast: red symbol over our castle
#define BOLT_MS        250 // lightning visible after the strike
#define SKY_FLASH_MS   60
#define SPARKS_MS      600
#define PERFECT_MS     700 // gold sparks around a castle after a perfect cast

static const hub75_color_t FLASH_PALETTE[16] = {
    0, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE,
    HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE, HUB75_WHITE,
};
static const hub75_color_t FIRE_SPARKS[] = {
    HUB75_RGB(15, 15, 6), HUB75_RGB(15, 9, 0), HUB75_RGB(13, 3, 0), HUB75_RGB(5, 1, 0),
};
static const hub75_color_t ZAP_SPARKS[] = {
    HUB75_RGB(15, 15, 15), HUB75_RGB(13, 13, 6), HUB75_RGB(6, 6, 12), HUB75_RGB(2, 2, 5),
};
static const hub75_color_t GOLD_SPARKS[] = {
    HUB75_RGB(15, 15, 9), HUB75_RGB(15, 12, 0), HUB75_RGB(12, 8, 0), HUB75_RGB(5, 3, 0),
};

static int32_t isqrt(int32_t v) {
    int32_t r = 0;
    while ((r + 1) * (r + 1) <= v) {
        ++r;
    }
    return r;
}

// ---- background ----

static void sky(uint32_t now_ms, bool flash) {
    for (int32_t y = PLAY_AREA_Y; y < 34; ++y) {
        const hub75_color_t c = flash ? HUB75_RGB(3, 3, 6) : (y < 24 ? HUB75_RGB(0, 0, 2) : HUB75_RGB(0, 0, 1));
        hub75_fill_rect(0, y, (int32_t)HUB75_WIDTH, 1, c);
    }
    // twinkling stars
    for (uint32_t i = 0; i < 14; ++i) {
        const uint32_t h = fx_hash(77, i);
        const int32_t x = (int32_t)(h % HUB75_WIDTH);
        const int32_t y = PLAY_AREA_Y + (int32_t)((h >> 8) % 14U);
        const uint32_t level = 4 + ((h >> 16) + now_ms / 180U) % 8U; // 4..11
        const uint32_t twinkle = level > 8 ? 16 - level : level;
        hub75_set_pixel(x, y, HUB75_RGB(twinkle, twinkle, twinkle + 2));
    }
    // moon
    hub75_fill_rect(54, 14, 3, 3, HUB75_RGB(12, 12, 8));
    hub75_set_pixel(53, 15, HUB75_RGB(8, 8, 5));
    hub75_set_pixel(57, 15, HUB75_RGB(8, 8, 5));
    hub75_set_pixel(55, 13, HUB75_RGB(8, 8, 5));
    hub75_set_pixel(55, 17, HUB75_RGB(8, 8, 5));
}

static void land_and_hills(void) {
    for (int32_t x = 0; x < (int32_t)HUB75_WIDTH; ++x) {
        // rolling hills behind the far castle
        int32_t ridge = (x + 6) % 22 - 11;
        ridge = ridge < 0 ? -ridge : ridge;
        const int32_t top = 25 + ridge / 3;
        hub75_fill_rect(x, top, 1, 34 - top, HUB75_RGB(0, 2, 1));
        // the valley, then the ground our castle stands on
        hub75_fill_rect(x, 34, 1, 14, HUB75_RGB(0, 1, 0));
        hub75_fill_rect(x, 44, 1, 7, HUB75_RGB(1, 3, 0));
    }
}

// ---- castles and shields ----

static void castle(const anim_sprite_t *sprite, const anim_clip_t *clip, int32_t x, int32_t y,
                   const struct Player *owner, uint32_t now_ms) {
    const bool hit = now_ms - owner->hitMs < HIT_FLASH_MS;
    anim_draw(sprite, clip, now_ms, x, y, hit ? FLASH_PALETTE : NULL, 0);
}

// a shimmering dome over a castle while its shield is up
static void aura(int32_t cx, int32_t base_y, int32_t rx, int32_t ry, uint32_t now_ms) {
    for (int32_t dx = -rx; dx <= rx; ++dx) {
        const int32_t dy = ry * isqrt(rx * rx - dx * dx) / rx;
        const uint32_t phase = ((uint32_t)(dx + rx) + now_ms / 60U) % 8U;
        hub75_set_pixel(cx + dx, base_y - dy, phase < 2 ? HUB75_CYAN : HUB75_RGB(0, 6, 9));
    }
    for (int32_t dy = 0; dy <= ry; ++dy) { // steep sides
        const int32_t dx = rx * isqrt(ry * ry - dy * dy) / ry;
        const uint32_t phase = ((uint32_t)dy + now_ms / 60U) % 8U;
        const hub75_color_t c = phase < 2 ? HUB75_CYAN : HUB75_RGB(0, 6, 9);
        hub75_set_pixel(cx - dx, base_y - dy, c);
        hub75_set_pixel(cx + dx, base_y - dy, c);
    }
}

// A perfect cast: a gold burst from the castle top, then glints twinkling
// around the castle (a box `rx` either side of cx, `h` rows down from top_y).
static void perfect_sparks(int32_t cx, int32_t top_y, int32_t rx, int32_t h, uint32_t since,
                           uint32_t seed, uint32_t particles, uint32_t glints) {
    if (since >= PERFECT_MS) {
        return;
    }
    fx_burst(cx, top_y, since, PERFECT_MS, seed, particles, GOLD_SPARKS, 4);
    fx_burst(cx, top_y, since, PERFECT_MS, seed + 1U, particles / 2U, GOLD_SPARKS, 4);
    for (uint32_t i = 0; i < glints; ++i) {
        const uint32_t r = fx_hash(seed, i + 100U);
        const uint32_t start = (r >> 16) % (PERFECT_MS - 250U); // each glint lives 250 ms
        if (since < start || since - start >= 250U) {
            continue;
        }
        const int32_t x = cx - rx + (int32_t)((r & 0xFFU) % (uint32_t)(2 * rx + 1));
        const int32_t y = top_y + (int32_t)(((r >> 8) & 0xFFU) % (uint32_t)h);
        const bool bright = since - start < 125U; // a 4-point star, then a fading dot
        hub75_set_pixel(x, y, bright ? HUB75_RGB(15, 15, 11) : GOLD_SPARKS[2]);
        if (bright) {
            hub75_set_pixel(x - 1, y, GOLD_SPARKS[1]);
            hub75_set_pixel(x + 1, y, GOLD_SPARKS[1]);
            hub75_set_pixel(x, y - 1, GOLD_SPARKS[1]);
            hub75_set_pixel(x, y + 1, GOLD_SPARKS[1]);
        }
    }
}

// ---- spells ----

static void fireball(const effect_t *e, bool outgoing, bool hits_us, uint32_t age) {
    const int32_t from_y = outgoing ? OWN_LAUNCH_Y : FAR_LAUNCH_Y;
    const int32_t to_y = hits_us ? OWN_HIT_Y : FAR_HIT_Y;
    if (age < FIREBALL_FLIGHT_MS) {
        const int32_t t = tween_ease_in(tween_progress(age, FIREBALL_FLIGHT_MS));
        const int32_t y = tween_lerp(from_y, to_y, t);
        // a slight sideways arc so it isn't a dead-straight line
        const int32_t x = CENTER_X + (outgoing ? 1 : -1) * 6 * t * (TWEEN_ONE - t) / (TWEEN_ONE * TWEEN_ONE / 4);
        anim_draw_centered(&ANIM_FIREBALL, ANIM_FIREBALL_FLY, age, x, y, NULL,
                           outgoing ? 0 : ANIM_FLIP_V);
        return;
    }
    const uint32_t since = age - FIREBALL_FLIGHT_MS;
    if (!anim_finished(ANIM_EXPLOSION_BOOM, since)) {
        anim_draw_centered(&ANIM_EXPLOSION, ANIM_EXPLOSION_BOOM, since, CENTER_X, to_y, NULL, 0);
    }
    fx_burst(CENTER_X, to_y, since, SPARKS_MS, e->start_ms, hits_us ? 18 : 10, FIRE_SPARKS, 4);
}

static void lightning(const effect_t *e, bool hits_us, uint32_t age) {
    const int32_t cloud_y = hits_us ? OWN_CLOUD_Y : FAR_CLOUD_Y;
    const int32_t hit_y = hits_us ? OWN_HIT_Y : FAR_HIT_Y;
    const bool charged = age + 120 >= LIGHTNING_STRIKE_MS && age < LIGHTNING_STRIKE_MS + BOLT_MS;
    anim_draw_centered(&ANIM_CLOUD, charged ? ANIM_CLOUD_CHARGED : ANIM_CLOUD_CHURN, age,
                       CENTER_X, cloud_y, NULL, 0);
    if (age >= LIGHTNING_STRIKE_MS) {
        const uint32_t since = age - LIGHTNING_STRIKE_MS;
        if (since < BOLT_MS && (since / 40U) % 3U != 2U) { // flicker
            fx_bolt(CENTER_X, cloud_y + 3, CENTER_X + (int32_t)(e->start_ms % 5U) - 2, hit_y,
                    e->start_ms + since / 40U, HUB75_WHITE, HUB75_RGB(9, 9, 15));
        }
        fx_burst(CENTER_X, hit_y, since, SPARKS_MS, e->start_ms, hits_us ? 14 : 8, ZAP_SPARKS, 4);
    }
}

static bool lightning_just_struck(const game_t *game, uint32_t viewer, uint32_t now_ms) {
    for (int i = 0; i < MAX_EFFECTS; ++i) {
        const effect_t *e = &game->effects[i];
        const uint32_t age = now_ms - e->start_ms;
        if (e->active && e->kind == EFFECT_LIGHTNING && 1U - e->caster == viewer &&
            age >= LIGHTNING_STRIKE_MS && age < LIGHTNING_STRIKE_MS + SKY_FLASH_MS) {
            return true;
        }
    }
    return false;
}

// Status icons have shrinking duration bars; their particles identify the castle.
static void statuses(const struct Player *p, bool own, uint32_t now) {
    const int x = own ? 2 : 56;
    int row = own ? 27 : 13;
    const bool active[] = {p->poisonTicks != 0, p->stunned, p->healTicks != 0};
    const sprite_t *icons[] = {&SPRITE_POISON, &SPRITE_LIGHTNING, &SPRITE_HEAL};
    const hub75_color_t colors[] = {HUB75_GREEN, HUB75_YELLOW, HUB75_CYAN};
    const uint32_t left[] = {
        p->poisonTicks ? p->poisonNext - now + (p->poisonTicks - 1U) * 1000U : 0,
        p->stunned ? p->stunUntil - now : 0,
        p->healTicks ? p->healNext - now + (p->healTicks - 1U) * 750U : 0,
    };
    const uint32_t duration[] = {6000, 1000, 3000};
    for (int i = 0; i < 3; ++i) {
        if (!active[i]) continue;
        hub75_fill_rect(x - 1, row - 1, 7, 8, HUB75_BLACK);
        sprite_draw(icons[i], x, row);
        hub75_fill_rect(x, row + 5, (int)((left[i] * 5U + duration[i] - 1) / duration[i]), 1, colors[i]);
        row += 7;
        const int base = own ? OWN_HIT_Y : FAR_HIT_Y;
        for (int j = 0; i != 0 && j < 5; ++j) { // poison (0) has its own mist
            const int dx = (int)((now / 90U + (uint32_t)j * 7U) % 23U) - 11;
            const int dy = (int)((now / 120U + (uint32_t)j * 3U) % 8U);
            hub75_set_pixel(CENTER_X + dx, base - dy, colors[i]);
        }
    }
    if (p->poisonTicks) {
        const uint32_t remaining = p->poisonNext - now + (p->poisonTicks - 1U) * 1000U;
        spell_poison_mist(own ? OWN_HIT_Y : FAR_HIT_Y, own, now, remaining);
    }
    if (p->shieldActive) {
        const int y = own ? OWN_Y + 21 : FAR_Y + 9;
        hub75_fill_rect(CENTER_X - 8, y, p->shieldHealth * 16 / 20, 1, HUB75_CYAN);
    }
}

// ---- the scene ----

void scene_draw(const game_t *game, uint32_t viewer, uint32_t now_ms) {
    const struct Player *me = &game->players[viewer];
    const struct Player *enemy = &game->players[1U - viewer];

    sky(now_ms, lightning_just_struck(game, viewer, now_ms));
    land_and_hills();

    castle(&ANIM_CASTLE_FAR, ANIM_CASTLE_FAR_IDLE, FAR_X, FAR_Y, enemy, now_ms);
    if (enemy->shieldActive) {
        aura(CENTER_X, FAR_Y + 9, 9, 11, now_ms);
    }
    castle(&ANIM_CASTLE, ANIM_CASTLE_IDLE, OWN_X, OWN_Y, me, now_ms);
    if (me->shieldActive) {
        aura(CENTER_X, OWN_Y + 21, 17, 23, now_ms);
    }

    for (int i = 0; i < MAX_EFFECTS; ++i) {
        const effect_t *e = &game->effects[i];
        if (!e->active) {
            continue;
        }
        const uint32_t age = now_ms - e->start_ms;
        const bool outgoing = e->caster == viewer;
        if (e->kind == EFFECT_FIREBALL) {
            fireball(e, outgoing, !outgoing, age);
        } else if (e->kind == EFFECT_LIGHTNING) {
            lightning(e, !outgoing, age);
        } else if (e->kind == EFFECT_POISON) {
            spell_poison_draw(outgoing ? OWN_LAUNCH_Y : FAR_LAUNCH_Y,
                              outgoing ? FAR_HIT_Y : OWN_HIT_Y, !outgoing, age, e->start_ms);
        } else {
            spell_meteor_draw(outgoing ? FAR_HIT_Y : OWN_HIT_Y, !outgoing, age, e->start_ms);
        }
    }
    // ours up close (castle rows 29..50), theirs small in the distance (19..28)
    perfect_sparks(CENTER_X, OWN_Y, 16, 20, now_ms - me->perfectMs, me->perfectMs, 16, 10);
    perfect_sparks(CENTER_X, FAR_Y, 8, 9, now_ms - enemy->perfectMs, enemy->perfectMs, 8, 5);
    statuses(me, true, now_ms);
    statuses(enemy, false, now_ms);

    // a recognised shape that couldn't be cast: red symbol over our castle
    if (me->lastCast && me->lastCastFailed && now_ms - me->lastCastMs < FIZZLE_MS) {
        sprite_draw_scaled_tinted(me->lastCast->symbol, CENTER_X - 5, OWN_Y - 9, 2, HUB75_RED);
    }
}
