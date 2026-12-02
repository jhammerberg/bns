#include "output.h"
#include "cycfg_peripherals.h"
#include "xmc_gpio.h"

typedef enum {
    WAIT_SYNC,
    READ_VERSION,
    READ_WAND_ID,
    READ_SEQUENCE,
    READ_SHAPE,
} frame_state_t;

static frame_state_t state;
static bns_packet_t packet;
static uint8_t next_sequence;

void output_init(void) {
    // The BSP sets up USIC0 CH0 at 115200 8N1 and routes DX3 to RXD.
    const XMC_GPIO_CONFIG_t tx = {
        .mode = XMC_GPIO_MODE_OUTPUT_PUSH_PULL | P2_0_AF_U0C0_DOUT0,
        .output_level = XMC_GPIO_OUTPUT_LEVEL_HIGH,
    };
    XMC_GPIO_Init(XMC_GPIO_PORT2, 0, &tx);

    // Route the XIAO's TX on P2.6 through DX3 and buffer incoming bytes.
    const XMC_GPIO_CONFIG_t rx = {.mode = XMC_GPIO_MODE_INPUT_PULL_UP};
    XMC_GPIO_Init(XMC_GPIO_PORT2, 6, &rx);
    XMC_UART_CH_SetInputSource(usic_0_ch_0_HW, XMC_UART_CH_INPUT_RXD, USIC0_C0_DX0_DX3INS);
    XMC_UART_CH_SetInputSource(usic_0_ch_0_HW, (XMC_UART_CH_INPUT_t)XMC_USIC_CH_INPUT_DX3,
                               USIC0_C0_DX3_P2_6);
    XMC_USIC_CH_RXFIFO_Configure(usic_0_ch_0_HW, 0, XMC_USIC_CH_FIFO_SIZE_32WORDS, 1);
    XMC_USIC_CH_RXFIFO_Flush(usic_0_ch_0_HW);
    state = WAIT_SYNC;
}

bool output_send(uint8_t wand_id, bns_shape_t shape, bool perfect) {
    if (wand_id < 1 || wand_id > 2 || (unsigned)shape >= BNS_SHAPE_COUNT) {
        return false;
    }

    const bns_packet_t outgoing = {
        .version = BNS_PROTOCOL_VERSION,
        .wand_id = wand_id,
        .seq = next_sequence++,
        .shape = (uint8_t)(shape | (perfect && shape != BNS_SHAPE_NONE ? BNS_SHAPE_PERFECT : 0U)),
    };
    const uint8_t *bytes = (const uint8_t *)&outgoing;
    XMC_UART_CH_Transmit(usic_0_ch_0_HW, BNS_UART_SYNC);
    for (unsigned i = 0; i < sizeof outgoing; ++i) {
        XMC_UART_CH_Transmit(usic_0_ch_0_HW, bytes[i]);
    }
    return true;
}

bool output_poll(bns_packet_t *out) {
    while (!XMC_USIC_CH_RXFIFO_IsEmpty(usic_0_ch_0_HW)) {
        const uint8_t byte = (uint8_t)XMC_USIC_CH_RXFIFO_GetData(usic_0_ch_0_HW);

        // A sync byte in any other field cannot be valid. Reuse it to start
        // the next frame if the preceding one was incomplete or malformed.
        if (byte == BNS_UART_SYNC && state != READ_SEQUENCE) {
            state = READ_VERSION;
            continue;
        }

        switch (state) {
        case WAIT_SYNC:
            break;
        case READ_VERSION:
            packet.version = byte;
            state = byte == BNS_PROTOCOL_VERSION ? READ_WAND_ID : WAIT_SYNC;
            break;
        case READ_WAND_ID:
            packet.wand_id = byte;
            state = byte >= 1 && byte <= 2 ? READ_SEQUENCE : WAIT_SYNC;
            break;
        case READ_SEQUENCE:
            packet.seq = byte;
            state = READ_SHAPE;
            break;
        case READ_SHAPE:
            state = WAIT_SYNC;
            if ((byte & BNS_SHAPE_MASK) > BNS_SHAPE_NONE && (byte & BNS_SHAPE_MASK) < BNS_SHAPE_COUNT &&
                (byte & ~(BNS_SHAPE_MASK | BNS_SHAPE_PERFECT)) == 0) {
                packet.shape = byte;
                *out = packet;
                return true;
            }
            break;
        }
    }
    return false;
}
