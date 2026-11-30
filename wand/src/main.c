#include "cybsp.h"
#include "cy_utils.h"
#include "cycfg_peripherals.h"
#include "xmc_common.h"
#include "bno055.h"
#include <stdio.h>

int _write(int file, char *ptr, int len) {
   (void)file;
   for (int i = 0; i < len; i++){
       if (ptr[i] == '\n'){
           XMC_UART_CH_Transmit(usic_0_ch_0_HW, '\r');
       }
       XMC_UART_CH_Transmit(usic_0_ch_0_HW, ptr[i]);
   }
   return len;
}


int main(void) {
    if (cybsp_init() != CY_RSLT_SUCCESS) {
        for (;;) { }
    }
    SystemCoreClockUpdate();

    printf("starting up\n");
    if (!imu_init(0x29)) {
        printf("failed to init imu\n");
        for (;;) {}
    }

    imu_sample_t sample;
    for (;;) {
        printf("reading...\n");
        if (imu_read(&sample)) {
            printf("Accel: %.2f, %.2f, %.2f\n", sample.accel.x, sample.accel.y, sample.accel.z);
            XMC_Delay(100);
        }
    }
}

/* [] END OF FILE */
