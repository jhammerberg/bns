// Audio output: plays the mixer continuously. audio_out.c is the board's
// PCM5102 DAC; the simulator's version (sim/audio_sim.c) writes a WAV file.

#ifndef AUDIO_OUT_H
#define AUDIO_OUT_H

#include <stdint.h>

// master volume, 0..256. The DAC's full scale is 2.1 Vrms, hot for an aux input.
#ifndef AUDIO_VOLUME
#define AUDIO_VOLUME 128
#endif

// set up the mixer and start playing (silence until sounds are queued)
void audio_out_init(void);

// totals since start: time spent on audio, and blocks the mixer delivered late
// (heard as a gap)
void audio_out_get_stats(uint32_t *busy_us, uint32_t *late_blocks);

#endif // AUDIO_OUT_H
