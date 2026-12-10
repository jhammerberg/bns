#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "hub75_fb.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static game_t fresh(uint32_t now) {
    game_t g;
    game_init(&g, now);
    assert(g.phase == PHASE_MENU);
    game_cast(&g, 1, BNS_SHAPE_V, false, now);
    assert(g.phase == PHASE_PLAYING);
    assert(g.players[0].mana == 50 && g.players[1].mana == 50);
    return g;
}

static void snapshot(game_t *g, uint32_t now, const char *path) {
    enum { SCALE = 5, W = 128 * SCALE, H = 64 * SCALE };
    static unsigned char pixels[H][W][3];
    hub75_fb_reset();
    game_draw(g, now);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const int panel = x / (64 * SCALE);
        const int col = HUB75_PANEL_COLUMN(panel) + (x / SCALE) % 64;
        const unsigned c = (*hub75_back)[y / SCALE][col];
        pixels[y][x][0] = ((c >> 8) & 15) * 17;
        pixels[y][x][1] = ((c >> 4) & 15) * 17;
        pixels[y][x][2] = (c & 15) * 17;
    }
    assert(stbi_write_png(path, W, H, 3, pixels, W * 3));
}

static void fire_and_shield(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_V, false, 0);
    game_tick(&g, 699); assert(g.players[1].health == 100);
    game_tick(&g, 700); assert(g.players[1].health == 85);
    snapshot(&g, 700, "out/fireball.png");
    game_tick(&g, 3700); assert(g.players[1].health == 85); // no burn

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_V, false, 0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 600); // reactive shield
    game_tick(&g, 700);
    assert(g.players[1].health == 100 && g.players[1].shieldHealth == 10);
    game_tick(&g, 5599); assert(g.players[1].shieldActive);
    game_tick(&g, 5600); assert(!g.players[1].shieldActive);
}

static void stun(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, false, 0);
    game_cast(&g, 2, BNS_SHAPE_V, false, 0);
    game_tick(&g, 450);
    assert(g.players[1].health == 80 && g.players[1].stunned);
    const int mana = g.players[1].mana;
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 500);
    assert(g.players[1].mana == mana && !g.players[1].shieldActive && g.players[1].lastCastFailed);
    snapshot(&g, 500, "out/stun.png");
    game_tick(&g, 700); assert(g.players[0].health == 85); // launched attacks survive stun
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 2449);
    assert(g.players[1].stunned && !g.players[1].shieldActive && g.players[1].lastCastFailed);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 2450);
    assert(!g.players[1].stunned && g.players[1].shieldActive);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 0);
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, false, 0);
    game_tick(&g, 450);
    assert(g.players[1].health == 100 && !g.players[1].stunned && g.players[1].shieldActive);
    assert(g.players[1].shieldHealth == 5);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 0);
    g.players[1].shieldHealth = 5;
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, false, 0);
    game_tick(&g, 450);
    assert(g.players[1].health == 85 && g.players[1].stunned);
    g.players[0].mana = 100;
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, false, 500);
    game_tick(&g, 950); assert(g.players[1].stunUntil == 2950); // refresh, not stack
}

static void poison_and_heal(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_S, false, 0);
    game_tick(&g, 500); assert(g.players[1].health == 100 && g.players[1].poisonTicks == 6);
    snapshot(&g, 500, "out/poison.png");
    game_tick(&g, 6500); assert(g.players[1].health == 76 && !g.players[1].poisonTicks);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 0);
    game_cast(&g, 1, BNS_SHAPE_S, false, 0);
    game_tick(&g, 6500); assert(g.players[1].health == 92); // four ticks absorbed before expiry

    g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 1, BNS_SHAPE_S, false, 0);
    game_tick(&g, 1500); assert(g.players[1].health == 46);
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, false, 1500);
    assert(!g.players[1].poisonTicks && g.players[1].healTicks == 4);
    game_tick(&g, 2250); assert(g.players[1].health == 51);
    snapshot(&g, 2250, "out/heal.png");
    game_tick(&g, 4500); assert(g.players[1].health == 66);

    g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, false, 0);
    game_cast(&g, 1, BNS_SHAPE_V, false, 100);
    game_tick(&g, 800); assert(g.players[1].health == 40 && !g.players[1].healTicks);
    game_tick(&g, 3800); assert(g.players[1].health == 40);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_V, false, 0);
    game_tick(&g, 700);
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, false, 700);
    game_tick(&g, 3700); assert(g.players[1].health == 100); // capped

    g = fresh(0);
    g.players[0].mana = 100;
    game_cast(&g, 1, BNS_SHAPE_S, false, 0);
    game_cast(&g, 1, BNS_SHAPE_S, false, 1000);
    game_tick(&g, 1500); assert(g.players[1].health == 96 && g.players[1].poisonTicks == 6);
    game_tick(&g, 7500); assert(g.players[1].health == 72); // one tick each second
}

static void meteor_and_reset(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 0);
    assert(g.players[0].mana == 0);
    game_tick(&g, 3200); snapshot(&g, 3200, "out/meteor-warning.png");
    game_tick(&g, 3499); assert(g.players[1].health == 100);
    game_tick(&g, 3500); assert(g.players[1].health == 60);
    snapshot(&g, 3550, "out/meteor-impact.png");

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 1500);
    game_tick(&g, 3500); assert(g.players[1].health == 85 && !g.players[1].shieldActive);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 1500);
    game_tick(&g, 5000); assert(g.players[1].health == 60); // expiration precedes simultaneous impact

    g = fresh(0);
    g.players[1].health = 30;
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 0);
    game_tick(&g, 3500); assert(g.phase == PHASE_OVER);
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, false, 5499); assert(g.phase == PHASE_OVER);
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, false, 5500);
    assert(g.phase == PHASE_PLAYING && g.players[1].health == 100 && g.players[1].mana == 50);
    assert(!g.events && !g.players[1].healTicks && !g.players[1].stunned);
    for (int i = 0; i < MAX_EFFECTS; ++i) assert(!g.effects[i].active);
}

static void scheduling(void) {
    const uint32_t start = UINT32_MAX - 500U;
    game_t g = fresh(start);
    game_cast(&g, 1, BNS_SHAPE_V, false, start);
    game_tick(&g, start + 3700U); assert(g.players[1].health == 85);

    game_t a = fresh(0), b = fresh(0);
    a.players[0].mana = b.players[0].mana = 100;
    game_cast(&a, 1, BNS_SHAPE_S, false, 0); game_cast(&b, 1, BNS_SHAPE_S, false, 0);
    game_cast(&a, 1, BNS_SHAPE_HOURGLASS, false, 0); game_cast(&b, 1, BNS_SHAPE_HOURGLASS, false, 0);
    game_cast(&a, 2, BNS_SHAPE_CIRCLE, false, 0); game_cast(&b, 2, BNS_SHAPE_CIRCLE, false, 0);
    for (uint32_t t = 0; t <= 7000; t += 10) game_tick(&a, t);
    game_tick(&b, 7000);
    assert(memcmp(&a, &b, sizeof a) == 0);

    g = fresh(0);
    for (int i = 0; i < MAX_EFFECTS; ++i) {
        g.players[0].mana = MAX_MANA;
        game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 0);
    }
    const int mana = g.players[0].mana;
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 0);
    assert(g.players[0].mana == mana && g.players[1].health == 100 && g.players[0].lastCastFailed);
    game_cast(&g, 1, BNS_SHAPE_NONE, false, 0); assert(g.players[0].mana == mana);
}

static void interactions(void) {
    game_t g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, false, 0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, false, 0);
    game_cast(&g, 1, BNS_SHAPE_V, false, 0);
    game_tick(&g, 3000);
    assert(g.players[1].health == 70); // shielded damage does not interrupt healing

    g = fresh(0);
    g.players[0].health = 50;
    g.players[0].mana = 100;
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, false, 0);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, false, 500);
    game_tick(&g, 3500);
    assert(g.players[0].health == 70); // refresh cannot double the healing rate

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, false, 0);
    game_cast(&g, 1, BNS_SHAPE_V, false, 0);
    assert(g.players[0].mana == 0 && g.players[0].lastCastFailed);

    g = fresh(0);
    g.players[0].health = g.players[1].health = 4;
    game_cast(&g, 1, BNS_SHAPE_S, false, 0);
    game_cast(&g, 2, BNS_SHAPE_S, false, 0);
    game_tick(&g, 1500);
    assert(g.phase == PHASE_OVER && !g.players[0].health && !g.players[1].health);
    snapshot(&g, 1500, "out/draw.png");
    game_cast(&g, 1, BNS_SHAPE_S, false, 3500);
    assert(!g.players[0].poisonTicks && !g.players[1].poisonTicks);
    game_tick(&g, 9500); assert(g.players[0].health == 100);
}

// near-perfect gestures: +10%, rounded half up
static void perfect_boost(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_V, true, 0); // fireball 15 -> 17
    game_tick(&g, 700); assert(g.players[1].health == 83);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, true, 0); // lightning 20 -> 22
    game_tick(&g, 450); assert(g.players[1].health == 78 && g.players[1].stunned);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, true, 0); // meteor 40 -> 44
    game_tick(&g, 3500); assert(g.players[1].health == 56);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, true, 0); // shield 25 -> 28
    assert(g.players[1].shieldHealth == 28);
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, false, 0);
    game_tick(&g, 450); assert(g.players[1].health == 100 && g.players[1].shieldHealth == 8);

    g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, true, 0); // heal 4 x 5 = 20 -> 6 + 6 + 5 + 5 = 22
    game_tick(&g, 750); assert(g.players[1].health == 56);
    game_tick(&g, 3000); assert(g.players[1].health == 72 && !g.players[1].healTicks);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_S, true, 0); // poison 6 x 4 = 24 -> 5 + 5 + 4 x 4 = 26
    game_tick(&g, 1500); assert(g.players[1].health == 95);
    game_tick(&g, 7000); assert(g.players[1].health == 74 && !g.players[1].poisonTicks);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_S, false, 0); // unboosted baseline
    game_tick(&g, 7000); assert(g.players[1].health == 76);

    g = fresh(0); // the boost doesn't change the mana cost
    game_cast(&g, 1, BNS_SHAPE_V, true, 0);
    assert(g.players[0].mana == 30);

    // gold sparks and a chime only for a perfect cast that succeeds
    g = fresh(1000);
    game_cast(&g, 1, BNS_SHAPE_V, false, 1000);
    assert(!(game_take_events(&g) & (1UL << GAME_EVENT_PERFECT)) && g.players[0].perfectMs != 1000);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, true, 1000);
    assert(game_take_events(&g) & (1UL << GAME_EVENT_PERFECT) && g.players[1].perfectMs == 1000);
    snapshot(&g, 1200, "out/perfect.png");
    g.players[0].mana = 0; // fizzles: no sparks, no chime
    game_cast(&g, 1, BNS_SHAPE_V, true, 1300);
    assert(!(game_take_events(&g) & (1UL << GAME_EVENT_PERFECT)) && g.players[0].perfectMs != 1300);
}

static void best_of_three(void) {
    // Both players can sweep or win a deciding third round. Draws at 1-0
    // preserve the score, and each restart must clear combat state.
    for (int winner = 0; winner < 2; ++winner) for (int split = 0; split < 2; ++split) {
        game_t g = fresh(0);
        uint32_t now = 0;
        assert(!g.wins[0] && !g.wins[1]);
        const int outcomes[] = {winner, -1, split ? 1 - winner : winner, winner};
        const int rounds = split ? 4 : 3;
        for (int r = 0; r < rounds; ++r) {
            const int victor = outcomes[r];
            if (victor < 0) {
                g.players[0].health = g.players[1].health = 10;
                game_cast(&g, 1, BNS_SHAPE_V, false, now);
                game_cast(&g, 2, BNS_SHAPE_V, false, now);
            } else {
                g.players[1 - victor].health = 10;
                game_cast(&g, (uint8_t)(victor + 1), BNS_SHAPE_V, false, now);
            }
            now += FIREBALL_FLIGHT_MS;
            game_tick(&g, now);
            assert(g.phase == PHASE_OVER);
            assert(g.wins[winner] == (r == rounds - 1 ? 2 : 1));
            assert(g.wins[1 - winner] == (split && r >= 2 ? 1 : 0));
            const uint8_t w0 = g.wins[0], w1 = g.wins[1];
            game_tick(&g, now + 100);
            assert(g.wins[0] == w0 && g.wins[1] == w1); // only award once
            if (winner == 0 && split) {
                snapshot(&g, now + 180, r == rounds - 1 ?
                         "out/match-early.png" : "out/round-early.png");
                snapshot(&g, now + 600, r == rounds - 1 ?
                         "out/match-middle.png" : "out/round-middle.png");
                snapshot(&g, now + 1200, r == rounds - 1 ?
                         "out/match-pop.png" : "out/round-pop.png");
                snapshot(&g, now + RESTART_LOCKOUT_MS, r == rounds - 1 ?
                         "out/match-victory.png" : "out/round-result.png");
            }
            game_cast(&g, 2, BNS_SHAPE_V, false, now + RESTART_LOCKOUT_MS - 1);
            assert(g.phase == PHASE_OVER);
            now += RESTART_LOCKOUT_MS;
            if (r == rounds - 1) {
                now += MATCH_RESULT_MS - RESTART_LOCKOUT_MS;
                game_tick(&g, now);
                assert(g.phase == PHASE_MENU);
            }
            game_cast(&g, 1, BNS_SHAPE_V, false, now);
            assert(g.phase == PHASE_PLAYING);
            assert(g.wins[0] == (r == rounds - 1 ? 0 : w0));
            assert(g.wins[1] == (r == rounds - 1 ? 0 : w1));
            for (int p = 0; p < 2; ++p) {
                assert(g.players[p].health == MAX_HEALTH && g.players[p].mana == STARTING_MANA);
                assert(!g.players[p].poisonTicks && !g.players[p].healTicks && !g.players[p].stunned);
            }
            for (int i = 0; i < MAX_EFFECTS; ++i) assert(!g.effects[i].active);
            if (winner == 0 && split && r == 0)
                snapshot(&g, now, "out/live-score.png");
        }
    }
}

int main(void) {
    fire_and_shield(); stun(); poison_and_heal(); meteor_and_reset(); scheduling(); interactions();
    perfect_boost();
    best_of_three();
    puts("PASS: combat timing, shields, stun, DOT, cleanse/heal, meteor, reset, wraparound, frame independence, perfect boost");
    return 0;
}
