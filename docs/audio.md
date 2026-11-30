Audio
=====

  sounds/*.wav                 sources, 16-bit mono 22050 Hz
  tools/synth_sounds.py        makes the original WAVs (just synth)
  tools/gen_sounds.py          -> base/src/assets/sound_assets.{c,h} (just sounds)
  base/src/audio/mixer.c       8 voices -> one stream, no hardware
  base/src/audio/audio_out.c   PCM5102 over I2S (XMC only)
  base/src/audio/game_audio.c  game event -> sound, volume, priority
  sim/audio_sim.c              laptop output: out/audio.wav
  sim/test_mixer.c             just test

Flow:

    game.c -> events -> game_audio.c -> mixer queue -> MIX_IRQ -> 2 blocks
           -> FIFO_IRQ -> USIC FIFO -> DAC

- game.c only reports events; it knows nothing about sound.
- 44.118 kHz out (144 MHz / 64 / 51), sounds resampled. BCK = 32 fs.
- Interrupts: display 1, FIFO refill 2, display encoder 3, mixer 5.
- Latency: up to 2 blocks (5.8 ms) + FIFO (0.4 ms), after the game frame.
- No DMA: USIC tags left/right by write address (IN[0] / IN[16]).
- Volume: AUDIO_VOLUME in audio_out.h (0-256).
- Stats line: `audio N% M late`. late = blocks the mixer missed (a gap).

New sound: add sounds/NAME.wav (lowercase), run just sounds, use SOUND_NAME
in game_audio.c. New event: game_event_t in game.h, report() it, add a cue.
Convert: afconvert -f WAVE -d LEI16@22050 -c 1 IN OUT.
