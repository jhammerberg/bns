#include "cybsp.h"
#include "cycfg_peripherals.h"
#include "xmc_common.h"
#include "xmc_gpio.h"
#include "bno055.h"
#include "shape.h"
#include <stdio.h>

#define DRAW_PIN 15
#define BUTTON_COMMON_PIN 4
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

static void finish_stroke(void) {
    led(false);
    const uint32_t start = ms_ticks;
    const shape_result_t result = shape_recognize(&stroke);
    printf("stroke %d samples -> %s (closest %s, distance %.2f, %lu ms)\n",
           stroke.count, shape_name(result.shape), shape_name(result.best),
           result.distance, (unsigned long)(ms_ticks - start));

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
    const XMC_GPIO_CONFIG_t reset_input = {.mode = XMC_GPIO_MODE_INPUT_PULL_UP};
    XMC_GPIO_Init(XMC_GPIO_PORT2, RESET_PIN, &reset_input);
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        for (;;) { }
    }

    XMC_GPIO_SetOutputLow(XMC_GPIO_PORT0, BUTTON_COMMON_PIN);
    XMC_GPIO_SetMode(XMC_GPIO_PORT0, BUTTON_COMMON_PIN, XMC_GPIO_MODE_OUTPUT_PUSH_PULL);
    XMC_GPIO_SetMode(XMC_GPIO_PORT0, DRAW_PIN, XMC_GPIO_MODE_INPUT_PULL_UP);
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
    for (;;) {
        const uint32_t now = ms_ticks;
        if (now - last_sample < SAMPLE_PERIOD_MS) {
            continue;
        }
        last_sample = now;

        const bool pressed = XMC_GPIO_GetInput(XMC_GPIO_PORT0, DRAW_PIN) == 0U;
        if (pressed == previous_pressed && pressed != drawing) {
            drawing = pressed;
            if (drawing) {
                shape_stroke_begin(&stroke);
                led(true);
            } else {
                finish_stroke();
                last_sample = ms_ticks;
            }
        }
        previous_pressed = pressed;

        imu_quat_t q;
        if (drawing && stroke.count < SHAPE_MAX_SAMPLES && imu_read_quaternion(&q)) {
            shape_stroke_add(&stroke, now, q.w, q.x, q.y, q.z);
        }
    }
}
