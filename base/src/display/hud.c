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
    // Center the whole row, including the one-pixel cost gauges on the right.
    const int row_width = ((int)NUM_SPELLS - 1) * SPELL_SPACING + SPELL_COST_OFFSET + 1;
    const int row_x = ((int)HUB75_WIDTH - row_width) / 2;
    hub75_fill_rect(0, SPELL_ROW_Y - 1, HUB75_WIDTH, HUB75_HEIGHT - SPELL_ROW_Y + 1, HUB75_BLACK);
    for (size_t i = 0; i < NUM_SPELLS; i++) {
        const int x = row_x + (int)i * SPELL_SPACING;
        const struct Spell *spell = &SPELLS[i];
        sprite_draw(spell->symbol, x, SPELL_ROW_Y);
        const bool available = player->mana >= spell->manaCost &&
                               !(spell->type == SHIELD && player->shieldActive);
        const hub75_color_t color = player->stunned ? HUB75_MAGENTA : available ? HUB75_WHITE : HUB75_RED;
        sprite_draw_tinted(SPRITE_SHAPES[spell->shape], x, SPELL_SHAPE_Y, color);
        // A short cost gauge: one pixel per half displayed mana (Meteor = 10).
        hub75_fill_rect(x + SPELL_COST_OFFSET, SPELL_ROW_Y + 10 - spell->manaCost / 5,
                        1, spell->manaCost / 5, HUB75_BLUE);
    }
}

// Reuse the castle pixels in flash. Falling columns and particles are computed
// from elapsed time, with no extra animation frames or persistent state.
static void end_castle(bool fallen, uint32_t elapsed, int brightness) {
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
            color = HUB75_RGB(((color >> 8) & 15) * brightness / 15,
                              ((color >> 4) & 15) * brightness / 15,
                              (color & 15) * brightness / 15);
            hub75_set_pixel(17 + col, y, color);
        }
    }
}

void draw_match_score(uint8_t wins, uint8_t opponent_wins, int y) {
    const char score[] = {(char)('0' + wins), '-', (char)('0' + opponent_wins), 0};
    hub75_draw_text_small(score, 26, y, HUB75_WHITE, HUB75_BLACK);
}

// The actual point is awarded in game_tick; only its display waits for arrival.
void draw_round_result(int result, uint32_t elapsed_ms, uint8_t wins,
                       uint8_t opponent_wins, const struct Player *player,
                       const struct Player *opponent) {
    enum { SPARK_START_MS = 250, POINT_MS = 1050, POP_END_MS = 1500 };
    const hub75_color_t gold = HUB75_RGB(15, 11, 2);
    const hub75_color_t accent = result > 0 ? gold : result < 0 ? HUB75_RGB(13, 4, 3) : HUB75_CYAN;
    uint8_t shown_wins = wins, shown_opponent = opponent_wins;
    if (elapsed_ms < POINT_MS) {
        if (result > 0 && shown_wins) --shown_wins;
        if (result < 0 && shown_opponent) --shown_opponent;
    }
    draw_health_bar(player->health);
    draw_opponent_health_bar(opponent->health);
    draw_match_score(shown_wins, shown_opponent, HEALTH_SCORE_Y);

    // Losing castles fade briefly, then recover intact for the next round.
    int brightness = 15;
    if (result < 0 && elapsed_ms < POP_END_MS) {
        const uint32_t fade = elapsed_ms < 500U ? elapsed_ms :
                              elapsed_ms < 1000U ? 500U : 1500U - elapsed_ms;
        brightness -= (int)(fade * 10U / 500U);
    }
    end_castle(false, 0, brightness);
    if (result > 0 && elapsed_ms >= SPARK_START_MS && elapsed_ms < POINT_MS) {
        const int travel = (int)(elapsed_ms - SPARK_START_MS);
        // Trail follows the spark from the castle roof into the left score.
        for (int i = 4; i >= 0; --i) {
            int t = travel - i * 45;
            if (t < 0) continue;
            const int x = 31 - 4 * t / (POINT_MS - SPARK_START_MS);
            const int y = 24 - 22 * t / (POINT_MS - SPARK_START_MS);
            hub75_set_pixel(x, y, i == 0 ? HUB75_WHITE : HUB75_RGB(15 - i * 2, 10 - i * 2, 0));
            if (i == 0) {
                hub75_set_pixel(x - 1, y, gold);
                hub75_set_pixel(x + 1, y, gold);
                hub75_set_pixel(x, y - 1, gold);
                hub75_set_pixel(x, y + 1, gold);
            }
        }
    }
    // Both panels highlight the same earned point, on their respective side.
    if (result != 0 && elapsed_ms >= POINT_MS && elapsed_ms < POP_END_MS) {
        const int x = result > 0 ? 25 : 33;
        hub75_fill_rect(x, 0, 6, 8, HUB75_BLACK);
        hub75_draw_char((char)('0' + (result > 0 ? wins : opponent_wins)), x, 0, gold, HUB75_BLACK);
        // The large font's spacing column overlaps the separator's first pixel.
        hub75_fill_rect(30, 2, 3, 1, HUB75_WHITE);
    }
    hub75_draw_text_small(result > 0 ? "ROUND WON" : result < 0 ? "ROUND LOST" : "DRAW",
                         result > 0 ? 14 : result < 0 ? 12 : 24, 45, accent, HUB75_BLACK);
    if (elapsed_ms >= RESTART_LOCKOUT_MS) {
        hub75_draw_text_small("Cast for", 16, 51, HUB75_WHITE, HUB75_BLACK);
        hub75_draw_text_small("next round", 12, 57, HUB75_WHITE, HUB75_BLACK);
    }
}
void draw_victory_screen(int result, uint32_t elapsed_ms, bool match_over) {
    const hub75_color_t gold = HUB75_RGB(15, 11, 2);
    const hub75_color_t accent = result > 0 ? gold : result < 0 ? HUB75_RGB(13, 4, 3) : HUB75_CYAN;
    const char *title = result == 0 ? "DRAW" : match_over ?
                        (result > 0 ? "VICTORY" : "DEFEAT") :
                        (result > 0 ? "ROUND WON" : "ROUND LOST");
    const int title_x = result == 0 ? 20 : match_over ? (result > 0 ? 11 : 14) : (result > 0 ? 5 : 2);
    hub75_draw_text(title, title_x, 4, accent, HUB75_BLACK);
    hub75_fill_rect(10, 14, 44, 1, accent);
    if (match_over) {
        hub75_fill_rect(12, 44, 40, 1, HUB75_RGB(3, 3, 4));
        end_castle(result < 0, elapsed_ms, 15);
    }

    if (match_over && result > 0) {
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
    } else if (match_over && result < 0 && elapsed_ms > 450U) {
        // Small smoke puffs rise from the ruins without touching the title.
        for (uint32_t i = 0; i < 6; ++i) {
            const uint32_t age = (elapsed_ms - 450U + i * 217U) % 1800U;
            const int x = 21 + (int)(fx_hash(8, i) % 22U) + (int)(age / 600U);
            const int y = 40 - (int)(age / 90U);
            const int shade = 5 - (int)(age / 450U);
            hub75_fill_rect(x, y, 3, 2, HUB75_RGB(shade, shade, shade + 1));
        }
    }
    if (!match_over && elapsed_ms >= RESTART_LOCKOUT_MS) {
        hub75_draw_text_small("Cast for", 16, 51, HUB75_WHITE, HUB75_BLACK);
        hub75_draw_text_small("next round", 12, 57, HUB75_WHITE, HUB75_BLACK);
    }
}

// Draw a leaf one column at a time. Its top and bottom edges curl into
// the binding, even when it is foreshortened during the page turn.
static void book_leaf(int direction, int width, int lift, bool cover) {
    const hub75_color_t leather = HUB75_RGB(5, 2, 7);
    const hub75_color_t gold = HUB75_RGB(15, 10, 3);
    for (int i = 0; i < width; ++i) {
        const int x = direction < 0 ? 31 - i : 32 + i;
        const int across = i * 30 / width;
        const int arch = across < 15 ? across : 30 - across;
        const int y = 13 - arch / 4 - lift * across / 30;
        hub75_fill_rect(x, y, 1, 32, leather);
        if (cover) {
            if (across == 2 || across == 27) hub75_fill_rect(x, y + 2, 1, 28, gold);
            if (across >= 2 && across <= 27) {
                hub75_set_pixel(x, y + 2, gold);
                hub75_set_pixel(x, y + 29, gold);
            }
        } else if (across < 29) {
            hub75_fill_rect(x, y + 1, 1, 28, across < 2 ? HUB75_RGB(10, 7, 4) : HUB75_RGB(15, 13, 8));
            hub75_set_pixel(x, y + 30, HUB75_RGB(10, 7, 4));
        }
    }
}

void draw_main_menu(uint32_t closing_ms) {
    const hub75_color_t paper = HUB75_RGB(15, 13, 8);
    const hub75_color_t ink = HUB75_RGB(4, 1, 5);
    const hub75_color_t gold = HUB75_RGB(15, 10, 3);
    const hub75_color_t ribbon = HUB75_RGB(8, 1, 3);

    // Hold the shut book briefly so its gilded cover reads before the "3".
    const uint32_t turn_ms = BOOK_CLOSE_MS - 120U;
    const int travel = closing_ms >= turn_ms ? 60 : (int)(60U * closing_ms / turn_ms);
    const int edge = travel - 30;
    const int lift = (30 - (edge < 0 ? -edge : edge)) / 4;

    hub75_fill_rect(33, 40, 4, 9, ribbon);
    hub75_set_pixel(33, 49, ribbon);
    hub75_set_pixel(36, 49, ribbon);
    book_leaf(1, 30, 0, false);
    hub75_draw_text_small("Sorcery", 33, 23, ink, paper);
    hub75_fill_rect(40, 32, 11, 1, ribbon);
    hub75_set_pixel(45, 31, ribbon);
    hub75_set_pixel(45, 33, ribbon);

    if (edge < 0) {
        book_leaf(-1, -edge, lift, false);
        if (edge <= -25) hub75_draw_text("Baud", 31 + edge + 3, 20, ink, paper);
        if (travel == 0) {
            hub75_fill_rect(27, 29, 9, 11, ribbon);
            hub75_draw_char('&', 29, 31, gold, ribbon);
            hub75_draw_text_small("cast to begin", 6, 55, HUB75_WHITE, HUB75_BLACK);
        }
    } else {
        book_leaf(1, edge, lift, true);
        if (edge >= 12) {
            // A four-point gilt star stamped into the leather.
            const int center = 32 + edge / 2;
            for (int y = -5; y <= 5; ++y) {
                const int distance = y < 0 ? -y : y;
                const int radius = distance == 0 ? edge / 6 : (5 - distance) / 2;
                hub75_fill_rect(center - radius, 25 + y, 2 * radius + 1, 1, gold);
            }
        }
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
