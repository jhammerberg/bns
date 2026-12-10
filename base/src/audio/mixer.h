// Software mixer: plays several sounds at once into one mono stream.
// Portable C, no hardware (tested on the laptop by sim/test_mixer.c).
//
// mixer_play() may be called from the game loop while mixer_render() runs in
// an interrupt: requests cross over in a lock-free queue (one caller each side).

#ifndef MIXER_H
#define MIXER_H

#include <stdbool.h>
#include <stdint.h>

#define SOUND_RATE      22050U // sample rate of every sound (tools/gen_sounds.py)
#define MIXER_VOICES    8U
#define MIXER_QUEUE     16U    // power of two
#define MIXER_FULL      256U   // volume and pitch: 256 = 1.0

typedef struct {
    const int16_t *samples;
    uint32_t count;
} sound_t;

typedef struct {
    const sound_t *sound;
    uint16_t volume;  // 0..MIXER_FULL
    uint16_t pitch;   // MIXER_FULL = as recorded, 128 = an octave down
    uint8_t priority; // with all voices busy, replaces one of lower or equal priority
    bool loop;
} mixer_request_t;

// output_hz: the rate mixer_render()'s samples are played at
void mixer_init(uint32_t output_hz, uint32_t master_volume);

// queue a sound; false if the queue is full (the sound is dropped)
bool mixer_play(const mixer_request_t *request);

// Queue a stop for all voices playing this sound. Returns false if full.
bool mixer_stop(const sound_t *sound);

// produce the next `count` output samples
void mixer_render(int16_t *out, uint32_t count);

uint32_t mixer_active_voices(void);

#endif // MIXER_H
