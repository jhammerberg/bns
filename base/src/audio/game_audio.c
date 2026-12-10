#include "game_audio.h"
#include "game.h"
#include "mixer.h"
#include "sound_assets.h"

typedef struct {
    const sound_t *sound;
    uint16_t volume;    // 256 = full
    uint8_t priority;   // big moments replace small ones when all voices are busy
    uint8_t pitch_vary; // +- this many 256ths, so repeats don't sound identical
} cue_t;

static const cue_t CUES[GAME_EVENT_COUNT] = {
    [GAME_EVENT_FIREBALL_CAST]  = {&SOUND_FIRE_CAST, 190, 1, 13},
    [GAME_EVENT_FIREBALL_HIT]   = {&SOUND_FIRE_HIT, 256, 3, 13},
    [GAME_EVENT_LIGHTNING_CAST] = {&SOUND_ZAP_CAST, 180, 1, 13},
    [GAME_EVENT_LIGHTNING_HIT]  = {&SOUND_ZAP_HIT, 256, 3, 13},
    [GAME_EVENT_SHIELD_UP]      = {&SOUND_SHIELD_UP, 180, 2, 6},
    [GAME_EVENT_BLOCKED]        = {&SOUND_BLOCK, 220, 3, 10},
    [GAME_EVENT_HEAL]           = {&SOUND_HEAL, 180, 2, 6},
    [GAME_EVENT_FIZZLE]         = {&SOUND_FIZZLE, 150, 0, 10},
    [GAME_EVENT_COUNT_TICK]     = {&SOUND_COUNT, 180, 4, 0},
    [GAME_EVENT_ROUND_START]    = {&SOUND_START, 220, 4, 0},
    [GAME_EVENT_GAME_OVER]      = {&SOUND_VICTORY, 230, 5, 0},
    [GAME_EVENT_POISON_CAST]    = {&SOUND_FIRE_CAST, 130, 1, 20},
    [GAME_EVENT_POISON_HIT]     = {&SOUND_FIZZLE, 180, 2, 20},
    [GAME_EVENT_METEOR_CAST]    = {&SOUND_ZAP_CAST, 220, 3, 6},
    [GAME_EVENT_METEOR_HIT]     = {&SOUND_FIRE_HIT, 256, 4, 6},
    [GAME_EVENT_PERFECT]        = {&SOUND_PERFECT, 170, 2, 0}, // over the spell's own cast sound
};

static uint32_t random_state = 0x2F6E2B1U;

static uint32_t next_random(void) { // xorshift32
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

void game_audio_play(uint32_t events) {
    for (uint32_t e = 0; e < GAME_EVENT_COUNT; ++e) {
        const cue_t *cue = &CUES[e];
        if ((events & (1UL << e)) == 0 || cue->sound == NULL) {
            continue;
        }
        const uint32_t vary = next_random() % (2U * cue->pitch_vary + 1U);
        mixer_play(&(mixer_request_t){
            .sound = cue->sound,
            .volume = cue->volume,
            .pitch = (uint16_t)(MIXER_FULL - cue->pitch_vary + vary),
            .priority = cue->priority,
        });
    }
}

void game_audio_set_menu_music(bool enabled) {
    static bool playing;
    if (enabled == playing) return;

    const mixer_request_t music = {
        .sound = &SOUND_MUSIC,
        .volume = 100,
        .pitch = MIXER_FULL,
        .priority = UINT8_MAX,
        .loop = true,
    };
    // Retry next frame if the audio queue was full.
    if (enabled ? mixer_play(&music) : mixer_stop(&SOUND_MUSIC)) playing = enabled;
}
