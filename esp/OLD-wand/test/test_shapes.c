// Laptop test for main/shape.c against the recordings in captures/.
//   make -C test        (from esp/OLD-wand)
// 1. Each recorded stroke, processed by the C code, must match the template
//    tools/gen_templates.py made from it (checks the port is faithful).
// 2. Leave-one-out: each stroke vs all the other templates must be recognised.

#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shape.h"

static shape_stroke_t stroke;

static bns_shape_t parse_label(const char *s) {
    for (int i = 1; i < BNS_SHAPE_COUNT; ++i) {
        if (strcmp(s, shape_name((bns_shape_t)i)) == 0) return (bns_shape_t)i;
    }
    return BNS_SHAPE_NONE; // e.g. "square": not one of the game's shapes
}

static int checked, mismatched, correct, rejected;
static float worst_diff;

static void finish_stroke(bns_shape_t label, int mixed) {
    if (stroke.count == 0 || mixed || label == BNS_SHAPE_NONE) return;
    shape_point_t pts[SHAPE_POINTS];
    if (!shape_normalize_stroke(&stroke, pts)) return; // generator skips these too
    const int idx = checked++;
    if (idx >= shape_template_count || shape_templates[idx].shape != label) {
        printf("stroke %d: template order/label mismatch\n", idx);
        mismatched++;
        return;
    }
    for (int i = 0; i < SHAPE_POINTS; ++i) {
        worst_diff = fmaxf(worst_diff, fabsf(pts[i].x - shape_templates[idx].pts[i].x));
        worst_diff = fmaxf(worst_diff, fabsf(pts[i].y - shape_templates[idx].pts[i].y));
    }
    shape_result_t r = shape_classify_builtin(pts, idx);
    if (shape_recognize(&stroke).shape != label) {
        printf("stroke %d: full recognizer changed recorded %s\n", idx, shape_name(label));
        mismatched++;
    }
    if (r.shape == label) correct++;
    else if (r.shape == BNS_SHAPE_NONE) rejected++;
    else printf("stroke %d: %s recognised as %s (d=%.3f)\n", idx, shape_name(label),
                shape_name(r.shape), r.distance);
}

static void line_stroke(float horizontal, float vertical) {
    shape_stroke_begin(&stroke);
    for (int i = 0; i < 100; ++i) {
        const float t = i / 99.0f;
        const float yaw = -horizontal * t, pitch = vertical * t;
        const float cy = cosf(yaw / 2), sy = sinf(yaw / 2);
        const float cp = cosf(pitch / 2), sp = sinf(pitch / 2);
        shape_stroke_add(&stroke, i * 10, cy * cp, sy * sp, -cy * sp, sy * cp);
    }
}

static void test_lines(void) {
    line_stroke(0, 0.6f); assert(shape_recognize(&stroke).shape == BNS_SHAPE_NONE);
    line_stroke(0, -0.6f); assert(shape_recognize(&stroke).shape == BNS_SHAPE_NONE);
    line_stroke(0.6f, 0); assert(shape_recognize(&stroke).shape == BNS_SHAPE_NONE);
    line_stroke(0, 0.01f); assert(shape_recognize(&stroke).shape == BNS_SHAPE_NONE);
    shape_stroke_begin(&stroke); assert(shape_recognize(&stroke).shape == BNS_SHAPE_NONE);
    puts("PASS: removed line gestures and tiny jitter rejected");
}

static shape_point_t bezier(shape_point_t a, shape_point_t b, shape_point_t c, shape_point_t d, float t) {
    const float u = 1 - t;
    return (shape_point_t){u*u*u*a.x + 3*u*u*t*b.x + 3*u*t*t*c.x + t*t*t*d.x,
                           u*u*u*a.y + 3*u*u*t*b.y + 3*u*t*t*c.y + t*t*t*d.y};
}

// Independent test paths: cubic S (templates use circular lobes), and an
// asymmetrical hourglass. Feed quaternion samples through the full pipeline.
static shape_point_t test_path(bns_shape_t shape, float t) {
    if (shape == BNS_SHAPE_S) {
        if (t < 0.5f) return bezier((shape_point_t){0.45f,0.4f}, (shape_point_t){-0.4f,0.8f},
            (shape_point_t){-0.6f,0.1f}, (shape_point_t){0,0}, t*2);
        return bezier((shape_point_t){0,0}, (shape_point_t){0.6f,-0.1f},
            (shape_point_t){0.4f,-0.8f}, (shape_point_t){-0.45f,-0.4f}, t*2-1);
    }
    const shape_point_t corners[] = {{-0.48f,0.5f},{0.52f,0.47f},{-0.5f,-0.5f},{0.46f,-0.48f},{-0.48f,0.5f}};
    const int segment = t >= 1 ? 3 : (int)(t*4);
    const float u = t*4-segment;
    return (shape_point_t){corners[segment].x*(1-u)+corners[segment+1].x*u,
                           corners[segment].y*(1-u)+corners[segment+1].y*u};
}

static void test_geometry(void) {
    int cases = 0, failed = 0;
    for (int kind = BNS_SHAPE_S; kind <= BNS_SHAPE_HOURGLASS; ++kind)
    for (int reverse = 0; reverse < 2; ++reverse)
    for (int aspect = 0; aspect < 3; ++aspect)
    for (int tilt = -1; tilt <= 1; ++tilt)
    for (int size = 0; size < 2; ++size) {
        shape_stroke_begin(&stroke);
        for (int i = 0; i < 151; ++i) {
            float t = (i-15)/120.0f;
            t = fmaxf(0, fminf(1, t));
            t = t*t; // nonuniform drawing speed
            if (reverse) t = 1-t;
            shape_point_t p = test_path((bns_shape_t)kind, t);
            p.x *= 0.7f + aspect*0.2f;
            const float angle = tilt*0.1f;
            const float x = p.x*cosf(angle)-p.y*sinf(angle) + 0.008f*sinf(i*0.7f);
            const float y = p.x*sinf(angle)+p.y*cosf(angle) + 0.008f*cosf(i*0.9f);
            const float scale = size ? 0.8f : 0.4f;
            const float yaw = -x*scale, pitch = y*scale;
            const float cy=cosf(yaw/2), sy=sinf(yaw/2), cp=cosf(pitch/2), sp=sinf(pitch/2);
            shape_stroke_add(&stroke, i*10, cy*cp, sy*sp, -cy*sp, sy*cp);
        }
        const shape_result_t r = shape_recognize(&stroke);
        ++cases;
        if (r.shape != (bns_shape_t)kind) {
            ++failed;
            printf("synthetic %s reverse=%d aspect=%d tilt=%d size=%d -> %s d=%.3f\n",
                shape_name((bns_shape_t)kind), reverse, aspect, tilt, size, shape_name(r.shape), r.distance);
        }
    }
    printf("Synthetic geometry: %d/%d passed (not measured wand accuracy)\n", cases-failed, cases);
    assert(!failed);
}

int main(int argc, char **argv) {
    test_lines();
    test_geometry();
    const char *path = argc > 1 ? argv[1] : "../captures/session1.csv";
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 1; }
    char line[256], label[32] = "", cur_label[32] = "";
    int cur_stroke = -1, mixed = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || strncmp(line, "label,", 6) == 0) continue;
        int id; unsigned t; float w, x, y, z;
        if (sscanf(line, "%31[^,],%d,%u,%f,%f,%f,%f", label, &id, &t, &w, &x, &y, &z) != 7) continue;
        if (id != cur_stroke) {
            finish_stroke(parse_label(cur_label), mixed);
            shape_stroke_begin(&stroke);
            cur_stroke = id; mixed = 0;
            strcpy(cur_label, label);
        } else if (strcmp(label, cur_label) != 0) {
            mixed = 1;
        }
        shape_stroke_add(&stroke, t, w, x, y, z);
    }
    finish_stroke(parse_label(cur_label), mixed);
    fclose(f);

    printf("%d strokes (templates: %d), C vs Python max point difference %.5f\n",
           checked, shape_template_count, worst_diff);
    printf("leave-one-out: %d/%d correct, %d rejected\n", correct, checked, rejected);
    const int ok = checked == shape_template_count && !mismatched && worst_diff < 1e-3f &&
                   correct == checked;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
