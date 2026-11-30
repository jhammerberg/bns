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
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, 0);
    game_tick(&g, 699); assert(g.players[1].health == 100);
    game_tick(&g, 700); assert(g.players[1].health == 90 && g.players[1].burnTicks == 3);
    snapshot(&g, 700, "out/burn.png");
    game_tick(&g, 3700); assert(g.players[1].health == 84 && !g.players[1].burnTicks);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, 0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 600); // reactive shield
    game_tick(&g, 700);
    assert(g.players[1].health == 100 && g.players[1].shieldHealth == 10 && !g.players[1].burnTicks);
    game_tick(&g, 3600); assert(!g.players[1].shieldActive);
}

static void stun(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, 0);
    game_cast(&g, 2, BNS_SHAPE_TRIANGLE, 0);
    game_tick(&g, 450);
    assert(g.players[1].health == 80 && g.players[1].stunned);
    const int mana = g.players[1].mana;
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 500);
    assert(g.players[1].mana == mana && !g.players[1].shieldActive && g.players[1].lastCastFailed);
    snapshot(&g, 500, "out/stun.png");
    game_tick(&g, 700); assert(g.players[0].health == 90); // launched attacks survive stun
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 1450);
    assert(!g.players[1].stunned && g.players[1].shieldActive);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 0);
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, 0);
    game_tick(&g, 450);
    assert(g.players[1].health == 100 && !g.players[1].stunned && !g.players[1].shieldActive);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 0);
    g.players[1].shieldHealth = 5;
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, 0);
    game_tick(&g, 450);
    assert(g.players[1].health == 85 && g.players[1].stunned);
    g.players[0].mana = 100;
    game_cast(&g, 1, BNS_SHAPE_ZIGZAG, 500);
    game_tick(&g, 950); assert(g.players[1].stunUntil == 1950); // refresh, not stack
}

static void poison_and_heal(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_S, 0);
    game_tick(&g, 500); assert(g.players[1].health == 100 && g.players[1].poisonTicks == 6);
    snapshot(&g, 500, "out/poison.png");
    game_tick(&g, 6500); assert(g.players[1].health == 76 && !g.players[1].poisonTicks);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 0);
    game_cast(&g, 1, BNS_SHAPE_S, 0);
    game_tick(&g, 6500); assert(g.players[1].health == 84); // two ticks absorbed before expiry

    g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 1, BNS_SHAPE_S, 0);
    game_tick(&g, 1500); assert(g.players[1].health == 46);
    game_cast(&g, 2, BNS_SHAPE_V, 1500);
    assert(!g.players[1].poisonTicks && g.players[1].healTicks == 4);
    game_tick(&g, 2250); assert(g.players[1].health == 51);
    snapshot(&g, 2250, "out/heal.png");
    game_tick(&g, 4500); assert(g.players[1].health == 66);

    g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 2, BNS_SHAPE_V, 0);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, 100);
    game_tick(&g, 800); assert(g.players[1].health == 45 && !g.players[1].healTicks);
    game_tick(&g, 3800); assert(g.players[1].health == 39);

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, 0);
    game_tick(&g, 700);
    game_cast(&g, 2, BNS_SHAPE_V, 700);
    assert(!g.players[1].burnTicks);
    game_tick(&g, 3700); assert(g.players[1].health == 100); // capped

    g = fresh(0);
    g.players[0].mana = 100;
    game_cast(&g, 1, BNS_SHAPE_S, 0);
    game_cast(&g, 1, BNS_SHAPE_S, 1000);
    game_tick(&g, 1500); assert(g.players[1].health == 96 && g.players[1].poisonTicks == 6);
    game_tick(&g, 7500); assert(g.players[1].health == 72); // one tick each second
}

static void meteor_and_reset(void) {
    game_t g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 0);
    assert(g.players[0].mana == 0);
    game_tick(&g, 1700); snapshot(&g, 1700, "out/meteor-warning.png");
    game_tick(&g, 1999); assert(g.players[1].health == 100);
    game_tick(&g, 2000); assert(g.players[1].health == 65);
    snapshot(&g, 2050, "out/meteor-impact.png");

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 1500);
    game_tick(&g, 2000); assert(g.players[1].health == 85 && !g.players[1].shieldActive);

    g = fresh(0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 1001);
    game_tick(&g, 3001); assert(g.players[1].health == 65); // shield expires first

    g = fresh(0);
    g.players[1].health = 30;
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 0);
    game_tick(&g, 2000); assert(g.phase == PHASE_OVER);
    game_cast(&g, 2, BNS_SHAPE_V, 3999); assert(g.phase == PHASE_OVER);
    game_cast(&g, 2, BNS_SHAPE_V, 4000);
    assert(g.phase == PHASE_PLAYING && g.players[1].health == 100 && g.players[1].mana == 50);
    assert(!g.events && !g.players[1].healTicks && !g.players[1].stunned);
    for (int i = 0; i < MAX_EFFECTS; ++i) assert(!g.effects[i].active);
}

static void scheduling(void) {
    const uint32_t start = UINT32_MAX - 500U;
    game_t g = fresh(start);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, start);
    game_tick(&g, start + 3700U); assert(g.players[1].health == 84);

    game_t a = fresh(0), b = fresh(0);
    a.players[0].mana = b.players[0].mana = 100;
    game_cast(&a, 1, BNS_SHAPE_S, 0); game_cast(&b, 1, BNS_SHAPE_S, 0);
    game_cast(&a, 1, BNS_SHAPE_HOURGLASS, 0); game_cast(&b, 1, BNS_SHAPE_HOURGLASS, 0);
    game_cast(&a, 2, BNS_SHAPE_CIRCLE, 0); game_cast(&b, 2, BNS_SHAPE_CIRCLE, 0);
    for (uint32_t t = 0; t <= 7000; t += 10) game_tick(&a, t);
    game_tick(&b, 7000);
    assert(memcmp(&a, &b, sizeof a) == 0);

    g = fresh(0);
    for (int i = 0; i < MAX_EFFECTS; ++i) {
        g.players[0].mana = MAX_MANA;
        game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 0);
    }
    const int mana = g.players[0].mana;
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 0);
    assert(g.players[0].mana == mana && g.players[1].health == 100 && g.players[0].lastCastFailed);
    game_cast(&g, 1, BNS_SHAPE_NONE, 0); assert(g.players[0].mana == mana);
}

static void interactions(void) {
    game_t g = fresh(0);
    g.players[1].health = 50;
    game_cast(&g, 2, BNS_SHAPE_V, 0);
    game_cast(&g, 2, BNS_SHAPE_CIRCLE, 0);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, 0);
    game_tick(&g, 3000);
    assert(g.players[1].health == 70); // shielded damage does not interrupt healing

    g = fresh(0);
    g.players[0].health = 50;
    g.players[0].mana = 100;
    game_cast(&g, 1, BNS_SHAPE_V, 0);
    game_cast(&g, 1, BNS_SHAPE_V, 500);
    game_tick(&g, 3500);
    assert(g.players[0].health == 70); // refresh cannot double the healing rate

    g = fresh(0);
    game_cast(&g, 1, BNS_SHAPE_HOURGLASS, 0);
    game_cast(&g, 1, BNS_SHAPE_TRIANGLE, 0);
    assert(g.players[0].mana == 0 && g.players[0].lastCastFailed);

    g = fresh(0);
    g.players[0].health = g.players[1].health = 4;
    game_cast(&g, 1, BNS_SHAPE_S, 0);
    game_cast(&g, 2, BNS_SHAPE_S, 0);
    game_tick(&g, 1500);
    assert(g.phase == PHASE_OVER && !g.players[0].health && !g.players[1].health);
    snapshot(&g, 1500, "out/draw.png");
    game_cast(&g, 1, BNS_SHAPE_S, 3500);
    assert(!g.players[0].poisonTicks && !g.players[1].poisonTicks);
    game_tick(&g, 9500); assert(g.players[0].health == 100);
}

int main(void) {
    fire_and_shield(); stun(); poison_and_heal(); meteor_and_reset(); scheduling(); interactions();
    puts("PASS: combat timing, shields, stun, DOT, cleanse/heal, meteor, reset, wraparound, frame independence");
    return 0;
}
