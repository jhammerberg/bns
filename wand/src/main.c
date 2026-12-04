#include "cybsp.h"
#include "cycfg_peripherals.h"
#include "xmc_common.h"
#include "xmc_gpio.h"
#include "bno055.h"
#include "output.h"
#include "shape.h"
#include <stdio.h>

#define DRAW_PIN 8
#define DRAW_DEBOUNCE_MS 30
#define RESET_PIN 4
#define RESET_DEBOUNCE_MS 20
#define SAMPLE_PERIOD_MS 10
#define IMU_ADDRESS 0x29

// Must be either 1 or 2
#ifndef BNS_WAND_ID
#define BNS_WAND_ID 1
#endif

// Enables extra printf statements and write to USB console instead of UART
#ifndef BNS_DEBUG_UART
#define BNS_DEBUG_UART 0
#endif

#ifndef BNS_UART_TEST
static volatile uint32_t ms_ticks;
static shape_stroke_t stroke;

void SysTick_Handler(void) {
    static bool reset_armed;
    static uint32_t reset_pressed_ms;

    ++ms_ticks;
    if (XMC_GPIO_GetInput(XMC_GPIO_PORT2, RESET_PIN) != 0) {
        reset_armed = true;
        reset_pressed_ms = 0;
    } else if (reset_armed && ++reset_pressed_ms >= RESET_DEBOUNCE_MS) {
        NVIC_SystemReset();
    }
}

#if BNS_DEBUG_UART || defined(BNS_CAPTURE_TEMPLATES)
// Optional text logs share the UART with the binary packets.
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
#endif

static void led(bool on) {
    XMC_GPIO_SetOutputLevel(CYBSP_USER_LED_PORT, CYBSP_USER_LED_PIN, on ? CYBSP_LED_STATE_ON : CYBSP_LED_STATE_OFF);
}

static bns_shape_t protocol_shape(shape_id_t shape) {
    switch (shape) {
    case SHAPE_TRIANGLE:
        return BNS_SHAPE_TRIANGLE;
    case SHAPE_ZIGZAG:
        return BNS_SHAPE_ZIGZAG;
    case SHAPE_CIRCLE:
        return BNS_SHAPE_CIRCLE;
    case SHAPE_V:
        return BNS_SHAPE_V;
    case SHAPE_S:
        return BNS_SHAPE_S;
    case SHAPE_HOURGLASS:
        return BNS_SHAPE_HOURGLASS;
    default:
        return BNS_SHAPE_NONE;
    }
}

static void finish_stroke(uint32_t held_ms) {
    led(false);
#ifdef BNS_CAPTURE_TEMPLATES
    _Static_assert(BNS_CAPTURE_TEMPLATES == 1 || BNS_CAPTURE_TEMPLATES == 2,
                   "Use capture mode 1 for S or 2 for hourglass");
    shape_point_t pts[SHAPE_POINTS];
    if (!shape_normalize_stroke(&stroke, pts)) {
        puts("Stroke too short or too small. Try again.");
        return;
    }
    printf("{%s, {", BNS_CAPTURE_TEMPLATES == 1 ? "SHAPE_S" : "SHAPE_HOURGLASS");
    for (int i = 0; i < SHAPE_POINTS; ++i) {
        // Emit C float literals without requiring floating-point printf on the MCU.
        printf("%s{%de-4f, %de-4f}", i ? ", " : "",
               (int)(pts[i].x * 10000), (int)(pts[i].y * 10000));
    }
    puts("}},");
    return;
#endif
    const uint32_t start = BNS_DEBUG_UART ? ms_ticks : 0;
    const shape_result_t result = shape_recognize(&stroke);
    if (BNS_DEBUG_UART) {
        const unsigned long recognition_ms = ms_ticks - start;
        if (result.best == SHAPE_NONE) {
            printf("stroke %d samples -> none (held %lu ms, rejected before matching, recognition %lu ms)\n",
                   stroke.count, (unsigned long)held_ms, recognition_ms);
        } else {
            printf("stroke %d samples -> %s (held %lu ms, closest %s, distance %.2f, recognition %lu ms)\n",
                   stroke.count, shape_name(result.shape), (unsigned long)held_ms,
                   shape_name(result.best), result.distance, recognition_ms);
        }
    }

    if (result.shape != SHAPE_NONE) {
        const bns_shape_t shape = protocol_shape(result.shape);
        if (shape != BNS_SHAPE_NONE) {
            output_send(BNS_WAND_ID, shape, result.perfect);
        }
        if (BNS_DEBUG_UART) {
            printf("Gesture recognized: %s%s\n", shape_name(result.shape), result.perfect ? " (perfect)" : "");
        }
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
#endif

int main(void) {
    if (cybsp_init() != CY_RSLT_SUCCESS) {
        for (;;) { }
    }
    output_init();
    SystemCoreClockUpdate();

#ifdef BNS_UART_TEST
    // Exercise the wired UART and radio path without the IMU or draw button.
    for (;;) {
        output_send(BNS_WAND_ID, BNS_SHAPE_TRIANGLE, false);
        XMC_Delay(1000);
    }
#else

    // The kit's S1 reset switch pulls P2.4 low.
    const XMC_GPIO_CONFIG_t button_input = {.mode = XMC_GPIO_MODE_INPUT_PULL_UP};
    XMC_GPIO_Init(XMC_GPIO_PORT2, RESET_PIN, &button_input);
    XMC_GPIO_Init(XMC_GPIO_PORT2, DRAW_PIN, &button_input);
    
    if (SysTick_Config(SystemCoreClock / 1000) != 0) {
        for (;;) { }
    }

    led(false);
    XMC_GPIO_SetMode(CYBSP_USER_LED_PORT, CYBSP_USER_LED_PIN, XMC_GPIO_MODE_OUTPUT_PUSH_PULL);

    if (BNS_DEBUG_UART) {
        printf("starting up\n");
    }
    
    while (!imu_init(IMU_ADDRESS)) {
        if (BNS_DEBUG_UART) {
            printf("failed to init imu\n");
        }
        XMC_Delay(1000);
    }
    
    if (BNS_DEBUG_UART) {
        printf("imu ready\n");
    }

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
#endif // BNS_UART_TEST
}
