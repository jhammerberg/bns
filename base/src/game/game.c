#include "game.h"
#include "hub75.h"
#include "hud.h"
#include "scene.h"

static void report(game_t *game, game_event_t event) {
    game->events |= 1UL << event;
}

uint32_t game_take_events(game_t *game) {
    const uint32_t events = game->events;
    game->events = 0;
    return events;
}

static void reset_player(struct Player *p, uint32_t now_ms) {
    *p = (struct Player){
        .health = MAX_HEALTH,
        .mana = STARTING_MANA,
        .lastCast = NULL,
        .hitMs = now_ms - 100000U, // long ago: no flash at the start
        .perfectMs = now_ms - 100000U,
        .shownFrom = MAX_HEALTH,
        .shownTo = MAX_HEALTH,
        .shownMs = now_ms,
    };
}

uint32_t effect_impact_ms(const effect_t *effect) {
    static const uint32_t times[] = {FIREBALL_FLIGHT_MS, LIGHTNING_STRIKE_MS, POISON_FLIGHT_MS, METEOR_FLIGHT_MS};
    return times[effect->kind];
}

uint32_t effect_total_ms(const effect_t *effect) {
    static const uint32_t times[] = {FIREBALL_TOTAL_MS, LIGHTNING_TOTAL_MS, POISON_TOTAL_MS, METEOR_TOTAL_MS};
    return times[effect->kind];
}

static void land(game_t *game, effect_t *effect, uint32_t now_ms) {
    struct Player *target = &game->players[1 - effect->caster];
    const int before = target->health;
    receiveSpell(target, *effect->spell, effect->boosted, now_ms);
    static const game_event_t hits[] = {GAME_EVENT_FIREBALL_HIT, GAME_EVENT_LIGHTNING_HIT,
                                        GAME_EVENT_POISON_HIT, GAME_EVENT_METEOR_HIT};
    report(game, effect->kind != EFFECT_POISON && target->health == before
                     ? GAME_EVENT_BLOCKED : hits[effect->kind]);
    effect->landed = true;
}

static void launch(game_t *game, uint8_t caster, const struct Spell *spell, bool boosted, uint32_t now_ms) {
    const effect_kind_t kind = spell->shape == BNS_SHAPE_ZIGZAG ? EFFECT_LIGHTNING :
                               spell->shape == BNS_SHAPE_S ? EFFECT_POISON :
                               spell->shape == BNS_SHAPE_HOURGLASS ? EFFECT_METEOR : EFFECT_FIREBALL;
    static const game_event_t casts[] = {GAME_EVENT_FIREBALL_CAST, GAME_EVENT_LIGHTNING_CAST,
                                         GAME_EVENT_POISON_CAST, GAME_EVENT_METEOR_CAST};
    report(game, casts[kind]);
    for (int i = 0; i < MAX_EFFECTS; ++i) {
        effect_t *e = &game->effects[i];
        if (!e->active) {
            *e = (effect_t){
                .active = true,
                .kind = kind,
                .caster = caster,
                .boosted = boosted,
                .start_ms = now_ms,
                .spell = spell,
            };
            return;
        }
    }
    // game_cast reserves capacity before charging mana; never bypass the windup.
}

static void enter(game_t *game, game_phase_t phase, uint32_t now_ms) {
    game->phase = phase;
    game->phase_start_ms = now_ms;
    game->last_regen_ms = now_ms;
    game->last_update_ms = now_ms;
}

static bool match_over(const game_t *game) {
    return game->wins[0] >= MATCH_WINS_REQUIRED || game->wins[1] >= MATCH_WINS_REQUIRED;
}

static void start_round(game_t *game, uint32_t now_ms) {
    const uint8_t wins0 = game->wins[0], wins1 = game->wins[1];
    *game = (game_t){.wins = {wins0, wins1}};
    reset_player(&game->players[0], now_ms);
    reset_player(&game->players[1], now_ms);
    for (int i = 0; i < MAX_EFFECTS; ++i) {
        game->effects[i].active = false;
    }
    game->count_ticks = 0;
    enter(game, GAME_COUNTDOWN ? PHASE_COUNTDOWN : PHASE_PLAYING, now_ms);
}

void game_init(game_t *game, uint32_t now_ms) {
    *game = (game_t){0};
    enter(game, PHASE_MENU, now_ms);
}

void game_cast(game_t *game, uint8_t wand_id, bns_shape_t shape, bool perfect, uint32_t now_ms) {
    if (wand_id < 1 || wand_id > 2 || !spellForShape(shape)) {
        return;
    }
    // The frame tick leaves the final result after five seconds. Consume all
    // casts polled on that result frame before the menu is shown.
    if (game->phase == PHASE_OVER && match_over(game)) {
        return;
    }
    game_tick(game, now_ms); // resolve due hits/stun expiration before accepting input
    switch (game->phase) {
    case PHASE_MENU:
        if (GAME_COUNTDOWN) enter(game, PHASE_BOOK_CLOSING, now_ms);
        else start_round(game, now_ms);
        break;
    case PHASE_BOOK_CLOSING:
    case PHASE_COUNTDOWN:
        break; // too early
    case PHASE_PLAYING: {
        const uint8_t caster = (uint8_t)(wand_id - 1);
        const struct Spell *spell = spellForShape(shape);
        bool space = false;
        for (int i = 0; i < MAX_EFFECTS; ++i) space |= !game->effects[i].active;
        if (spell->type == ATTACK && !space) {
            game->players[caster].lastCast = spell;
            game->players[caster].lastCastMs = now_ms;
            game->players[caster].lastCastFailed = true;
            report(game, GAME_EVENT_FIZZLE);
            break;
        }
        const cast_result_t result = castShape(&game->players[caster], shape, perfect, now_ms, &spell);
        if (result == CAST_OK && perfect) {
            report(game, GAME_EVENT_PERFECT);
        }
        if (result != CAST_OK) {
            report(game, GAME_EVENT_FIZZLE);
        } else if (spell->type == ATTACK) {
            launch(game, caster, spell, perfect, now_ms);
        } else {
            report(game, spell->type == SHIELD ? GAME_EVENT_SHIELD_UP : GAME_EVENT_HEAL);
        }
        break;
    }
    case PHASE_OVER:
        if (!match_over(game) && now_ms - game->phase_start_ms >= RESTART_LOCKOUT_MS) {
            start_round(game, now_ms);
        }
        break;
    }
}

static void regen_mana(struct Player *p) {
    p->mana += MANA_REGEN_RATE;
    if (p->mana > MAX_MANA) {
        p->mana = MAX_MANA;
    }
}

void game_tick(game_t *game, uint32_t now_ms) {
    switch (game->phase) {
    case PHASE_MENU:
        break;
    case PHASE_BOOK_CLOSING:
        if (now_ms - game->phase_start_ms >= BOOK_CLOSE_MS) {
            start_round(game, now_ms);
        }
        break;
    case PHASE_COUNTDOWN:
        if (now_ms - game->phase_start_ms >= COUNTDOWN_MS) {
            enter(game, PHASE_PLAYING, now_ms);
            report(game, GAME_EVENT_ROUND_START);
        } else if ((now_ms - game->phase_start_ms) / 1000U >= game->count_ticks) {
            game->count_ticks++;
            report(game, GAME_EVENT_COUNT_TICK);
        }
        break;
    case PHASE_PLAYING:
        // Walk event deadlines, not frames: a slow frame must not let healing
        // jump ahead of an impact or allow expired shields to absorb old ticks.
        while (game->phase == PHASE_PLAYING) {
            uint32_t delay = game->last_regen_ms + MANA_REGEN_MS - game->last_update_ms;
            for (int i = 0; i < 2; ++i) {
                const uint32_t d = player_next_delay(&game->players[i], game->last_update_ms);
                if (d < delay) delay = d;
            }
            for (int i = 0; i < MAX_EFFECTS; ++i) {
                const effect_t *e = &game->effects[i];
                if (!e->active) continue;
                const uint32_t deadline = e->start_ms + (e->landed ? effect_total_ms(e) : effect_impact_ms(e));
                const uint32_t d = deadline - game->last_update_ms;
                if (d < delay) delay = d;
            }
            if (delay > now_ms - game->last_update_ms) break;
            const uint32_t at = game->last_update_ms + delay;
            game->last_update_ms = at;
            for (int i = 0; i < 2; ++i) player_tick(&game->players[i], at);
            if (at - game->last_regen_ms >= MANA_REGEN_MS) {
                game->last_regen_ms += MANA_REGEN_MS;
                regen_mana(&game->players[0]);
                regen_mana(&game->players[1]);
            }
            for (int i = 0; i < MAX_EFFECTS; ++i) {
                effect_t *e = &game->effects[i];
                if (!e->active) continue;
                const uint32_t age = at - e->start_ms;
                if (!e->landed && age >= effect_impact_ms(e)) land(game, e, at);
                if (age >= effect_total_ms(e)) e->active = false;
            }
            for (int i = 0; i < 2; ++i) player_track_health(&game->players[i], at);
            if (game->players[0].health <= 0 || game->players[1].health <= 0) {
                if (game->players[0].health > 0) ++game->wins[0];
                else if (game->players[1].health > 0) ++game->wins[1];
                enter(game, PHASE_OVER, at);
                report(game, GAME_EVENT_GAME_OVER);
            }
        }
        if (game->phase == PHASE_PLAYING) game->last_update_ms = now_ms;
        break;
    case PHASE_OVER:
        if (match_over(game) && now_ms - game->phase_start_ms >= MATCH_RESULT_MS) {
            game_init(game, now_ms);
        }
        break;
    }
}

// One panel's view of the game for `me` against `opponent`.
static void draw_view(const game_t *game, uint32_t viewer, uint32_t now_ms) {
    const struct Player *me = &game->players[viewer];
    hub75_clear();
    switch (game->phase) {
    case PHASE_MENU:
        draw_main_menu(0);
        break;
    case PHASE_BOOK_CLOSING:
        draw_main_menu(now_ms - game->phase_start_ms);
        break;
    case PHASE_COUNTDOWN: {
        const uint32_t elapsed = now_ms - game->phase_start_ms;
        draw_countdown_number((char)('3' - (char)(elapsed / 1000U)));
        draw_match_score(game->wins[viewer], game->wins[1U - viewer], 45);
        break;
    }
    case PHASE_PLAYING:
        scene_draw(game, viewer, now_ms);                       // castles + spells
        draw_game(me, &game->players[1U - viewer], now_ms);     // HUD on top
        // Between the mirrored health bars, own wins first.
        draw_match_score(game->wins[viewer], game->wins[1U - viewer], HEALTH_SCORE_Y);
        break;
    case PHASE_OVER: {
        const int result = me->health > 0 ? 1 : game->players[1U - viewer].health > 0 ? -1 : 0;
        const uint32_t elapsed = now_ms - game->phase_start_ms;
        if (match_over(game)) {
            draw_victory_screen(result, elapsed, true);
            draw_match_score(game->wins[viewer], game->wins[1U - viewer], 45);
        } else {
            draw_round_result(result, elapsed, game->wins[viewer], game->wins[1U - viewer],
                              me, &game->players[1U - viewer]);
        }
        break;
    }
    }
}

// Each player sees their own panel: player 1 on panel 0 (wired to the XMC),
// player 2 on panel 1. With a single panel only player 1's view is drawn.
void game_draw(const game_t *game, uint32_t now_ms) {
    hub75_select_panel(0);
    draw_view(game, 0, now_ms);
    if (HUB75_PANELS > 1) {
        hub75_select_panel(1);
        draw_view(game, 1, now_ms);
        hub75_select_panel(0);
    }
}
