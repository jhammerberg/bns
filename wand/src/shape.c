#include "shape.h"
#include <float.h>
#include <math.h>
#include "shape_templates.h"
#include "geometric_templates.h"

#define TRIM_MS    100 // ignore button press/release wobble at each end
#define MIN_POINTS 10  // shorter strokes (after trimming) are rejected
#define RAD2DEG    57.29577951f

const shape_template_t *const shape_templates = SHAPE_TEMPLATES;
const int shape_template_count = sizeof SHAPE_TEMPLATES / sizeof SHAPE_TEMPLATES[0];

void shape_stroke_begin(shape_stroke_t *s) {
    s->count = 0;
}

void shape_stroke_add(shape_stroke_t *s, uint32_t t_ms, float qw, float qx, float qy, float qz) {
    if (s->count >= SHAPE_MAX_SAMPLES) {
        return;
    }
    // Rotate the wand's forward axis (+Y) into the world frame.
    const float vx = 2 * (qx * qy - qw * qz);
    const float vy = 1 - 2 * (qx * qx + qz * qz);
    const float vz = fmaxf(-1.0f, fminf(1.0f, 2 * (qy * qz + qw * qx)));
    s->t_ms[s->count] = t_ms;
    s->angles[s->count] = (shape_point_t){atan2f(vy, vx) * RAD2DEG, asinf(vz) * RAD2DEG};
    s->count++;
}

static int stroke_path(const shape_stroke_t *s, shape_point_t *out) {
    if (s->count == 0) {
        return 0;
    }
    const uint32_t t0 = s->t_ms[0], t1 = s->t_ms[s->count - 1];
    int n = 0;
    float yaw0 = 0;
    for (int pass = 0; pass < 2 && n == 0; ++pass) {
        for (int i = 0; i < s->count; ++i) {
            // pass 0: trimmed; pass 1 (only if nothing survived): everything
            if (pass == 0 && (s->t_ms[i] - t0 < TRIM_MS || t1 - s->t_ms[i] < TRIM_MS)) {
                continue;
            }
            const float yaw = s->angles[i].x;
            if (n == 0) {
                yaw0 = yaw;
            }
            float rel = fmodf(yaw - yaw0 + 180.0f, 360.0f);
            if (rel < 0) {
                rel += 360.0f;
            }
            rel -= 180.0f;
            out[n++] = (shape_point_t){-rel, s->angles[i].y}; // x grows to the right
        }
    }
    return n;
}

static float dist(shape_point_t a, shape_point_t b) {
    return hypotf(a.x - b.x, a.y - b.y);
}

static void resample(const shape_point_t *in, int n_in, shape_point_t out[SHAPE_POINTS]) {
    float length = 0;
    for (int i = 1; i < n_in; ++i) {
        length += dist(in[i - 1], in[i]);
    }
    const float interval = length > 0 ? length / (SHAPE_POINTS - 1) : 1.0f;
    int k = 0;
    out[k++] = in[0];
    shape_point_t prev = in[0];
    float carried = 0;
    for (int i = 1; i < n_in; ++i) {
        const shape_point_t cur = in[i];
        float d = dist(prev, cur);
        while (carried + d >= interval && d > 0 && k < SHAPE_POINTS) {
            const float t = (interval - carried) / d;
            prev = (shape_point_t){prev.x + t * (cur.x - prev.x), prev.y + t * (cur.y - prev.y)};
            out[k++] = prev;
            d = dist(prev, cur);
            carried = 0;
        }
        carried += d;
        prev = cur;
    }
    while (k < SHAPE_POINTS) {
        out[k++] = in[n_in - 1];
    }
}

bool shape_normalize_stroke(const shape_stroke_t *s, shape_point_t out[SHAPE_POINTS]) {
    static shape_point_t path[SHAPE_MAX_SAMPLES];
    const int n = stroke_path(s, path);
    if (n < MIN_POINTS) {
        return false;
    }
    resample(path, n, out);

    float minx = FLT_MAX, maxx = -FLT_MAX, miny = FLT_MAX, maxy = -FLT_MAX;
    for (int i = 0; i < SHAPE_POINTS; ++i) {
        minx = fminf(minx, out[i].x);
        maxx = fmaxf(maxx, out[i].x);
        miny = fminf(miny, out[i].y);
        maxy = fmaxf(maxy, out[i].y);
    }
    float scale = fmaxf(maxx - minx, maxy - miny);
    if (scale < 5.0f) {
        return false;
    }
    float cx = 0, cy = 0;
    for (int i = 0; i < SHAPE_POINTS; ++i) {
        out[i].x = (out[i].x - minx) / scale;
        out[i].y = (out[i].y - miny) / scale;
        cx += out[i].x;
        cy += out[i].y;
    }
    cx /= SHAPE_POINTS;
    cy /= SHAPE_POINTS;
    for (int i = 0; i < SHAPE_POINTS; ++i) {
        out[i].x -= cx;
        out[i].y -= cy;
    }
    return true;
}

#define FIX_SCALE 4096

typedef struct {
    int16_t x, y;
} fix_point_t;

static void to_fixed(const shape_point_t *in, fix_point_t *out) {
    for (int i = 0; i < SHAPE_POINTS; ++i) {
        out[i].x = (int16_t)lrintf(in[i].x * FIX_SCALE);
        out[i].y = (int16_t)lrintf(in[i].y * FIX_SCALE);
    }
}

static uint32_t isqrt32(uint32_t x) {
    uint32_t r = 0, bit = 1u << 30;
    while (bit > x) {
        bit >>= 2;
    }
    while (bit) {
        if (x >= r + bit) {
            x -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}

// $P weights each nearest-point distance by (n - k) / n.
static uint32_t cloud_distance(const fix_point_t *a, const fix_point_t *b, int start, uint32_t limit) {
    bool matched[SHAPE_POINTS] = {false};
    uint32_t total = 0;
    int i = start, k = 0;
    do {
        uint32_t best = UINT32_MAX;
        int idx = 0;
        for (int j = 0; j < SHAPE_POINTS; ++j) {
            if (!matched[j]) {
                const int32_t dx = a[i].x - b[j].x, dy = a[i].y - b[j].y;
                const uint32_t d2 = (uint32_t)(dx * dx) + (uint32_t)(dy * dy);
                if (d2 < best) {
                    best = d2;
                    idx = j;
                }
            }
        }
        matched[idx] = true;
        total += (uint32_t)(SHAPE_POINTS - k) * isqrt32(best);
        if (total >= limit) {
            return total;
        }
        i = (i + 1) % SHAPE_POINTS;
        ++k;
    } while (i != start);
    return total;
}

static uint32_t greedy_match(const fix_point_t *a, const fix_point_t *b, uint32_t limit) {
    const int step = 5; // floor(sqrt(SHAPE_POINTS))
    uint32_t best = limit;
    for (int i = 0; i < SHAPE_POINTS; i += step) {
        uint32_t d = cloud_distance(a, b, i, best);
        if (d < best) {
            best = d;
        }
        d = cloud_distance(b, a, i, best);
        if (d < best) {
            best = d;
        }
    }
    return best;
}

static float to_distance(uint32_t fixed_total) {
    return (float)fixed_total / ((float)FIX_SCALE * SHAPE_POINTS);
}

shape_result_t shape_classify(const shape_point_t pts[SHAPE_POINTS],
                              const shape_template_t *templates, int count, int skip_index) {
    fix_point_t a[SHAPE_POINTS], b[SHAPE_POINTS];
    to_fixed(pts, a);
    uint32_t best = UINT32_MAX;
    shape_result_t r = {SHAPE_NONE, SHAPE_NONE, FLT_MAX, false};
    for (int i = 0; i < count; ++i) {
        if (i == skip_index) {
            continue;
        }
        to_fixed(templates[i].pts, b);
        const uint32_t d = greedy_match(a, b, best);
        if (d < best) {
            best = d;
            r.best = templates[i].shape;
        }
    }
    if (best != UINT32_MAX) {
        r.distance = to_distance(best);
    }
    r.shape = r.distance <= SHAPE_REJECT_DISTANCE ? r.best : SHAPE_NONE;
    return r;
}

// "Perfect" gestures get a spell boost. Recorded-template thresholds are about
// each shape's closest 20% of the leave-one-out distances in
// common/gesture-capture-1.csv (circle is easier to draw cleanly than triangle).
// S/hourglass have no recordings yet: GEOMETRIC_PERFECT_DISTANCE is a guess.
#define GEOMETRIC_PERFECT_DISTANCE 0.35f
static const float PERFECT_DISTANCE[SHAPE_COUNT] = {
    [SHAPE_TRIANGLE] = 0.57f,
    [SHAPE_ZIGZAG] = 0.54f,
    [SHAPE_CIRCLE] = 0.40f,
    [SHAPE_V] = 0.46f,
    [SHAPE_S] = GEOMETRIC_PERFECT_DISTANCE,
    [SHAPE_HOURGLASS] = GEOMETRIC_PERFECT_DISTANCE,
};

shape_result_t shape_classify_builtin(const shape_point_t pts[SHAPE_POINTS], int skip_index) {
    const shape_result_t recorded = shape_classify(pts, shape_templates, shape_template_count, skip_index);
    const shape_result_t geometric = shape_classify(pts, GEOMETRIC_TEMPLATES,
        sizeof GEOMETRIC_TEMPLATES / sizeof GEOMETRIC_TEMPLATES[0], -1);
    shape_result_t r = recorded;
    if (geometric.distance <= GEOMETRIC_REJECT_DISTANCE &&
        geometric.distance + GEOMETRIC_MARGIN < recorded.distance) {
        r = geometric;
    }
    r.perfect = r.shape != SHAPE_NONE && r.distance <= PERFECT_DISTANCE[r.shape];
    return r;
}

shape_result_t shape_recognize(const shape_stroke_t *s) {
    shape_point_t pts[SHAPE_POINTS];
    if (!shape_normalize_stroke(s, pts)) {
        return (shape_result_t){SHAPE_NONE, SHAPE_NONE, FLT_MAX, false};
    }
    float minx = pts[0].x, maxx = pts[0].x, miny = pts[0].y, maxy = pts[0].y;
    for (int i = 1; i < SHAPE_POINTS; ++i) {
        minx = fminf(minx, pts[i].x);
        maxx = fmaxf(maxx, pts[i].x);
        miny = fminf(miny, pts[i].y);
        maxy = fmaxf(maxy, pts[i].y);
    }
    if (fminf(maxx - minx, maxy - miny) < 0.12f) {
        return (shape_result_t){SHAPE_NONE, SHAPE_NONE, FLT_MAX, false};
    }
    return shape_classify_builtin(pts, -1);
}

const char *shape_name(shape_id_t shape) {
    switch (shape) {
    case SHAPE_NONE: return "none";
    case SHAPE_TRIANGLE: return "triangle";
    case SHAPE_ZIGZAG: return "zigzag";
    case SHAPE_CIRCLE: return "circle";
    case SHAPE_V: return "v";
    case SHAPE_S: return "s";
    case SHAPE_HOURGLASS: return "hourglass";
    case SHAPE_COUNT: break;
    }
    return "?";
}
