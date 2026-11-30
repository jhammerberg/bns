#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

#include "spell_fx.h"
#include "fx.h"
#include "game.h"
#include "hud.h"
#include "tween.h"

#define CX 32

static void pixel(int x, int y, hub75_color_t c) {
    if (y >= PLAY_AREA_Y && y < SPELL_ROW_Y - 1) hub75_set_pixel(x, y, c);
}

static void line(int x0, int y0, int x1, int y1, hub75_color_t c) {
    const int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        const int twice = 2 * error;
        if (twice >= dy) { error += dy; x0 += sx; }
        if (twice <= dx) { error += dx; y0 += sy; }
    }
}

// Sixteen directions, scaled by 16. No floating-point math on the board.
static const int8_t directions[16][2] = {
    {16,0},{15,6},{11,11},{6,15},{0,16},{-6,15},{-11,11},{-15,6},
    {-16,0},{-15,-6},{-11,-11},{-6,-15},{0,-16},{6,-15},{11,-11},{15,-6}
};

static void ring(int cx, int cy, int rx, int ry, hub75_color_t c, uint32_t phase, bool broken) {
    for (int i = 0; i < 16; ++i) {
        if (broken && ((i + phase) % 4 == 0)) continue;
        const int j = (i + 1) % 16;
        line(cx + directions[i][0] * rx / 16, cy + directions[i][1] * ry / 16,
             cx + directions[j][0] * rx / 16, cy + directions[j][1] * ry / 16, c);
    }
}

static void glob(int cx, int cy, int radius, uint32_t phase) {
    for (int dy = -radius; dy <= radius; ++dy) for (int dx = -radius; dx <= radius; ++dx) {
        const int d = dx*dx + dy*dy;
        if (d > radius*radius) continue;
        const uint32_t h = fx_hash(phase, (uint32_t)((dy+radius)*11+dx+radius));
        const hub75_color_t c = d >= (radius-1)*(radius-1) ? HUB75_RGB(1,6,1) :
                                h % 5 == 0 ? HUB75_RGB(9,15,2) : HUB75_RGB(2,12,0);
        pixel(cx+dx, cy+dy, c);
    }
    pixel(cx-1, cy-1, HUB75_RGB(12,15,6));
}

static void poison_position(int from, int to, uint32_t age, int *x, int *y) {
    const int t = tween_progress(age, POISON_FLIGHT_MS);
    const int arc = 4 * t * (TWEEN_ONE-t) / TWEEN_ONE / TWEEN_ONE;
    // Broader lateral curve than the fireball; trails follow this same path.
    *x = CX - 8 * t * (TWEEN_ONE-t) / (TWEEN_ONE*TWEEN_ONE/4);
    *y = tween_lerp(from, to, t) - arc;
}

void spell_poison_draw(int from_y, int to_y, bool near_target, uint32_t age, uint32_t seed) {
    if (age < POISON_FLIGHT_MS) {
        for (int i = 5; i >= 1; --i) {
            if (age < (uint32_t)i*35U) continue;
            int x, y;
            poison_position(from_y, to_y, age-(uint32_t)i*35U, &x, &y);
            const uint32_t h = fx_hash(seed, (uint32_t)i);
            pixel(x+(int)(h%3)-1, y+(int)(h%5)-2, HUB75_RGB(1,9-i,1));
            if (i < 3) pixel(x+1, y, HUB75_RGB(3,12-i,0));
        }
        int x, y;
        poison_position(from_y, to_y, age, &x, &y);
        const int t = tween_progress(age, POISON_FLIGHT_MS);
        const int radius = near_target ? 2 + t*2/TWEEN_ONE : 4 - t*2/TWEEN_ONE;
        glob(x, y, radius, age/65U);
        pixel(x + radius + 1, y - 1, HUB75_RGB(7,14,0));
        return;
    }
    const uint32_t since = age - POISON_FLIGHT_MS;
    if (since >= 500) return;
    const int spread = (near_target ? 15 : 9) * (int)since / 500;
    ring(CX, to_y+3, 2+spread, 1+spread/3, HUB75_RGB(2,13-since/55,0), since/60, true);
    for (int i = 0; i < 18; ++i) {
        const uint32_t h = fx_hash(seed, (uint32_t)i);
        const int vx = (int)(h%51)-25;
        const int vy = -8-(int)((h>>8)%30);
        const int x = CX + vx*(int)since/1000;
        const int y = to_y + vy*(int)since/1000 + (int)(since*since)/13000;
        pixel(x,y,HUB75_RGB(3,14-since/50,0));
        if (since < 220) pixel(x,y-1,HUB75_RGB(10,15,2));
    }
}

void spell_poison_mist(int hit_y, bool near_target, uint32_t now, uint32_t remaining_ms) {
    const int width = near_target ? 27 : 17;
    const int floor = hit_y + (near_target ? 10 : 4);
    const int fade = remaining_ms < 800 ? (int)(remaining_ms*8/800) : 8;
    // Sparse curls and hollow bubbles leave the castle visible through the gas.
    for (uint32_t i = 0; i < 12; ++i) {
        const uint32_t h = fx_hash(73, i);
        const uint32_t cycle = (now + h%1300) % 1300;
        const int x = CX-width/2+(int)(h%(uint32_t)width)+(int)((cycle/180+i)%3)-1;
        const int y = floor-(int)(cycle*(near_target ? 15U : 9U)/1300);
        if (i%3 == 0) ring(x,y,1,1,HUB75_RGB(1,fade+3,0),0,false);
        else {
            pixel(x,y,HUB75_RGB(1,fade,1));
            if (cycle < 850) pixel(x+1,y,HUB75_RGB(0,fade/2+1,0));
        }
    }
}

void spell_meteor_draw(int hit_y, bool near_target, uint32_t age, uint32_t seed) {
    const int ground = hit_y + (near_target ? 9 : 4);
    if (age < METEOR_FLIGHT_MS) {
        const int radius = near_target ? 12 : 8;
        const hub75_color_t warning = (age/110)%2 ? HUB75_RGB(15,5,0) : HUB75_RGB(10,2,0);
        ring(CX,ground,radius,3,warning,age/90,true);
        // The inner ring closes as the impact approaches; readable from cast time.
        ring(CX,ground,2+(int)((METEOR_FLIGHT_MS-age)*(uint32_t)(radius-2)/METEOR_FLIGHT_MS),
             1,HUB75_RGB(15,9,1),0,false);
        for (int i = 0; i < 3; ++i) {
            const int x = CX-6+i*6;
            const int rise = (int)((age/100+(uint32_t)i*3)%7);
            pixel(x,ground-rise,HUB75_RGB(12,4,0));
        }
        // Summoning first, then a fast diagonal descent during the final 700 ms.
        if (age < METEOR_FLIGHT_MS-700U) return;
        const uint32_t fall = age-(METEOR_FLIGHT_MS-700U);
        const int t = tween_ease_in(tween_progress(fall,700));
        const int x = tween_lerp(CX+15,CX,t);
        const int y = tween_lerp(PLAY_AREA_Y-6,hit_y,t);
        const int radius_rock = near_target ? 4 : 3;
        for (int tail = 16; tail >= 1; --tail) {
            const uint32_t h = fx_hash(seed+age/45,(uint32_t)tail);
            const int tx = x+tail/2, ty = y-tail;
            const int w = tail < 6 ? 3 : tail < 11 ? 2 : 1;
            for (int dx = -w; dx <= w; ++dx) {
                if ((h+(uint32_t)(dx+w))%5 == 0) continue;
                pixel(tx+dx,ty,tail < 6 ? HUB75_RGB(15,11,2) :
                                   tail < 11 ? HUB75_RGB(15,5,0) : HUB75_RGB(8,1,0));
            }
            if (tail%4 == 0) pixel(tx+3,ty+1,HUB75_RGB(14,7,0));
        }
        for (int dy=-radius_rock; dy<=radius_rock; ++dy)
        for (int dx=-radius_rock; dx<=radius_rock; ++dx) {
            const int d=dx*dx+dy*dy;
            if (d > radius_rock*radius_rock+1) continue;
            const uint32_t h=fx_hash(seed+age/100,(uint32_t)((dy+5)*13+dx+5));
            const hub75_color_t c=d >= (radius_rock-1)*(radius_rock-1) ? HUB75_RGB(15,7,0) :
                (dx+dy+(int)(age/100))%3 == 0 ? HUB75_RGB(15,12,3) :
                h%3 == 0 ? HUB75_RGB(8,3,1) : HUB75_RGB(4,1,0);
            pixel(x+dx,y+dy,c);
        }
        return;
    }
    const uint32_t since=age-METEOR_FLIGHT_MS;
    if (since >= 800) return;
    const int radius=2+(int)(since*(near_target ? 25U : 17U)/800);
    const hub75_color_t shock=since < 180 ? HUB75_RGB(15,15,8) :
                               since < 400 ? HUB75_RGB(15,8,1) : HUB75_RGB(7,2,0);
    ring(CX,hit_y,radius,1+radius/2,shock,since/50,true);
    ring(CX,ground,radius+2,2+radius/4,HUB75_RGB(10-since/100,3,0),0,false);
    if (since < 140) {
        const int r=1+(int)since/30;
        for (int dy=-r; dy<=r; ++dy) for (int dx=-r; dx<=r; ++dx)
            if (dx*dx+dy*dy<=r*r) pixel(CX+dx,hit_y+dy,HUB75_RGB(15,14,6));
    }
    for (int i=0; i<24; ++i) {
        const uint32_t h=fx_hash(seed,(uint32_t)i);
        const int vx=(int)(h%71)-35, vy=-12-(int)((h>>8)%40);
        const int x=CX+vx*(int)since/1000;
        const int y=hit_y+vy*(int)since/1000+(int)(since*since)/22000;
        pixel(x,y,shock);
        if (i%4 == 0 && since<450) pixel(x+1,y,HUB75_RGB(11,4,0));
    }
}
