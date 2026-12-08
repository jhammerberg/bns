#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2") // runs for every output sample
#endif

#include "mixer.h"
#include <stddef.h>

// position and step are in 1/65536 of a sample, split so long sounds can't overflow
typedef struct {
    const sound_t *sound; // NULL: free
    uint32_t index, fraction, step;
    uint32_t volume;
    uint32_t started; // start order, for replacing the oldest
    uint8_t priority;
    bool loop;
} voice_t;

static voice_t voices[MIXER_VOICES];
static uint32_t start_count;
static uint32_t output_rate = SOUND_RATE;
static uint32_t master = MIXER_FULL;

// written by the game loop (head) and the renderer (tail) only
typedef struct {
    mixer_request_t request;
    bool stop;
} mixer_command_t;

static mixer_command_t queue[MIXER_QUEUE];
static uint32_t queue_head, queue_tail;

void mixer_init(uint32_t output_hz, uint32_t master_volume) {
    output_rate = output_hz;
    master = master_volume;
    for (uint32_t i = 0; i < MIXER_VOICES; ++i) {
        voices[i] = (voice_t){0};
    }
    start_count = queue_head = queue_tail = 0;
}

static bool enqueue(mixer_command_t command) {
    const uint32_t head = queue_head;
    if (head - __atomic_load_n(&queue_tail, __ATOMIC_ACQUIRE) == MIXER_QUEUE) {
        return false;
    }
    queue[head % MIXER_QUEUE] = command;
    __atomic_store_n(&queue_head, head + 1U, __ATOMIC_RELEASE);
    return true;
}

bool mixer_play(const mixer_request_t *request) {
    return enqueue((mixer_command_t){.request = *request});
}

bool mixer_stop(const sound_t *sound) {
    return enqueue((mixer_command_t){.request.sound = sound, .stop = true});
}

// a free voice, else the oldest of the lowest priority, else NULL
static voice_t *pick_voice(uint8_t priority) {
    voice_t *best = NULL;
    for (uint32_t i = 0; i < MIXER_VOICES; ++i) {
        voice_t *v = &voices[i];
        if (v->sound == NULL) {
            return v;
        }
        if (v->priority <= priority &&
            (best == NULL || v->priority < best->priority ||
             (v->priority == best->priority && v->started < best->started))) {
            best = v;
        }
    }
    return best;
}

static void start_queued(void) {
    while (queue_tail != __atomic_load_n(&queue_head, __ATOMIC_ACQUIRE)) {
        const mixer_command_t command = queue[queue_tail % MIXER_QUEUE];
        const mixer_request_t r = command.request;
        __atomic_store_n(&queue_tail, queue_tail + 1U, __ATOMIC_RELEASE);
        if (command.stop) {
            for (uint32_t i = 0; i < MIXER_VOICES; ++i) {
                if (voices[i].sound == r.sound) voices[i].sound = NULL;
            }
            continue;
        }
        voice_t *v = r.sound != NULL && r.sound->count > 0 ? pick_voice(r.priority) : NULL;
        if (v != NULL) {
            *v = (voice_t){
                .sound = r.sound,
                .step = (uint32_t)((uint64_t)SOUND_RATE * r.pitch * (65536U / MIXER_FULL) / output_rate),
                .volume = r.volume,
                .started = start_count++,
                .priority = r.priority,
                .loop = r.loop,
            };
        }
    }
}

// add up to `count` samples of one voice (linear interpolation) to `sum`
static void add_voice(voice_t *v, int32_t *sum, uint32_t count) {
    const int16_t *samples = v->sound->samples;
    const uint32_t length = v->sound->count;
    for (uint32_t i = 0; i < count; ++i) {
        const int32_t a = samples[v->index];
        const int32_t b = v->index + 1U < length ? samples[v->index + 1U] : v->loop ? samples[0] : 0;
        const int32_t s = a + (b - a) * (int32_t)(v->fraction >> 2) / 16384;
        sum[i] += s * (int32_t)v->volume / (int32_t)MIXER_FULL;
        v->fraction += v->step;
        v->index += v->fraction >> 16;
        v->fraction &= 0xFFFFU;
        if (v->index >= length) {
            if(v->loop) {
                v->index -= length;
            } else {
                v->sound = NULL;
                return;
            }
            
        }
    }
}

void mixer_render(int16_t *out, uint32_t count) {
    start_queued();
    while (count > 0) {
        int32_t sum[64] = {0};
        const uint32_t n = count < 64U ? count : 64U;
        for (uint32_t i = 0; i < MIXER_VOICES; ++i) {
            if (voices[i].sound != NULL) {
                add_voice(&voices[i], sum, n);
            }
        }
        for (uint32_t i = 0; i < n; ++i) {
            const int32_t s = sum[i] * (int32_t)master / (int32_t)MIXER_FULL;
            out[i] = (int16_t)(s > INT16_MAX ? INT16_MAX : s < INT16_MIN ? INT16_MIN : s);
        }
        out += n;
        count -= n;
    }
}

uint32_t mixer_active_voices(void) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < MIXER_VOICES; ++i) {
        n += voices[i].sound != NULL;
    }
    return n;
}
