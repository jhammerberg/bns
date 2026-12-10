#include <assert.h>
#include <stdio.h>
#include "game.h"

static void countdown(game_t *g, uint32_t start) {
    assert(g->phase == PHASE_COUNTDOWN);
    for (uint32_t second = 0; second < 3; ++second) {
        game_tick(g, start + second * 1000U);
        assert(game_take_events(g) == (1UL << GAME_EVENT_COUNT_TICK));
    }
    game_cast(g, 1, BNS_SHAPE_V, false, start + COUNTDOWN_MS - 1);
    assert(g->phase == PHASE_COUNTDOWN);
    assert(g->players[0].mana == STARTING_MANA);
    for (int i = 0; i < MAX_EFFECTS; ++i) assert(!g->effects[i].active);
    game_tick(g, start + COUNTDOWN_MS);
    assert(g->phase == PHASE_PLAYING);
    assert(game_take_events(g) == (1UL << GAME_EVENT_ROUND_START));
}

static uint32_t finish_book_turn(game_t *g, uint32_t start) {
    assert(g->phase == PHASE_BOOK_CLOSING);
    game_cast(g, 1, BNS_SHAPE_V, false, start + BOOK_CLOSE_MS - 1);
    assert(g->phase == PHASE_BOOK_CLOSING && game_take_events(g) == 0);
    game_tick(g, start + BOOK_CLOSE_MS);
    assert(g->phase == PHASE_COUNTDOWN);
    return start + BOOK_CLOSE_MS;
}

int main(void) {
    game_t g;
    uint32_t now = 0;
    game_init(&g, now);
    now += 10000;
    game_tick(&g, now);
    game_cast(&g, 1, BNS_SHAPE_NONE, false, now);
    assert(g.phase == PHASE_MENU && game_take_events(&g) == 0);
    game_cast(&g, 2, BNS_SHAPE_HOURGLASS, true, now);
    now = finish_book_turn(&g, now);
    countdown(&g, now);
    // Win, draw/replay, then match-winning round and a fresh match.
    for (int round = 0; round < 3; ++round) {
        now += COUNTDOWN_MS;
        g.players[1].health = 10;
        if (round == 1) g.players[0].health = 10;
        game_cast(&g, 1, BNS_SHAPE_V, false, now);
        if (round == 1) game_cast(&g, 2, BNS_SHAPE_V, false, now);
        now += FIREBALL_FLIGHT_MS;
        game_tick(&g, now);
        assert(g.phase == PHASE_OVER);
        assert(g.wins[0] == (round == 2 ? 2 : 1) && g.wins[1] == 0);
        game_cast(&g, 2, BNS_SHAPE_V, false, now + RESTART_LOCKOUT_MS - 1);
        assert(g.phase == PHASE_OVER);
        now += RESTART_LOCKOUT_MS;
        if (round == 2) {
            game_cast(&g, 2, BNS_SHAPE_V, false, now);
            now += MATCH_RESULT_MS - RESTART_LOCKOUT_MS;
            game_tick(&g, now - 1);
            assert(g.phase == PHASE_OVER);
            game_tick(&g, now);
            assert(g.phase == PHASE_MENU);
        }
        game_cast(&g, 2, BNS_SHAPE_V, false, now);
        if (round == 2) now = finish_book_turn(&g, now);
        assert(g.wins[0] == (round == 2 ? 0 : 1) && g.wins[1] == 0);
        countdown(&g, now);
    }
    puts("PASS: countdown before initial round, next round, draw replay, and new match");
    return 0;
}
