#ifndef SHAPE_H
#define SHAPE_H

#include <stdbool.h>
#include <stdint.h>

#define SHAPE_POINTS      32
#define SHAPE_MAX_SAMPLES 500  // 5 s at 100 Hz; longer strokes are cut off

typedef enum {
    SHAPE_NONE,
    SHAPE_TRIANGLE,
    SHAPE_ZIGZAG,
    SHAPE_CIRCLE,
    SHAPE_V,
    SHAPE_S,
    SHAPE_HOURGLASS,
    SHAPE_COUNT
} shape_id_t;

typedef struct {
    float x, y;
} shape_point_t;

typedef struct {
    shape_id_t shape;
    shape_point_t pts[SHAPE_POINTS]; // normalised
} shape_template_t;

typedef struct {
    uint32_t t_ms[SHAPE_MAX_SAMPLES];
    shape_point_t angles[SHAPE_MAX_SAMPLES]; // yaw and pitch in degrees
    int count;
} shape_stroke_t;

typedef struct {
    shape_id_t shape; // SHAPE_NONE if too short or not close enough
    shape_id_t best;  // closest template's shape, even if rejected
    float distance;    // $P distance to the closest template (lower = better)
    bool perfect;      // accepted and very close to a template: boosted spell
} shape_result_t;

void shape_stroke_begin(shape_stroke_t *s);
// The IMU is mounted with +Y toward the tip, +X to the right, and +Z up.
void shape_stroke_add(shape_stroke_t *s, uint32_t t_ms, float qw, float qx, float qy, float qz);

shape_result_t shape_recognize(const shape_stroke_t *s);

bool shape_normalize_stroke(const shape_stroke_t *s, shape_point_t out[SHAPE_POINTS]);
shape_result_t shape_classify(const shape_point_t pts[SHAPE_POINTS],
                              const shape_template_t *templates, int count, int skip_index);

const char *shape_name(shape_id_t shape);
// skip_index applies only to recorded templates (leave-one-out regression).
shape_result_t shape_classify_builtin(const shape_point_t pts[SHAPE_POINTS], int skip_index);

extern const shape_template_t *const shape_templates;
extern const int shape_template_count;

#endif
