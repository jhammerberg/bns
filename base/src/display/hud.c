#include "hud.h"
#include "hub75_text.h"
#include "spells.h"
#include "sprite.h"
#include "anim_assets.h"
#include "fx.h"
#include "game.h"

// Bar showing value/max: white background, `color` fill. Any value above 0
// shows at least one pixel so it never looks empty when it isn't.
// from_right: fill grows from the right end (used for the mirrored enemy bar).
static void draw_bar(int x, int y, int width, int height, int value, int max,
                     hub75_color_t color, bool from_right) {
    int filled = max > 0 ? value * width / max : 0;
    if (filled == 0 && value > 0) {
        filled = 1;
    }
    hub75_fill_rect(x, y, width, height, HUB75_WHITE);
    hub75_fill_rect(from_right ? x + width - filled : x, y, filled, height, color);
}

void draw_health_bar(int health) {
    sprite_draw(&SPRITE_HEART, HUD_ICON_X, HEALTH_Y);
    draw_bar(HUD_BAR_X, HEALTH_Y, HALF_BAR_WIDTH, HEALTH_BAR_HEIGHT,
             health, MAX_HEALTH, HUB75_RED, false);
    hub75_fill_rect(CONNECTOR_X, HEALTH_Y, CONNECTOR_WIDTH, HEALTH_BAR_HEIGHT, HUB75_WHITE);
}

void draw_opponent_health_bar(int health) {
    sprite_draw(&SPRITE_SKULL, ENEMY_ICON_X, HEALTH_Y);
    draw_bar(ENEMY_BAR_X, HEALTH_Y, HALF_BAR_WIDTH, HEALTH_BAR_HEIGHT,
             health, MAX_HEALTH, HUB75_RED, true);
}

// Clash Royale style: one segment per mana point, black gaps between them.
// Full points are blue, the point being regenerated fills partly, the rest
// are white. The whole-point count is drawn at the right edge.
void draw_mana_bar(int mana) {
    sprite_draw(&SPRITE_MANA, HUD_ICON_X, MANA_NUMBER_Y); // 5 tall, lines up with the number
    hub75_fill_rect(HUD_BAR_X, MANA_Y, MANA_BAR_WIDTH, MANA_BAR_HEIGHT, HUB75_BLACK);
    for (int i = 0; i < MANA_POINTS; i++) {
        const int x = HUD_BAR_X + i * (MANA_SEGMENT_WIDTH + 1);
        int in_segment = mana - i * MANA_PER_POINT; // mana that falls in this segment
        if (in_segment < 0) in_segment = 0;
        if (in_segment > MANA_PER_POINT) in_segment = MANA_PER_POINT;
        const int filled = in_segment * MANA_SEGMENT_WIDTH / MANA_PER_POINT;
        hub75_fill_rect(x, MANA_Y, MANA_SEGMENT_WIDTH, MANA_BAR_HEIGHT, HUB75_WHITE);
        hub75_fill_rect(x, MANA_Y, filled, MANA_BAR_HEIGHT, HUB75_BLUE);
    }

    // point count, right-aligned (one or two 3x5 digits)
    const int points = mana / MANA_PER_POINT;
    const int number_width = 2 * (int)HUB75_SMALL_CHAR_WIDTH - 1; // room for "10"
    hub75_fill_rect(MANA_NUMBER_RIGHT - number_width + 1, MANA_NUMBER_Y, number_width,
                    (int)HUB75_SMALL_GLYPH_HEIGHT, HUB75_BLACK);
    char text[3] = {0};
    if (points >= 10) {
        text[0] = (char)('0' + points / 10 % 10);
        text[1] = (char)('0' + points % 10);
    } else {
        text[0] = (char)('0' + (points < 0 ? 0 : points));
    }
    const int width = (int)(sizeof text - 1 - (text[1] == 0)) * (int)HUB75_SMALL_CHAR_WIDTH - 1;
    hub75_draw_text_small(text, MANA_NUMBER_RIGHT - width + 1, MANA_NUMBER_Y, HUB75_WHITE, HUB75_BLACK);
}

void draw_spell_row(const struct Player *player) {
    hub75_fill_rect(0, SPELL_ROW_Y - 1, HUB75_WIDTH, HUB75_HEIGHT - SPELL_ROW_Y + 1, HUB75_BLACK);
    for (size_t i = 0; i < NUM_SPELLS; i++) {
        const int x = SPELL_ROW_X + (int)i * SPELL_SPACING;
        const struct Spell *spell = &SPELLS[i];
        sprite_draw(spell->symbol, x, SPELL_ROW_Y);
        const bool available = player->mana >= spell->manaCost &&
                               !(spell->type == SHIELD && player->shieldActive);
        const hub75_color_t color = player->stunned ? HUB75_MAGENTA : available ? HUB75_WHITE : HUB75_RED;
        sprite_draw_tinted(SPRITE_SHAPES[spell->shape], x, SPELL_SHAPE_Y, color);
        // A short cost gauge: one pixel per half displayed mana (Meteor = 10).
        hub75_fill_rect(x + 6, SPELL_ROW_Y + 10 - spell->manaCost / 5,
                        1, spell->manaCost / 5, HUB75_BLUE);
    }
}

// Reuse the castle pixels in flash. Falling columns and particles are computed
// from elapsed time, with no extra animation frames or persistent state.
static void end_castle(bool fallen, uint32_t elapsed) {
    const anim_sprite_t *castle = &ANIM_CASTLE;
    const uint8_t *pixels = ANIM_CASTLE_IDLE->frames[0];
    for (int col = 0; col < castle->width; ++col) {
        const uint32_t delay = 120U + fx_hash(31, (uint32_t)col / 3U) % 280U;
        uint32_t fall = fallen && elapsed > delay ? elapsed - delay : 0;
        if (fall > 900U) fall = 900U;
        const int drop = (int)(fall * fall / 24000U);
        const int floor = 43 - (int)(fx_hash(19, (uint32_t)col) % 3U);
        for (int row = 1; row < castle->height; ++row) {
            const uint8_t index = pixels[row * castle->width + col];
            if (!index) continue;
            int y = 22 + row + drop;
            hub75_color_t color = castle->palette[index];
            if (fallen && y >= floor) {
                y = floor;
                color = HUB75_RGB(5 + col % 3, 5 + col % 3, 6 + col % 3);
            }
            hub75_set_pixel(17 + col, y, color);
        }
    }
}

void draw_victory_screen(int result, uint32_t elapsed_ms) {
    const hub75_color_t gold = HUB75_RGB(15, 11, 2);
    const hub75_color_t accent = result > 0 ? gold : result < 0 ? HUB75_RGB(13, 4, 3) : HUB75_CYAN;
    hub75_draw_text(result > 0 ? "VICTORY" : result < 0 ? "DEFEAT" : "DRAW",
                    result > 0 ? 11 : result < 0 ? 14 : 20, 4, accent, HUB75_BLACK);
    hub75_fill_rect(10, 14, 44, 1, accent);
    hub75_fill_rect(12, 44, 40, 2, HUB75_RGB(3, 3, 4));
    end_castle(result < 0, elapsed_ms);

    if (result > 0) {
        // Raise a gold pennant, then keep its tip fluttering.
        const uint32_t rise = elapsed_ms < 1000U ? elapsed_ms : 1000U;
        const int flag_y = 27 - (int)(rise * 10U / 1000U);
        hub75_fill_rect(31, 17, 1, 13, HUB75_RGB(9, 8, 6));
        hub75_fill_rect(32, flag_y, 5, 3, gold);
        hub75_fill_rect(37, flag_y + (int)((elapsed_ms / 180U) % 2U), 2, 2, gold);
        for (uint32_t i = 0; i < 10; ++i) {
            const uint32_t h = fx_hash(72, i);
            const uint32_t phase = (elapsed_ms % 1600U + i * 157U) % 1600U;
            const int x = 8 + (int)(h % 48U);
            const int y = 39 - (int)(phase / 75U);
            hub75_set_pixel(x, y, phase < 1100U ? gold : HUB75_RGB(5, 3, 0));
            if (phase < 180U) hub75_set_pixel(x + 1, y, HUB75_WHITE);
        }
    } else if (result < 0 && elapsed_ms > 450U) {
        // Small smoke puffs rise from the ruins without touching the title.
        for (uint32_t i = 0; i < 6; ++i) {
            const uint32_t age = (elapsed_ms - 450U + i * 217U) % 1800U;
            const int x = 21 + (int)(fx_hash(8, i) % 22U) + (int)(age / 600U);
            const int y = 40 - (int)(age / 90U);
            const int shade = 5 - (int)(age / 450U);
            hub75_fill_rect(x, y, 3, 2, HUB75_RGB(shade, shade, shade + 1));
        }
    }
    if (elapsed_ms >= RESTART_LOCKOUT_MS) {
        hub75_draw_text_small("Cast to", 18, 51, HUB75_WHITE, HUB75_BLACK);
        hub75_draw_text_small("play again", 12, 57, HUB75_WHITE, HUB75_BLACK);
    }
}

// Digits in the 5x8 font only use the top 7 rows, so center a 5x7 glyph.
// The panel is 64x64, so an odd-sized glyph can't be exactly centered;
// this leaves the extra pixel on the right and bottom.
#define COUNTDOWN_DIGIT_HEIGHT 7
#define COUNTDOWN_X (((int)HUB75_WIDTH - (int)HUB75_GLYPH_WIDTH) / 2)
#define COUNTDOWN_Y (((int)HUB75_HEIGHT - COUNTDOWN_DIGIT_HEIGHT) / 2)

void draw_countdown_number(char num) {
    hub75_draw_char(num, COUNTDOWN_X, COUNTDOWN_Y, HUB75_WHITE, HUB75_BLACK);
}

void draw_game(const struct Player *player, const struct Player *opponent, uint32_t now_ms) {
    draw_health_bar(player_shown_health(player, now_ms));
    draw_opponent_health_bar(player_shown_health(opponent, now_ms));
    draw_mana_bar(player->mana);
    draw_spell_row(player);
}
