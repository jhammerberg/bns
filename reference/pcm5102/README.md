PCM5102 I2S DAC
===============

Adafruit 6250 breakout, line out on a 3.5 mm jack.

  pcm510xa-datasheet.*            TI SLAS859C
  adafruit-pcm510x-guide.*        Adafruit guide (pinout, examples)
  adafruit-pcm510x-schematic.sch  EAGLE, rev A (Adafruit, CC BY-SA 3.0)

Sources: ti.com/lit/ds/symlink/pcm5102a.pdf,
learn.adafruit.com/adafruit-pcm510x-i2s-dac,
github.com/adafruit/Adafruit-PCM510x-I2S-DAC-PCB (fetched 2026-11-30)

Proposed wiring (not yet tested on hardware), USIC1 channel 1
(all on X1, see docs/base-wiring.html):

    DAC    XMC    header
    BCK    P0.10  X1-9    U1C1.SCLKOUT
    WSEL   P0.2   X1-8    U1C1.SELO1
    DIN    P0.1   X1-7    U1C1.DOUT0
    VIN    VDD5   X1-35   (~4.7 V; board regulates. not VDD3.3)
    GND    GND    X1-37

Leave MCK, MU, FM, FIL, DE open: the board's 10k resistors set MCK/FM/FIL/DE
low and MU high (= I2S, PLL from BCK, unmuted).

- Line level only, load >= 1 kOhm: no headphones or bare speakers.
- Logic is 3.3 V. Output is DC-coupled, centred on ground.
- Without MCK the BCK PLL lists 44.1 kHz at 32 or 64 fs but not 22.05 kHz
  (datasheet table 11). Store samples at 22.05 kHz, output at 44.1 kHz.
- BCK from fPERIPH 144 MHz: / (2 * 51) = 1.41176 MHz -> 44.118 kHz at 32 fs.
- MU pin high = playing, low = muted. The schematic's text note says the reverse.
- DMA: GPDMA0 line 0 is the display's. USIC1.SR0 can use line 1.
- The receiver UART is U1C0 and shares USIC1's 64-word FIFO: it uses words 0-31,
  so the audio TX FIFO must start at 32.
