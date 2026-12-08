// Laptop test for base/src/audio/mixer.c (make test).

#include <stdio.h>
#include <stdlib.h>
#include "mixer.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int16_t ramp[1000], loud[1000];
static const sound_t RAMP = {ramp, 1000}, LOUD = {loud, 1000};
static int16_t out[4096];

static bool play(const sound_t *s, uint16_t volume, uint16_t pitch, uint8_t priority) {
    return mixer_play(&(mixer_request_t){s, volume, pitch, priority});
}

int main(void) {
    for (int i = 0; i < 1000; ++i) {
        ramp[i] = (int16_t)(i * 20 - 10000);
        loud[i] = i % 2 ? -32768 : -32768;
    }
    // silence
    mixer_init(SOUND_RATE, MIXER_FULL);
    mixer_render(out, 300);
    for (int i = 0; i < 300; ++i) CHECK(out[i] == 0);

    // same rate, full volume: exact copy, then silence and a free voice
    CHECK(play(&RAMP, MIXER_FULL, MIXER_FULL, 0));
    mixer_render(out, 1200);
    for (int i = 0; i < 1000; ++i) CHECK(out[i] == ramp[i]);
    for (int i = 1000; i < 1200; ++i) CHECK(out[i] == 0);
    CHECK(mixer_active_voices() == 0);

    // Leaving the menu stops the loop while a simultaneous effect keeps playing.
    CHECK(mixer_play(&(mixer_request_t){&LOUD, MIXER_FULL, MIXER_FULL, 1, true}));
    mixer_render(out, 1200);
    CHECK(out[1199] == loud[199]);
    CHECK(play(&RAMP, MIXER_FULL, MIXER_FULL, 0));
    mixer_render(out, 1);
    CHECK(mixer_stop(&LOUD));
    mixer_render(out, 20);
    for (int i = 0; i < 20; ++i) CHECK(out[i] == ramp[i + 1]);
    CHECK(mixer_active_voices() == 1);

    // output twice as fast: interpolated; pitch 2x: every other sample
    mixer_init(SOUND_RATE * 2, MIXER_FULL);
    play(&RAMP, MIXER_FULL, MIXER_FULL, 0);
    mixer_render(out, 2100);
    for (int i = 0; i < 999; ++i) {
        CHECK(out[2 * i] == ramp[i]);
        CHECK(out[2 * i + 1] == ramp[i] + 10);
    }
    mixer_init(SOUND_RATE, MIXER_FULL);
    play(&RAMP, MIXER_FULL, 2 * MIXER_FULL, 0);
    mixer_render(out, 600);
    for (int i = 0; i < 500; ++i) CHECK(out[i] == ramp[2 * i]);

    // full-scale interpolation and all voices at once: clips, never wraps
    mixer_init(44118, MIXER_FULL);
    static int16_t flip[1000];
    for (int i = 0; i < 1000; ++i) flip[i] = i % 2 ? 32767 : -32768;
    const sound_t FLIP = {flip, 1000};
    for (unsigned v = 0; v < MIXER_VOICES; ++v) play(&LOUD, MIXER_FULL, MIXER_FULL, 0);
    mixer_render(out, 500);
    for (int i = 0; i < 500; ++i) CHECK(out[i] == -32768);
    mixer_init(44118, MIXER_FULL);
    play(&FLIP, MIXER_FULL, MIXER_FULL, 0);
    mixer_render(out, 1900);
    CHECK(out[0] == -32768);
    CHECK(abs(out[1]) < 400); // halfway between the extremes

    // master volume
    mixer_init(SOUND_RATE, MIXER_FULL / 2);
    play(&RAMP, MIXER_FULL, MIXER_FULL, 0);
    mixer_render(out, 10);
    CHECK(out[0] == ramp[0] / 2);

    // priorities: low can't replace high, high replaces low, never above the limit
    mixer_init(SOUND_RATE, MIXER_FULL);
    for (unsigned v = 0; v < MIXER_VOICES; ++v) play(&LOUD, 0, MIXER_FULL, 2);
    mixer_render(out, 10);
    play(&RAMP, MIXER_FULL, MIXER_FULL, 1);
    mixer_render(out, 10);
    for (int i = 0; i < 10; ++i) CHECK(out[i] == 0);
    play(&RAMP, MIXER_FULL, MIXER_FULL, 3);
    mixer_render(out, 10);
    CHECK(out[0] == ramp[0] && mixer_active_voices() == MIXER_VOICES);

    // queue: fills up, reports it, recovers
    mixer_init(SOUND_RATE, MIXER_FULL);
    for (unsigned i = 0; i < MIXER_QUEUE; ++i) CHECK(play(&RAMP, 0, MIXER_FULL, 0));
    CHECK(!play(&RAMP, 0, MIXER_FULL, 0));
    mixer_render(out, 10);
    CHECK(play(&RAMP, 0, MIXER_FULL, 0));

    printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
    return failures != 0;
}
