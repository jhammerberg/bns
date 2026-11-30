#include "cybsp.h"
#include "cycfg_peripherals.h"
#include "xmc_common.h"
#include "xmc_gpio.h"
#include "bno055.h"
#include "shape.h"
#include <stdio.h>

#define DRAW_PIN 8
#define DRAW_DEBOUNCE_MS 30
#define RESET_PIN 4
#define RESET_DEBOUNCE_MS 20
#define SAMPLE_PERIOD_MS 10
#define IMU_ADDRESS 0x29

static volatile uint32_t ms_ticks;
static shape_stroke_t stroke;

void SysTick_Handler(void) {
    static bool reset_armed;
    static uint32_t reset_pressed_ms;

    ++ms_ticks;
    if (XMC_GPIO_GetInput(XMC_GPIO_PORT2, RESET_PIN) != 0U) {
        reset_armed = true;
        reset_pressed_ms = 0;
    } else if (reset_armed && ++reset_pressed_ms >= RESET_DEBOUNCE_MS) {
        NVIC_SystemReset();
    }
}

// Debug UART output.
int _write(int file, char *ptr, int len) {
    (void)file;
    for (int i = 0; i < len; ++i) {
        if (ptr[i] == '\n') {
            XMC_UART_CH_Transmit(usic_0_ch_0_HW, '\r');
        }
        XMC_UART_CH_Transmit(usic_0_ch_0_HW, ptr[i]);
    }
    return len;
}

static void led(bool on) {
    XMC_GPIO_SetOutputLevel(CYBSP_USER_LED_PORT, CYBSP_USER_LED_PIN,
                            on ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
}

static void finish_stroke(uint32_t held_ms) {
    led(false);
    const uint32_t start = ms_ticks;
    const shape_result_t result = shape_recognize(&stroke);
    const unsigned long recognition_ms = ms_ticks - start;
    if (result.best == SHAPE_NONE) {
        printf("stroke %d samples -> none (held %lu ms, rejected before matching, recognition %lu ms)\n",
               stroke.count, (unsigned long)held_ms, recognition_ms);
    } else {
        printf("stroke %d samples -> %s (held %lu ms, closest %s, distance %.2f, recognition %lu ms)\n",
               stroke.count, shape_name(result.shape), (unsigned long)held_ms,
               shape_name(result.best), result.distance, recognition_ms);
    }

    if (result.shape != SHAPE_NONE) {
        printf("Gesture recognized: %s\n", shape_name(result.shape));
        led(true);
        XMC_Delay(400);
        led(false);
    } else {
        for (int i = 0; i < 3; ++i) {
            led(true);
            XMC_Delay(80);
            led(false);
            XMC_Delay(80);
        }
    }
}

int main(void) {
    if (cybsp_init() != CY_RSLT_SUCCESS) {
        for (;;) { }
    }
    SystemCoreClockUpdate();

    // The kit's S1 reset switch pulls P2.4 low.
    const XMC_GPIO_CONFIG_t button_input = {.mode = XMC_GPIO_MODE_INPUT_PULL_UP};
    XMC_GPIO_Init(XMC_GPIO_PORT2, RESET_PIN, &button_input);
    XMC_GPIO_Init(XMC_GPIO_PORT2, DRAW_PIN, &button_input);
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        for (;;) { }
    }

    led(false);
    XMC_GPIO_SetMode(CYBSP_USER_LED_PORT, CYBSP_USER_LED_PIN, XMC_GPIO_MODE_OUTPUT_PUSH_PULL);

    printf("starting up\n");
    while (!imu_init(IMU_ADDRESS)) {
        printf("failed to init imu\n");
        XMC_Delay(1000);
    }
    printf("imu ready\n");

    bool drawing = false;
    bool previous_pressed = false;
    uint32_t last_sample = ms_ticks;
    uint32_t button_changed_at = last_sample;
    uint32_t draw_started_at = 0;
    for (;;) {
        const uint32_t now = ms_ticks;
        if (now - last_sample < SAMPLE_PERIOD_MS) {
            continue;
        }
        last_sample = now;

        const bool pressed = XMC_GPIO_GetInput(XMC_GPIO_PORT2, DRAW_PIN) == 0U;
        if (pressed != previous_pressed) {
            previous_pressed = pressed;
            button_changed_at = now;
        }
        if (pressed != drawing && now - button_changed_at >= DRAW_DEBOUNCE_MS) {
            drawing = pressed;
            if (drawing) {
                draw_started_at = now;
                shape_stroke_begin(&stroke);
                led(true);
            } else {
                finish_stroke(now - draw_started_at);
                last_sample = ms_ticks;
            }
        }
        imu_quat_t q;
        if (drawing && stroke.count < SHAPE_MAX_SAMPLES && imu_read_quaternion(&q)) {
            shape_stroke_add(&stroke, now, q.w, q.x, q.y, q.z);
        }
    }
}
