// Laptop stand-in for base/src/audio/audio_out.c: renders the real mixer in
// real time into out/audio.wav (playable at any moment).

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "audio_out.h"
#include "mixer.h"
#include "sim.h"

#define RATE  44118u // what the board's divider gives
#define BLOCK 128u
#define MAX_SECONDS 600u // stop growing the file after this

static void put_header(FILE *f, uint32_t samples) { // little-endian hosts
    const uint32_t bytes = samples * 2u, riff = 36u + bytes, fmt = 16u, rate = RATE, byte_rate = RATE * 2u;
    const uint16_t pcm_mono[2] = {1, 1}, align_bits[2] = {2, 16};
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(pcm_mono, 2, 2, f); fwrite(&rate, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f); fwrite(align_bits, 2, 2, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    fseek(f, 0, SEEK_END);
}

static void *audio_thread(void *arg) {
    (void)arg;
    FILE *f = fopen("out/audio.wav", "wb");
    if (!f) {
        return NULL;
    }
    const uint64_t start = sim_now_us();
    uint32_t written = 0;
    put_header(f, 0);
    while (written < RATE * MAX_SECONDS) {
        const uint64_t due = (sim_now_us() - start) * RATE / 1000000u;
        while (written + BLOCK <= due) {
            int16_t block[BLOCK];
            mixer_render(block, BLOCK);
            fwrite(block, sizeof block[0], BLOCK, f);
            written += BLOCK;
        }
        put_header(f, written);
        fflush(f);
        nanosleep(&(struct timespec){0, 3000000L}, NULL);
    }
    fclose(f);
    return NULL;
}

void audio_out_init(void) {
    pthread_t t;
    mixer_init(RATE, AUDIO_VOLUME);
    pthread_create(&t, NULL, audio_thread, NULL);
}

void audio_out_get_stats(uint32_t *busy_us, uint32_t *late_blocks) {
    *busy_us = *late_blocks = 0;
}
