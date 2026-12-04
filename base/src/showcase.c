#include "showcase.h"
#include <stdio.h>
#include "hub75.h"
#include "hub75_text.h"

#define CARD_MS 1500 // title card before each step

enum { P1 = 1, P2 = 2 };
enum { V = BNS_SHAPE_V, ZIG = BNS_SHAPE_ZIGZAG, CIRCLE = BNS_SHAPE_CIRCLE,
       TRI = BNS_SHAPE_TRIANGLE, S = BNS_SHAPE_S, HOUR = BNS_SHAPE_HOURGLASS };

typedef enum {
    SETUP_NONE,  // leave the game as it is (round transitions)
    SETUP_INIT,  // new match: 0-0, countdown
    SETUP_ARENA, // full health and mana, no statuses or spells in flight
} setup_t;

typedef struct {
    uint16_t at_ms; // after the title card
    uint8_t wand;
    uint8_t shape;
    bool perfect;
} cast_t;

#define MAX_CASTS 4

typedef struct {
    const char *title; // big font: 10 characters
    const char *line1, *line2; // small font: 16 characters
    setup_t setup;
    int16_t health[2], mana[2]; // SETUP_ARENA overrides; 0 = default (full)
    uint16_t duration_ms;
    uint8_t ncasts;
    cast_t casts[MAX_CASTS];
} step_t;

#define FULL 0
#define EMPTY -1

static const step_t STEPS[] = {
    {"COUNTDOWN", "3-2-1 BEFORE", "EVERY ROUND", SETUP_INIT, {0}, {0}, 3500, 0, {{0}}},
    {"FIREBALL", "P1 -> P2", "10 DMG, 2 MANA", SETUP_ARENA, {0}, {0}, 2000, 1, {{0, P1, V, false}}},
    {"FIREBALL", "P2 -> P1", "10 DMG, 2 MANA", SETUP_ARENA, {0}, {0}, 2000, 1, {{0, P2, V, false}}},
    {"LIGHTNING", "20 DMG + 1S STUN", "P2 FIZZLES", SETUP_ARENA, {0}, {0}, 2200, 2,
     {{0, P1, ZIG, false}, {700, P2, V, false}}},
    {"SHIELD", "ABSORBS 20: FIRE", "BLOCKED, ZAP 10", SETUP_ARENA, {0}, {0}, 3000, 3,
     {{0, P2, CIRCLE, false}, {300, P1, V, false}, {1400, P1, ZIG, false}}},
    {"SHIELD", "NO RECAST WHILE", "UP, ENDS AT 5S", SETUP_ARENA, {0}, {0}, 6000, 2,
     {{0, P1, CIRCLE, false}, {900, P1, CIRCLE, false}}},
    {"POISON", "4 DMG/S FOR 6S", "", SETUP_ARENA, {0}, {0}, 7000, 1, {{0, P1, S, false}}},
    {"POISON", "SHIELD SOAKS", "EACH TICK", SETUP_ARENA, {0}, {0}, 4500, 2,
     {{0, P1, S, false}, {600, P2, CIRCLE, false}}},
    {"CLEANSE", "HEAL REMOVES", "POISON", SETUP_ARENA, {0}, {0}, 5500, 2,
     {{0, P1, S, false}, {2600, P2, TRI, false}}},
    {"HEAL", "+5 EVERY 0.75S", "FOUR TIMES", SETUP_ARENA, {60, 0}, {0}, 3800, 1, {{0, P1, TRI, false}}},
    {"HEAL", "A HIT STOPS", "THE HEALING", SETUP_ARENA, {60, 0}, {0}, 3500, 2,
     {{0, P1, TRI, false}, {500, P2, V, false}}},
    {"METEOR", "2S WINDUP", "THEN 40 DMG", SETUP_ARENA, {0}, {0}, 3500, 1, {{0, P1, HOUR, false}}},
    {"METEOR", "SHIELD TAKES 20", "20 GETS THROUGH", SETUP_ARENA, {0}, {0}, 3500, 2,
     {{0, P1, HOUR, false}, {1000, P2, CIRCLE, false}}},
    {"PERFECT", "+10% AND", "GOLD SPARKS", SETUP_ARENA, {0}, {0}, 3500, 2,
     {{0, P1, V, true}, {1500, P2, ZIG, true}}},
    {"NO MANA", "RED HINTS,", "CASTS FIZZLE", SETUP_ARENA, {0}, {15, 15}, 2500, 2,
     {{500, P1, HOUR, false}, {1500, P2, ZIG, false}}},
    {"MANA REGEN", "+0.5 PER SECOND", "", SETUP_ARENA, {0}, {EMPTY, EMPTY}, 5000, 0, {{0}}},
    {"ROUND WIN", "P1 TAKES", "THE ROUND", SETUP_ARENA, {0, 10}, {0}, 4500, 1, {{0, P1, V, false}}},
    {"NEXT ROUND", "ANY CAST", "STARTS IT", SETUP_NONE, {0}, {0}, 3500, 1, {{0, P2, V, false}}},
    {"DRAW", "BOTH FALL:", "NO POINT", SETUP_ARENA, {10, 10}, {0}, 4000, 2,
     {{0, P1, V, false}, {0, P2, V, false}}},
    {"REPLAY", "SAME SCORE", "", SETUP_NONE, {0}, {0}, 3500, 1, {{0, P1, V, false}}},
    {"MATCH WIN", "BEST OF 3", "P1 WINS 2-0", SETUP_ARENA, {0, 10}, {0}, 6500, 1, {{0, P1, V, false}}},
    {"NEW MATCH", "BACK TO 0-0", "", SETUP_NONE, {0}, {0}, 3500, 1, {{0, P2, V, false}}},
};
#define NUM_STEPS (sizeof STEPS / sizeof STEPS[0])

static unsigned step;      // STEPS index
static uint32_t step_ms;   // when its title card went up
static bool set_up;
static unsigned next_cast;

static void begin(unsigned index, uint32_t now_ms) {
    step = index;
    step_ms = now_ms;
    set_up = false;
    next_cast = 0;
    printf("showcase %u/%u: %s - %s %s\n", step + 1, (unsigned)NUM_STEPS, STEPS[step].title,
           STEPS[step].line1, STEPS[step].line2);
}

void showcase_init(uint32_t now_ms) {
    begin(0, now_ms);
}

static void arena(game_t *game, const step_t *s, uint32_t now_ms) {
    if (game->phase != PHASE_PLAYING) return;
    for (int i = 0; i < MAX_EFFECTS; ++i) game->effects[i].active = false;
    for (int i = 0; i < 2; ++i) {
        struct Player *p = &game->players[i];
        p->health = s->health[i] > 0 ? s->health[i] : MAX_HEALTH;
        p->mana = s->mana[i] == EMPTY ? 0 : s->mana[i] > 0 ? s->mana[i] : MAX_MANA;
        p->shieldActive = false;
        p->shieldHealth = 0;
        p->stunned = false;
        p->poisonTicks = p->healTicks = 0;
        p->poisonBonus = p->healBonus = 0;
        p->lastCast = NULL;
        player_track_health(p, now_ms);
    }
}

void showcase_update(game_t *game, uint32_t now_ms) {
    const step_t *s = &STEPS[step];
    const uint32_t elapsed = now_ms - step_ms;
    if (elapsed < CARD_MS) return;
    const uint32_t t = elapsed - CARD_MS;
    if (!set_up) {
        set_up = true;
        if (s->setup == SETUP_INIT) game_init(game, now_ms);
        else if (s->setup == SETUP_ARENA) arena(game, s, now_ms);
    }
    while (next_cast < s->ncasts && t >= s->casts[next_cast].at_ms) {
        const cast_t *c = &s->casts[next_cast++];
        game_cast(game, c->wand, (bns_shape_t)c->shape, c->perfect, now_ms);
    }
    if (t >= s->duration_ms) {
        const struct Player *a = &game->players[0], *b = &game->players[1];
        printf("  end: phase %d  hp %d/%d  mana %d/%d  wins %u-%u\n", (int)game->phase, a->health,
               b->health, a->mana, b->mana, game->wins[0], game->wins[1]);
        begin(step + 1 < NUM_STEPS ? step + 1 : 1, now_ms); // the last step already counts down
    }
}

static void centered(const char *text, int y, bool big, hub75_color_t color) {
    int len = 0;
    while (text[len]) ++len;
    const int w = len * (int)(big ? HUB75_CHAR_WIDTH : HUB75_SMALL_CHAR_WIDTH) - 1;
    const int x = ((int)HUB75_WIDTH - w) / 2;
    if (big) hub75_draw_text(text, x, y, color, HUB75_BLACK);
    else hub75_draw_text_small(text, x, y, color, HUB75_BLACK);
}

bool showcase_draw(uint32_t now_ms) {
    if (now_ms - step_ms >= CARD_MS) return false;
    const step_t *s = &STEPS[step];
    char counter[12];
    snprintf(counter, sizeof counter, "TEST %u/%u", step + 1, (unsigned)NUM_STEPS);
    for (uint32_t panel = 0; panel < HUB75_PANELS; ++panel) {
        hub75_select_panel(panel);
        hub75_clear();
        centered(counter, 4, false, HUB75_RGB(6, 6, 6));
        centered(s->title, 20, true, HUB75_YELLOW);
        centered(s->line1, 36, false, HUB75_WHITE);
        centered(s->line2, 44, false, HUB75_WHITE);
        // progress bar: card time left
        const int w = (int)(56U * (CARD_MS - (now_ms - step_ms)) / CARD_MS);
        hub75_fill_rect(4, 58, w, 2, HUB75_RGB(4, 4, 10));
    }
    hub75_select_panel(0);
    return true;
}
