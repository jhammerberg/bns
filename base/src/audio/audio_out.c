#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif

// PCM5102 DAC over I2S: USIC1 channel 1, all on header X1
// (docs/base-wiring.html, reference/pcm5102/README.md).
//
//   mixer (MIX_IRQ, low priority) -> 2 blocks -> FIFO_IRQ -> USIC FIFO -> DAC
//
// The USIC tags a word left or right by the address it is written to (IN[0] /
// IN[16]), which one DMA channel can't alternate between. Its 32-word transmit
// FIFO holds 360 us instead, topped up by a short interrupt every ~180 us.

#include "audio_out.h"
#include <stdbool.h>
#include "mixer.h"
#include "xmc_gpio.h"
#include "xmc_i2s.h"
#include "xmc_scu.h"

// DIN = P0.1, WSEL = P0.2, BCK = P0.10
#define I2S_CH       XMC_I2S1_CH1
#define I2S_PORT     XMC_GPIO_PORT0
#define I2S_DIN_PIN  1U
#define I2S_WSEL_PIN 2U
#define I2S_BCK_PIN  10U

#define SLOT_BITS    16U     // BCK = 32 x sample rate, a rate the DAC's PLL accepts
#define TARGET_HZ    44100U

// USIC1's FIFO memory is shared: the receiver UART (input.c) has words 0-31
#define FIFO_START   32U
#define FIFO_WORDS   32U
#define FIFO_REFILL  16U     // interrupt when fewer words than this are left

#define FIFO_IRQn       USIC1_1_IRQn
#define FIFO_IRQHandler USIC1_1_IRQHandler
#define FIFO_SR         1U
// the mixer runs in an otherwise unused interrupt, triggered from software
#define MIX_IRQn        CCU43_1_IRQn
#define MIX_IRQHandler  CCU43_1_IRQHandler

#define BLOCK 128U // samples: 2.9 ms

static int16_t blocks[2][BLOCK];
static volatile bool ready[2]; // rendered and not fully played yet
static uint32_t playing, position;
static bool gap; // the playing block wasn't ready: silence

static volatile uint32_t busy_cycles_fifo, busy_us_fifo, busy_us_mix, late;

static int16_t next_sample(void) {
    if (position == BLOCK) {
        if (!gap) {
            ready[playing] = false;
        }
        playing ^= 1U;
        position = 0;
        gap = !ready[playing];
        late += gap;
        NVIC_SetPendingIRQ(MIX_IRQn);
    }
    const int16_t s = gap ? 0 : blocks[playing][position];
    position++;
    return s;
}

static void fill_fifo(void) {
    while (XMC_USIC_CH_TXFIFO_GetLevel(I2S_CH) <= FIFO_WORDS - 2U) {
        const uint16_t s = (uint16_t)next_sample();
        I2S_CH->IN[0] = s;  // left
        I2S_CH->IN[16] = s; // right
    }
}

void FIFO_IRQHandler(void) {
    const uint32_t start = DWT->CYCCNT;
    XMC_USIC_CH_TXFIFO_ClearEvent(I2S_CH, XMC_USIC_CH_TXFIFO_EVENT_STANDARD);
    fill_fifo();
    // too short to count in whole microseconds: carry the remainder
    const uint32_t per_us = SystemCoreClock / 1000000U;
    const uint32_t cycles = busy_cycles_fifo + (DWT->CYCCNT - start);
    busy_us_fifo += cycles / per_us;
    busy_cycles_fifo = cycles % per_us;
}

void MIX_IRQHandler(void) {
    const uint32_t start = DWT->CYCCNT;
    for (uint32_t i = 0; i < 2U; ++i) {
        if (!ready[i]) {
            mixer_render(blocks[i], BLOCK);
            __DMB();
            ready[i] = true;
        }
    }
    busy_us_mix += (DWT->CYCCNT - start) / (SystemCoreClock / 1000000U);
}

// BCK from a whole-number divider, so it has no jitter; returns the sample rate
static uint32_t clock_init(void) {
    const uint32_t peripheral_hz = XMC_SCU_CLOCK_GetPeripheralClockFrequency();
    const uint32_t per_sample = 2U * 2U * SLOT_BITS; // BCK toggles twice, two slots
    const uint32_t divider = (peripheral_hz + TARGET_HZ * per_sample / 2U) / (TARGET_HZ * per_sample);
    I2S_CH->FDR = (1UL << USIC_CH_FDR_DM_Pos) | (1023UL << USIC_CH_FDR_STEP_Pos); // undivided
    // PPPEN = 0: BCK = peripheral clock / 2 / divider; word select counts BCK
    I2S_CH->BRG = ((divider - 1U) << USIC_CH_BRG_PDIV_Pos) | (2UL << USIC_CH_BRG_CTQSEL_Pos);
    return peripheral_hz / (per_sample * divider);
}

static void pin_init(uint8_t pin, uint32_t function) {
    const XMC_GPIO_CONFIG_t config = {
        .mode = (XMC_GPIO_MODE_t)(XMC_GPIO_MODE_OUTPUT_PUSH_PULL | function),
        .output_level = XMC_GPIO_OUTPUT_LEVEL_LOW,
        .output_strength = XMC_GPIO_OUTPUT_STRENGTH_MEDIUM, // 1.4 MHz: no need for fast edges
    };
    XMC_GPIO_Init(I2S_PORT, pin, &config);
}

void audio_out_init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    const XMC_I2S_CH_CONFIG_t config = {
        .data_bits = 16,
        .frame_length = SLOT_BITS,
        .data_delayed_sclk_periods = 1, // I2S: MSB one clock after word select changes
        .wa_inversion = XMC_I2S_CH_WA_POLARITY_DIRECT,
        .bus_mode = XMC_I2S_CH_BUS_MODE_MASTER,
    };
    XMC_USIC_CH_Enable(I2S_CH);
    const uint32_t output_hz = clock_init();
    XMC_I2S_CH_InitEx(I2S_CH, &config, false); // false: keep our clock
    // data must change on BCK's falling edge: invert the clock, out and in
    // (RM 18.6.3.1)
    XMC_USIC_CH_ConfigureShiftClockOutput(I2S_CH, XMC_USIC_CH_BRG_SHIFT_CLOCK_PASSIVE_LEVEL_1_DELAY_DISABLED,
                                          XMC_USIC_CH_BRG_SHIFT_CLOCK_OUTPUT_SCLK);
    I2S_CH->DXCR[1] |= USIC_CH_DX1CR_DPOL_Msk;

    XMC_USIC_CH_TXFIFO_Configure(I2S_CH, FIFO_START, XMC_USIC_CH_FIFO_SIZE_32WORDS, FIFO_REFILL);
    XMC_USIC_CH_TXFIFO_SetInterruptNodePointer(I2S_CH, XMC_USIC_CH_TXFIFO_INTERRUPT_NODE_POINTER_STANDARD, FIFO_SR);
    XMC_USIC_CH_TXFIFO_EnableEvent(I2S_CH, XMC_USIC_CH_TXFIFO_EVENT_CONF_STANDARD);

    mixer_init(output_hz, AUDIO_VOLUME);
    MIX_IRQHandler(); // both blocks rendered before anything plays

    // the refill is short and must not be late; the display's timing interrupts
    // (1) still come first. Mixing sits below the display encoder (3).
    NVIC_SetPriority(FIFO_IRQn, 2);
    NVIC_SetPriority(MIX_IRQn, 5);
    NVIC_EnableIRQ(FIFO_IRQn);
    NVIC_EnableIRQ(MIX_IRQn);

    // full FIFO first: the interrupt fires when its level falls past the limit
    fill_fifo();
    XMC_I2S_CH_Start(I2S_CH);
    pin_init(I2S_DIN_PIN, P0_1_AF_U1C1_DOUT0);
    pin_init(I2S_WSEL_PIN, P0_2_AF_U1C1_SELO1);
    pin_init(I2S_BCK_PIN, P0_10_AF_U1C1_SCLKOUT);
}

void audio_out_get_stats(uint32_t *busy_us, uint32_t *late_blocks) {
    *busy_us = busy_us_fifo + busy_us_mix;
    *late_blocks = late;
}
