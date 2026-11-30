PCM5102 I2S DAC
===============

Adafruit 6250 breakout, line out on a 3.5 mm jack.

  pcm510xa-datasheet.*            TI SLAS859C
  adafruit-pcm510x-guide.*        Adafruit guide (pinout, examples)
  adafruit-pcm510x-schematic.sch  EAGLE, rev A (Adafruit, CC BY-SA 3.0)

Sources: ti.com/lit/ds/symlink/pcm5102a.pdf,
learn.adafruit.com/adafruit-pcm510x-i2s-dac,
github.com/adafruit/Adafruit-PCM510x-I2S-DAC-PCB (fetched 2026-11-30)

Proposed wiring (not yet tested on hardware), USIC0 channel 1:

    DAC    XMC    header
    BCK    P6.2   X2-14   U0C1.SCLKOUT
    WSEL   P6.1   X2-13   U0C1.SELO0
    DIN    P6.4   X2-16   U0C1.DOUT0
    VIN    3.3 V or 5 V
    GND    GND

Leave MCK, MU, FM, FIL, DE open: the board's 10k resistors set MCK/FM/FIL/DE
low and MU high (= I2S, PLL from BCK, unmuted).

- Line level only, load >= 1 kOhm: no headphones or bare speakers.
- Logic is 3.3 V. Output is DC-coupled, centred on ground.
- Without MCK the BCK PLL lists 44.1 kHz at 32 or 64 fs but not 22.05 kHz
  (datasheet table 11). Store samples at 22.05 kHz, output at 44.1 kHz.
- BCK from fPERIPH 144 MHz: / (2 * 51) = 1.41176 MHz -> 44.118 kHz at 32 fs.
- MU pin high = playing, low = muted. The schematic's text note says the reverse.
- The BSP starts an unused I2C master on U0C1 (SDA P3.13, SCL P6.2); remove it
  from design.modus or stop it before starting I2S.
- DMA: GPDMA0 line 0 is the display's. USIC0.SR0 can use line 1.
